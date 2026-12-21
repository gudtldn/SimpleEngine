#pragma once

#include "SimpleEngine/Core/Concurrency/Common.h"
#include "SimpleEngine/Core/Concurrency/JobHandle.h"
#include "SimpleEngine/Core/Concurrency/JobPayload.h"
#include "SimpleEngine/Core/Concurrency/MpscTaskLinkedQueue.h"
#include "SimpleEngine/Core/Concurrency/WorkStealingDeque.h"
#include "SimpleEngine/Core/Container/Array.h"
#include "SimpleEngine/Core/Container/ArrayView.h"
#include "SimpleEngine/Core/Container/FixedArray.h"
#include "SimpleEngine/Core/Functional/UniqueFunction.h"
#include "SimpleEngine/Core/HAL/PlatformTypes.h"
#include "SimpleEngine/Traits/TypeTraits.h"

#include "tracy/Tracy.hpp"

#include <algorithm>
#include <atomic>
#include <concepts>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <type_traits>


namespace se
{
// Forward declaration
template <typename T>
class JobTask;

/**
 * Lambda-Core 기반 Job System (전역 싱글톤)
 *
 * 모든 비동기 작업의 중앙 진입점입니다.
 * Per-Worker Work-Stealing Deque와 우선순위 기반 스케줄링을 제공합니다.
 */
class SE_CORE_API JobSystem
{
    static JobSystem* instance;

public:
    /**
     * JobSystem을 초기화합니다.
     * @param in_worker_count 워커 스레드 수 (0이면 하드웨어 코어 수 기반 자동 결정)
     */
    explicit JobSystem(usize in_worker_count = 0);
    ~JobSystem();

    // 복사 & 이동 금지
    JobSystem(const JobSystem&) = delete;
    JobSystem& operator=(const JobSystem&) = delete;
    JobSystem(JobSystem&&) = delete;
    JobSystem& operator=(JobSystem&&) = delete;

    /** JobSystem 싱글톤 인스턴스를 반환합니다. */
    static JobSystem& Get();

    /** JobSystem 인스턴스가 초기화되어 있는지 확인합니다. */
    [[nodiscard]] static bool IsInitialized();

public:
    /**
     * 완료 추적 없이 작업을 워커 스레드로 전송합니다. (Fire-and-Forget)
     *
     * @tparam Fn void()로 호출 가능한 callable 타입
     * @param work_func 실행할 callable
     * @param priority 실행 우선순위
     */
    template <typename Fn>
        requires std::invocable<Fn>
    void Dispatch(Fn&& work_func, EJobPriority priority = EJobPriority::Normal);

    /**
     * 완료 추적 없이 작업을 메인 스레드 큐로 전송합니다. (모든 스레드에서 호출 가능)
     *
     * @param work_func 메인 스레드에서 실행할 작업
     */
    void DispatchToMain(UniqueFunction<void()>&& work_func);

    /**
     * 작업을 워커 스레드에 제출하고, 완료 상태를 추적할 수 있는 핸들을 반환합니다.
     *
     * @tparam Fn void()로 호출 가능한 callable 타입
     * @param work_func 실행할 callable (람다, 함수 객체 등)
     * @param priority 실행 우선순위
     * @return 작업 완료를 추적하는 핸들
     */
    template <typename Fn>
        requires std::invocable<Fn>
    [[nodiscard]] auto Submit(Fn&& work_func, EJobPriority priority = EJobPriority::Normal);

    /**
     * 선행 작업들이 모두 완료된 후 실행될 의존성 작업을 제출합니다.
     *
     * @tparam Fn void()로 호출 가능한 callable 타입
     * @param work_func 실행할 callable
     * @param dependencies 선행 작업 핸들 목록
     * @param priority 실행 우선순위
     * @return 작업 완료를 추적하는 핸들
     */
    template <typename Fn>
        requires std::invocable<Fn>
    [[nodiscard]] auto Submit(Fn&& work_func, ArrayView<const JobHandle<void>> dependencies, EJobPriority priority = EJobPriority::Normal);

