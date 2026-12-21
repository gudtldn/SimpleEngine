// ReSharper disable CppMemberFunctionMayBeConst
#include "SimpleEngine/Core/Concurrency/JobSystem.h"

#include "SimpleEngine/Core/Concurrency/Coroutine/JobTask.h"
#include "SimpleEngine/Core/Container/String.h"
#include "SimpleEngine/Core/Logging/Logging.h"
#include "SimpleEngine/Utility/Debug.h"

#include <algorithm>
#include <chrono>
#include <limits>


namespace se
{
namespace
{
using namespace std::literals;

/**
 * 유휴 상태에서 대기 전 스핀 반복 횟수
 * @note yield()의 컨텍스트 스위칭 비용과 응답성 사이의 균형점
 *       스핀 중에는 TryPopGlobal + TryPopLocal만 수행하고, TryStealFromOthers는 호출하지 않음
 */
constexpr usize IDLE_SPIN_COUNT = 4;

/** condition_variable 대기 안전 타임아웃 (missed notification 방지용) */
constexpr std::chrono::milliseconds IDLE_WAIT_TIMEOUT = 100ms;

/** TLS에 워커 인덱스를 저장하는 변수. max()면 비워커 스레드 */
thread_local usize CurrentWorkerIndex = std::numeric_limits<usize>::max();
} // namespace

JobSystem* JobSystem::instance = nullptr;


JobSystem::JobSystem(usize in_worker_count)
{
    SE_ASSERT(!JobSystem::instance, "JobSystem instance already exists!");
    JobSystem::instance = this;

    if (in_worker_count == 0)
    {
        const u32 hw_threads = std::thread::hardware_concurrency();
        worker_count = std::max<usize>(1, hw_threads - 1);
    }
    else
    {
        worker_count = in_worker_count;
    }

    ConsoleLog(ELogLevel::Info, "JobSystem: Initializing with {} worker threads", worker_count);

    // 워커 데이터 배열 할당
    worker_states = std::make_unique<WorkerState[]>(worker_count);

    // 워커 스레드 생성
    worker_threads.Reserve(worker_count);
    for (usize idx = 0; idx < worker_count; ++idx)
    {
        worker_threads.Emplace([this, idx](const std::stop_token& st)
        {
            WorkerLoop(st, idx);
        });
    }
}

JobSystem::~JobSystem()
{
    SE_ASSERT(JobSystem::instance == this, "JobSystem instance mismatch!");

    if (!drained.load(std::memory_order_acquire))
    {
        Drain();
    }

    // jthread 소멸자에서 request_stop() + join()을 호출
    worker_threads.Clear();

    SE_ASSERT(active_jobs.load(std::memory_order_acquire) == 0, "JobSystem destroyed with unfinished jobs!");
    SE_ASSERT(main_queue.IsEmpty(), "JobSystem destroyed with pending main thread jobs!");

    JobSystem::instance = nullptr;
    ConsoleLog(ELogLevel::Info, "JobSystem: Destroyed");
}

JobSystem& JobSystem::Get()
{
    SE_ASSERT(JobSystem::instance, "JobSystem instance is not initialized!");
    return *JobSystem::instance;
}

bool JobSystem::IsInitialized()
{
    return JobSystem::instance != nullptr;
}

void JobSystem::DispatchToMain(UniqueFunction<void()>&& work_func)
{
    SE_ASSERT(!drained.load(std::memory_order_relaxed), "Cannot dispatch a job after JobSystem::Drain()!");
    main_queue.Push(std::move(work_func));
}

usize JobSystem::ExecuteMainThreadJobs()
{
    return main_queue.Drain();
}

void JobSystem::Drain()
{
    ZoneScopedN("JobSystem::Drain");

    while (true)
    {
        // 메인 스레드 큐는 메인 스레드에서만 실행할 수 있으므로 반드시 여기서 처리합니다.
        // (ResumeOn으로 메인에서 이어 실행되려는 코루틴이 이 큐에서 기다립니다)
        const usize main_count = ExecuteMainThreadJobs();

        // 워커 큐의 작업도 하나 대신 실행합니다. 이유는 두 가지입니다.
        // 1. 실행 중인 작업이 다른 작업의 결과를 기다리는 경우(JobHandle::Wait),
        //    기다리기만 하면 그 작업을 실행해 줄 스레드가 없어 교착할 수 있습니다.
        // 2. 워커가 0개여도(모바일 등) 메인이 직접 실행해서 끝낼 수 있어야 합니다.
        const bool helped = TryExecuteOneJob();

        if (main_count > 0 || helped)
        {
            continue;
        }

        // active_jobs를 먼저 확인합니다. 끝난 작업이 메인 큐에 넣은 일은
        // 그 작업의 감소(release)보다 먼저 일어났으므로, 0을 본 뒤의 IsEmpty 확인에서 보입니다.
        if (active_jobs.load(std::memory_order_acquire) == 0 && main_queue.IsEmpty())
        {
            break;
        }

        // 워커에서 실행 중인 작업이 끝나기를 기다립니다.
        std::this_thread::yield();
    }

    drained.store(true, std::memory_order_release);
}

bool JobSystem::TryExecuteOneJob()
{
    JobPayload* payload = nullptr;

    // 워커 스레드라면 자신의 Deque에서 먼저 시도
    if (CurrentWorkerIndex < worker_count)
    {
        payload = TryPopLocal(CurrentWorkerIndex);
    }

    // Global Inbox에서 시도
    if (!payload)
    {
        payload = TryPopGlobal();
    }

    // 다른 워커에서 Steal을 시도
    if (!payload)
    {
        payload = TryStealFromOthers(CurrentWorkerIndex);
    }

    if (payload)
    {
        ExecutePayload(payload);
        return true;
    }

    return false;
}

usize JobSystem::GetWorkerCount() const
{
    return worker_count;
}

void JobSystem::EnqueuePayload(JobPayload* payload)
{
    SE_ASSERT(!drained.load(std::memory_order_relaxed), "Cannot enqueue a job after JobSystem::Drain()!");


    // push 전에 카운터를 증가시켜, 워커가 깨어났을 때 작업이 아직 큐에 없는 경우
    // 잠시 스핀하며 대기할 수 있도록 함 (push 후 증가 시 카운터가 음수가 될 수 있음)
    active_jobs.fetch_add(1, std::memory_order_relaxed);
    pending_jobs.fetch_add(1, std::memory_order_relaxed);

    if (CurrentWorkerIndex < worker_count)
    {
        // 워커 스레드라면 자신의 Deque에 직접 Push (Owner만 Push 가능)
        const usize priority = static_cast<usize>(payload->priority);
        worker_states[CurrentWorkerIndex].deques[priority].Push(payload);
    }
    else
    {
        // 비워커 스레드면 Global Inbox에 Lock-Free Push (Treiber Stack)
        JobPayload* old_head = global_inbox.load(std::memory_order_relaxed);
        do
        {
            // 아직 이 시점에서는 payload가 Global Inbox에 등록되지 않았기 때문에,
            // Lock이나 원자적으로 접근할 필요없이 값 수정
            payload->next_pending = old_head;
        }
        while (!global_inbox.compare_exchange_weak(
            old_head, payload,
            std::memory_order_release, std::memory_order_relaxed
        ));

        /* global_inbox.compare_exchange_weak(
         *     old_head, payload,
         *     std::memory_order_release, std::memory_order_relaxed
         * ); 를 풀어쓰면
         *
         * const T actual_val = global_inbox.load(...); // 내부적으로 success failure의 order중 더 강한걸로 설정
         * if (actual_val == old_head)
         * {
         *     global_inbox.store(payload, std::memory_order_release);
         *     return true;
         * }
         * else
         * {
         *     old_head = actual_val;
         *     return false;
         * }
         * 라고 할 수 있다. (실제로는 위 내용이 원자적으로 실행됨)
         *
         * 즉, global_inbox == old_head면 현재 global_inbox가 최신 값이니 payload를 적용해라 라는 뜻이고,
         * global_inbox != old_head면 global_inbox가 다른 스레드에서 수정되었으니 다시 읽어라 라는 뜻.
         */
    }

    // 대기 중인 워커를 하나 깨운다
    wake_cv.notify_one();
}

void JobSystem::ExecutePayload(JobPayload* payload)
{
    ZoneScopedN("JobSystem::ExecutePayload");

    // 작업을 큐에서 꺼냈으므로 카운터 감소
    pending_jobs.fetch_sub(1, std::memory_order_relaxed);

    payload->Invoke();

    // 완료 카운터를 감소 (Waiter 통지 + 의존성 해소 트리거)
    if (payload->completion_counter)
    {
        payload->completion_counter->Decrement();
    }

    delete payload;

    // 모든 후속 작업(의존성 해소로 인한 Enqueue 등)이 등록된 뒤에 감소
    active_jobs.fetch_sub(1, std::memory_order_release);
}

void JobSystem::WorkerLoop(const std::stop_token& stoken, usize worker_index)
{
    // TLS에 워커 인덱스를 기록
    CurrentWorkerIndex = worker_index;

    // 스레드 이름 설정
    const String thread_name = String::Format("JobWorker {}", worker_index);
    platform::SetCurrentThreadName(thread_name);

    usize idle_spins = 0;
    while (!stoken.stop_requested())
    {
        // 1. Global Inbox에서 자신의 Deque로 이동 (Owner Push 보장)
        if (JobPayload* inbox_item = TryPopGlobal())
        {
            const usize priority = static_cast<usize>(inbox_item->priority);
            worker_states[worker_index].deques[priority].Push(inbox_item);
        }

        // 2. 자신의 Deque에서 우선순위 순으로 Pop 시도
        JobPayload* payload = TryPopLocal(worker_index);

        // 3. Steal은 유휴 전환 직후 1회만 시도 (스핀 중에는 호출하지 않음)
        //    N워커 x 3우선순위 x (N-1) Steal = iteration당 ~3N(N-1) atomic CAS이므로 반복 호출 시 CPU 캐시 라인 경합이 심각해짐
        if (!payload && idle_spins == 0)
        {
            payload = TryStealFromOthers(worker_index);
        }

        // 4. 작업 발견 시 실행, 아니면 백오프
        if (payload)
        {
            ExecutePayload(payload);
            idle_spins = 0;
        }
        else if (idle_spins < IDLE_SPIN_COUNT)
        {
            // 짧은 스핀 대기 (컨텍스트 스위칭 비용 회피)
            std::this_thread::yield();
            ++idle_spins;
        }
        else
        {
            // 스핀 한도 초과 -> condition_variable로 수면
            // pending_jobs 카운터만 확인하므로 전체 deque 스캔을 회피
            std::unique_lock lock{ wake_mutex };
            wake_cv.wait_for(lock, stoken, IDLE_WAIT_TIMEOUT, [this]
            {
                return pending_jobs.load(std::memory_order_relaxed) > 0;
            });
            idle_spins = 0;
        }
    }
}

JobPayload* JobSystem::TryPopLocal(usize worker_index)
{
    // 높은 우선순위부터 순차적으로 확인
    for (usize p = 0; p < NUM_JOB_PRIORITIES; ++p)
    {
        if (const Optional<JobPayload*> result = worker_states[worker_index].deques[p].Pop())
        {
            return *result;
        }
    }
    return nullptr;
}

JobPayload* JobSystem::TryStealFromOthers(usize worker_index)
{
    // 높은 우선순위부터, 각 워커를 순회하며 Steal을 시도
    for (usize p = 0; p < NUM_JOB_PRIORITIES; ++p)
    {
        for (usize w = 0; w < worker_count; ++w)
        {
            const usize target = (worker_index + 1 + w) % worker_count;

            // 자기 자신은 스킵
            if (target == worker_index)
            {
                continue;
            }

            if (const Optional<JobPayload*> result = worker_states[target].deques[p].Steal())
            {
                return *result;
            }
        }
    }
    return nullptr;
}

JobPayload* JobSystem::TryPopGlobal()
{
    // Fast-path: inbox가 비어있으면 비싼 atomic exchange를 건너뜀
    if (global_inbox.load(std::memory_order_relaxed) == nullptr)
    {
        return nullptr;
    }

    // Global Inbox 전체를 통째로 뜯어 옴 (Lock-Free Batch Pop)
    JobPayload* list = global_inbox.exchange(nullptr, std::memory_order_acquire);

    if (!list)
    {
        return nullptr;
    }

    // 첫 번째 작업은 현재 스레드에서 실행하기 위해 Pop
    JobPayload* first_to_run = list;
    JobPayload* remainder = std::exchange(first_to_run->next_pending, nullptr);

    // 워커 스레드인 경우, 남은 작업들을 모두 자신의 로컬 Deque에 Push
    if (CurrentWorkerIndex < worker_count)
    {
        while (remainder)
        {
            JobPayload* next = std::exchange(remainder->next_pending, nullptr);

            const usize priority = static_cast<usize>(remainder->priority);
            worker_states[CurrentWorkerIndex].deques[priority].Push(remainder);

            remainder = next;
        }
    }

    // 외부 스레드(Main 등)가 훔쳐간 경우, 남은 작업들을 다시 Global Inbox에 Push
    else if (remainder)
    {
        // 남은 리스트의 끝(tail)을 구하고,
        JobPayload* tail = remainder;
        while (tail->next_pending)
        {
            tail = tail->next_pending;
        }

        // tail->next_pending에 Global Inbox의 head를 연결
        JobPayload* old_head = global_inbox.load(std::memory_order_relaxed);
        do
        {
            tail->next_pending = old_head;
        }
        while (!global_inbox.compare_exchange_weak(
            old_head, remainder,
            std::memory_order_release, std::memory_order_relaxed
        ));
    }

    return first_to_run;
}
} // namespace se