    /**
     * 지정된 범위를 배치 단위로 분할하여 워커 스레드들에 병렬로 제출합니다.
     *
     * @tparam Fn void(usize index)로 호출 가능한 callable 타입
     * @param in_count 총 반복 횟수
     * @param batch_size 배치당 반복 횟수
     * @param work_func 각 인덱스에 대해 호출될 callable
     * @param priority 실행 우선순위
     * @return 모든 배치의 완료를 통합하여 추적하는 단일 핸들
     */
    template <typename Fn>
        requires std::invocable<Fn, usize>
    [[nodiscard]] JobHandle<void> ParallelFor(usize in_count, usize batch_size, Fn work_func, EJobPriority priority = EJobPriority::Normal);

    /**
     * 현재 메인 스레드 큐에 대기 중인 모든 작업을 일괄 실행(Drain)합니다. (메인 스레드 전용)
     *
     * @return 실행된 작업 수
     * @warning 반드시 메인 스레드에서만 호출해야 합니다.
     */
    usize ExecuteMainThreadJobs();

    /**
     * 큐에 있거나 실행 중인 모든 작업이 끝날 때까지 기다립니다. (메인 스레드 전용)
     *
     * 기다리는 동안 메인 스레드 큐도 처리하고 다른 작업도 대신 실행하므로,
     * 메인 스레드로 돌아오려는 코루틴과 교착하지 않습니다.
     * 이미 돌고 있는 코루틴이 ResumeOn으로 다시 큐에 들어가는 것은 허용합니다.
     * 끝난 뒤에는 새 작업 제출이 assert로 막힙니다.
     *
     * @warning 반드시 메인 스레드에서만 호출해야 합니다.
     */
    void Drain();

public:
    /**
     * 코루틴을 워커 스레드에 전송합니다. (Fire-and-Forget)
     * 코루틴의 소유권이 이전되며, 완료 시 자동으로 소멸됩니다.
     *
     * @param task 전송할 코루틴 (rvalue로 소유권 이전)
     * @param priority 실행 우선순위
     *
     * @code
     *   JobSystem::Get().DispatchTask([]() static -> JobTask<void>
     *   {
     *       co_await SomeAsyncWork();
     *   }());
     * @endcode
     */
    template <typename T>
    void DispatchTask(JobTask<T>&& task, EJobPriority priority = EJobPriority::Normal);

    /**
     * void DispatchTask(JobTask<void>&& task, EJobPriority priority) Factory 오버로딩
     *
     * @code
     *   JobSystem::Get().DispatchTask([] static -> JobTask<void>
     *   {
     *       co_await SomeWork();
     *   }); // () 없이 factory만 전달
     * @endcode
     */
    template <typename Fn>
        requires std::invocable<Fn>
              && traits::IsSpecializationOf<std::invoke_result_t<Fn>, JobTask>
    void DispatchTask(Fn&& factory, EJobPriority priority = EJobPriority::Normal);

    /**
     * 코루틴을 워커 스레드에 제출하고, 결과 값(T)과 완료 상태를 추적할 수 있는 핸들을 반환합니다.
     * 코루틴의 소유권이 이전되며, 프레임이 소멸하더라도 반환값은 JobHandle<T>에 보존됩니다.
     *
     * @param task 제출할 코루틴 (rvalue로 소유권 이전)
     * @param priority 실행 우선순위
     * @return 코루틴 완료 및 반환값을 추적하는 Typed 핸들
     *
     * @code
     *   JobHandle h = JobSystem::Get().SubmitTask([]() static -> JobTask<void>
     *   {
     *       co_await SomeAsyncWork();
     *   }());
     *   h.Wait();
     * @endcode
     */
    template <typename T>
    [[nodiscard]] JobHandle<T> SubmitTask(JobTask<T>&& task, EJobPriority priority = EJobPriority::Normal);

    /**
     * JobHandle SubmitTask(JobTask<void>&& task, EJobPriority priority) Factory 오버로딩
     *
     * @code
     *   JobHandle<int32> h = JobSystem::Get().SubmitTask([] static -> JobTask<int32>
     *   {
     *       co_return co_await SomeWork();
     *   }); // () 없이 factory만 전달
     * @endcode
     */
    template <typename Fn>
        requires std::invocable<Fn>
              && traits::IsSpecializationOf<std::invoke_result_t<Fn>, JobTask>
    [[nodiscard]] auto SubmitTask(Fn&& factory, EJobPriority priority = EJobPriority::Normal);

public:
    /**
     * 현재 스레드가 대기(Wait) 상태일 때, CPU 유휴를 방지하기 위해 다른 Job을 훔쳐서 실행합니다.
     * @return 작업을 성공적으로 찾아 실행했다면 true
     */
    bool TryExecuteOneJob();

    /** 워커 스레드 수를 반환합니다. */
    [[nodiscard]] usize GetWorkerCount() const;

private:
    /** 생성된 JobPayload를 현재 스레드 컨텍스트에 맞춰 적절한 큐(Local Deque 또는 Global Inbox)에 삽입합니다. */
    void EnqueuePayload(JobPayload* payload);

    /** JobPayload를 실행하고, 완료 카운터를 감소시킨 뒤 메모리를 해제합니다. */
    void ExecutePayload(JobPayload* payload);

    /** 워커 스레드의 메인 루프 */
    void WorkerLoop(const std::stop_token& stoken, usize worker_index);

    /** 자신의 Deque에서 우선순위가 높은 순서대로 Pop을 시도합니다. */
    JobPayload* TryPopLocal(usize worker_index);

    /**
     * 다른 워커들의 Deque에서 우선순위가 높은 순서대로 Steal을 시도합니다.
     * 만약 비워커 스레드(usize::MAX)에서 호출 시, 오버플로우를 이용해 0번 워커부터 Steal을 시도합니다.
     */
    JobPayload* TryStealFromOthers(usize worker_index);

    /** 글로벌 인박스(Treiber Stack)에서 최신 Payload를 하나 꺼냅니다. */
    JobPayload* TryPopGlobal();

private:
    /** 워커 스레드 수 */
    usize worker_count = 0;

    /** 워커 스레드별 데이터. False Sharing 방지를 위해 캐시 라인에 정렬합니다. */
    struct alignas(SE_CACHE_LINE) WorkerState
    {
        /** 우선순위별 Work-Stealing Deque (Critical=0, Normal=1, Low=2) */
        FixedArray<WorkStealingDeque<JobPayload*>, NUM_JOB_PRIORITIES> deques;
    };

    /** 워커 상태 배열 (각 워커의 Deque 포함) */
    std::unique_ptr<WorkerState[]> worker_states;

    /** 워커 스레드 객체 배열 */
    Array<std::jthread> worker_threads;

    /** 메인 스레드 전용 MPSC 큐 */
    MpscTaskLinkedQueue main_queue;

    /**
     * 글로벌 인박스 (Treiber Stack)
     *
     * Chase-Lev Deque의 Push는 Owner 스레드에서만 호출 가능하므로,
     * 비워커 스레드(메인, 외부)에서 제출된 Job은 이 Lock-Free 스택에
     * 먼저 적재되며, 워커가 루프에서 꺼내어 자신의 Deque로 이동시킵니다.
     */
    alignas(SE_CACHE_LINE) std::atomic<JobPayload*> global_inbox = nullptr;

    /**
     * 시스템 내 미처리 작업 수 (힌트 카운터)
     *
     * EnqueuePayload에서 push 전에 증가, ExecutePayload에서 실행 전에 감소합니다.
     * 워커의 sleep predicate가 이 값만 확인하므로, 전체 deque 스캔을 회피합니다.
     */
    alignas(SE_CACHE_LINE) std::atomic<i64> pending_jobs = 0;

    /**
     * 끝나지 않은 작업 수 (Drain용)
     *
     * pending_jobs는 실행을 시작하는 순간 줄어들어 실행 중인 작업을 세지 못합니다.
     * 이 값은 EnqueuePayload에서 증가하고 ExecutePayload가 끝난 뒤에 감소합니다.
     */
    alignas(SE_CACHE_LINE) std::atomic<i64> active_jobs = 0;

    /** Drain이 끝났는지 여부. true가 된 뒤의 제출은 assert로 막습니다. */
    std::atomic<bool> drained = false;

    /** 워커 대기/깨우기용 동기화 객체 */
    TracyLockable(std::mutex, wake_mutex);
    std::condition_variable_any wake_cv;
};

template <typename Fn>
    requires std::invocable<Fn>
void JobSystem::Dispatch(Fn&& work_func, EJobPriority priority)
{
    JobPayload* payload = JobPayload::Create(std::forward<Fn>(work_func), priority);
    EnqueuePayload(payload);
}

template <typename Fn>
    requires std::invocable<Fn>
auto JobSystem::Submit(Fn&& work_func, EJobPriority priority)
{
    using ReturnType = std::invoke_result_t<Fn>;

    JobHandle<void> untyped_handle = JobHandle<void>::Create(1);
    auto counter = untyped_handle.GetSharedCounter();

    if constexpr (std::is_void_v<ReturnType>)
    {
        JobPayload* payload = JobPayload::Create(std::forward<Fn>(work_func), priority);
        payload->completion_counter = std::move(counter);

        EnqueuePayload(payload);
        return untyped_handle;
    }
    else
    {
        auto shared_state = std::make_shared<detail::JobSharedState<ReturnType>>();
        JobPayload* payload = JobPayload::Create([func = std::forward<Fn>(work_func), shared_state] mutable
        {
            shared_state->result.Emplace(std::invoke(func));
        }, priority);

        payload->completion_counter = std::move(counter);

        EnqueuePayload(payload);
        return JobHandle<ReturnType>{ untyped_handle, std::move(shared_state) };
    }
}

template <typename Fn>
    requires std::invocable<Fn>
auto JobSystem::Submit(
    Fn&& work_func,
    ArrayView<const JobHandle<void>> dependencies,
    EJobPriority priority
)
{
    using ReturnType = std::invoke_result_t<Fn>;

    JobHandle<void> untyped_handle = JobHandle<void>::Create(1);
    auto counter = untyped_handle.GetSharedCounter();

    auto process_dependencies_and_enqueue = [this, dependencies](JobPayload* payload)
    {
        // 유효한 의존성 개수를 카운트
        const usize dep_count = std::ranges::count_if(dependencies, [](const JobHandle<void>& dep)
        {
            return dep.IsValid();
        });

        // 의존성이 없으면 바로 전송(Enqueue)
        if (dep_count == 0)
        {
            EnqueuePayload(payload);
            return;
        }

        // 가드 카운트(+1): 등록 도중 모든 의존성이 해소되어도 payload가 조기 전송되는 것을 방지
        // relaxed가 안전한 이유: 이 store는 아래 AddWaiter CAS(release)보다 sequenced-before이며,
        // 콜백 스레드는 Decrement()의 exchange(acq_rel)를 통해 AddWaiter의 release와 동기화됩니다.
        payload->pending_deps.store(dep_count + 1, std::memory_order_relaxed);

        // 각 의존성의 JobCounter에 Waiter를 등록
        for (const JobHandle<void>& dep : dependencies)
        {
            if (!dep)
            {
                continue;
            }

            // dep의 Counter가 완료될 때, 이 JobPayload의 대기 카운트를 감소시키는 콜백 등록
            Optional<UniqueFunction<void()>> result = dep.GetCounter()->AddWaiter([this, payload]
            {
                // 가장 마지막 의존성이 payload를 Deque에 추가
                if (payload->pending_deps.fetch_sub(1, std::memory_order_acq_rel) == 1)
                {
                    EnqueuePayload(payload);
                }
            });

            // 등록 시점에 이미 선행 작업이 완료된 경우, 반환된 콜백을 바로 Invoke()
            if (result.HasValue())
            {
                result->Invoke();
            }
        }

        // 가드 카운트를 해제
        if (payload->pending_deps.fetch_sub(1, std::memory_order_acq_rel) == 1)
        {
            EnqueuePayload(payload);
        }
    };

    if constexpr (std::is_void_v<ReturnType>)
    {
        JobPayload* payload = JobPayload::Create(std::forward<Fn>(work_func), priority);
        payload->completion_counter = std::move(counter);

        process_dependencies_and_enqueue(payload);

        return untyped_handle;
    }
    else
    {
        auto shared_state = std::make_shared<detail::JobSharedState<ReturnType>>();
        JobPayload* payload = JobPayload::Create([func = std::forward<Fn>(work_func), shared_state] mutable
        {
            shared_state->result.Emplace(func());
        }, priority);

        payload->completion_counter = std::move(counter);

        process_dependencies_and_enqueue(payload);

        return JobHandle<ReturnType>{ untyped_handle, std::move(shared_state) };
    }
}

template <typename Fn>
    requires std::invocable<Fn, usize>
JobHandle<void> JobSystem::ParallelFor(usize in_count, usize batch_size, Fn work_func, EJobPriority priority)
{
    if (in_count == 0)
    {
        return {};
    }

    const usize batch_count = (in_count + batch_size - 1) / batch_size;
    JobHandle<void> handle = JobHandle<void>::Create(batch_count);

    for (usize batch = 0; batch < batch_count; ++batch)
    {
        const usize begin = batch * batch_size;
        const usize end = std::min(begin + batch_size, in_count);

        JobPayload* payload = JobPayload::Create([work = work_func, begin, end]
        {
            for (usize i = begin; i < end; ++i)
            {
                work(i);
            }
        }, priority);
        payload->completion_counter = handle.GetSharedCounter();

        EnqueuePayload(payload);
    }

    return handle;
}

template <typename T>
void JobSystem::DispatchTask(JobTask<T>&& task, EJobPriority priority)
{
    SE_ASSERT(task.handle, "Cannot dispatch an empty JobTask");
    SE_ASSERT(!task.handle.done(), "Cannot dispatch an already completed JobTask");

    // 소유권 이전
    auto handle = std::exchange(task.handle, nullptr);

    auto& promise = handle.promise();
    promise.detached = true;
    promise.completion_counter = nullptr;

    JobPayload* payload = JobPayload::Create([handle]
    {
        if (!handle.done())
        {
            handle.resume();
        }
    }, priority);

    EnqueuePayload(payload);
}

template <typename Fn>
    requires std::invocable<Fn>
          && traits::IsSpecializationOf<std::invoke_result_t<Fn>, JobTask>
void JobSystem::DispatchTask(Fn&& factory, EJobPriority priority)
{
    static_assert(
        !std::is_class_v<std::remove_cvref_t<Fn>> || std::is_empty_v<std::remove_cvref_t<Fn>>,
        "[JobSystem Error] DispatchTask requires a stateless (non-capturing) lambda! "
        "Please use a 'static' lambda: []() static -> JobTask<void> { ... }"
    );
    DispatchTask(std::invoke(std::forward<Fn>(factory)), priority);
}

template <typename T>
[[nodiscard]] JobHandle<T> JobSystem::SubmitTask(JobTask<T>&& task, EJobPriority priority)
{
    SE_ASSERT(task.handle, "Cannot submit an empty JobTask");
    SE_ASSERT(!task.handle.done(), "Cannot submit an already completed JobTask");

    // 소유권 이전
    auto handle = std::exchange(task.handle, nullptr);

    JobHandle<void> untyped_handle = JobHandle<void>::Create(1);
    auto counter = untyped_handle.GetSharedCounter();

    auto& promise = handle.promise();
    promise.detached = true;
    promise.completion_counter = std::move(counter);

    JobPayload* payload = JobPayload::Create([handle]
    {
        if (!handle.done())
        {
            handle.resume();
        }
    }, priority);

    if constexpr (std::is_void_v<T>)
    {
        EnqueuePayload(payload);
        return untyped_handle;
    }
    else
    {
        auto shared_state = std::make_shared<detail::JobSharedState<T>>();
        promise.shared_state = shared_state;

        EnqueuePayload(payload);
        return JobHandle<T>{ untyped_handle, std::move(shared_state) };
    }
}

template <typename Fn>
    requires std::invocable<Fn>
          && traits::IsSpecializationOf<std::invoke_result_t<Fn>, JobTask>
[[nodiscard]] auto JobSystem::SubmitTask(Fn&& factory, EJobPriority priority)
{
    static_assert(
        !std::is_class_v<std::remove_cvref_t<Fn>> || std::is_empty_v<std::remove_cvref_t<Fn>>,
        "[JobSystem Error] SubmitTask requires a stateless (non-capturing) lambda! "
        "Please use a 'static' lambda: []() static -> JobTask<void> { ... }"
    );
    return SubmitTask(std::invoke(std::forward<Fn>(factory)), priority);
}
} // namespace se
