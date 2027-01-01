#include "SimpleEngine/App/Application.h"

#include "SimpleEngine/App/PerformanceSettings.h"
#include "SimpleEngine/Core/Concurrency/AsyncFileIO.h"
#include "SimpleEngine/Core/Concurrency/JobAllocator.h"
#include "SimpleEngine/Core/Concurrency/JobSystem.h"
#include "SimpleEngine/Core/Config/Config.h"
#include "SimpleEngine/Core/Container/Array.h"
#include "SimpleEngine/Core/FileSystem/VFS.h"
#include "SimpleEngine/Core/HAL/CpuInfo.h"
#include "SimpleEngine/Core/HAL/Platform.h"
#include "SimpleEngine/Core/Logging/LogBackendManager.h"
#include "SimpleEngine/Core/Logging/Logging.h"
#include "SimpleEngine/Core/Logging/Backends/ConsoleBackend.h"
#include "SimpleEngine/Core/Logging/Backends/FileBackend.h"
#include "SimpleEngine/Utility/Debug.h"
#include "SimpleEngine/Utility/StringUtils.h"

#include "tracy/Tracy.hpp"

#include <ranges>
#include <utility>


namespace se
{
namespace
{
/** CPU가 지원하는 SIMD 기능을 로그로 남깁니다. */
void LogCpuFeatures()
{
    using PairType = std::pair<bool, StringView>;

    Array<PairType> features{
        { cpu_info::HasSSE(), "SSE" },
        { cpu_info::HasSSE2(), "SSE2" },
        { cpu_info::HasSSE3(), "SSE3" },
        { cpu_info::HasSSSE3(), "SSSE3" },
        { cpu_info::HasSSE4_1(), "SSE4.1" },
        { cpu_info::HasSSE4_2(), "SSE4.2" },
        { cpu_info::HasFMA3(), "FMA3" },
        { cpu_info::HasFMA4(), "FMA4" },
        { cpu_info::HasAVX(), "AVX" },
        { cpu_info::HasAVX2(), "AVX2" },
        { cpu_info::HasAVX512F(), "AVX512F" },
        { cpu_info::HasNEON(), "NEON" },
    };

    auto on_view = features
        | std::views::filter([](const PairType& p) { return p.first; })
        | std::views::transform([](const PairType& p) { return p.second; });

    auto off_view = features
        | std::views::filter([](const PairType& p) { return !p.first; })
        | std::views::transform([](const PairType& p) { return p.second; });

    ConsoleLog(ELogLevel::Debug, "CPU Features:");
    ConsoleLog(ELogLevel::Debug, "- On:  {}", str::Join(on_view, ", "));
    ConsoleLog(ELogLevel::Debug, "- Off: {}", str::Join(off_view, ", "));
}
} // namespace

Application::Application() = default;
Application::~Application() = default;

bool Application::Initialize(const ApplicationDesc& desc)
{
    SE_ASSERT(!was_initialized, "Application: Initialize can only be called once. Create a new Application instead.");
    was_initialized = true;

    platform::SetCurrentThreadName("Main Thread");
    LogBackendManager::Get().AddBackend<ConsoleBackend>(SE_BUILD_DEBUG ? ELogColorMode::Always : ELogColorMode::Auto);

    // 프로젝트 루트가 없다면 프로그램 종료
    const auto project_root = platform::ResolveProjectRoot(desc.project_file);
    if (!project_root.HasValue())
    {
        ConsoleLog(ELogLevel::Error, "Application: invalid project file: '{}'. Use --project <path to .seproject>.", desc.project_file);
        return false;
    }
    const Path& root_path = *project_root;

    LogBackendManager::Get().AddBackend<FileBackend>(root_path / "Logs/latest.log");
    ConsoleLog(ELogLevel::Info, "startup");

    LogCpuFeatures();
    cpu_info::ValidateSimdSupport();

    SDL_SetAppMetadata(desc.app_name.CStr(), nullptr, nullptr);
    if (!SDL_Init(0))
    {
        ConsoleLog(ELogLevel::Fatal, "Application: SDL_Init failed: {}", SDL_GetError());
        Release();
        return false;
    }

    // 설정 레이어별 폴더: 엔진(EngineCore/Config), 프로젝트(Config), 개인(Saved/Config)
    config = std::make_unique<Config>(root_path / "EngineCore/Config", root_path / "Config", root_path / "Saved/Config");

    const auto performance_settings = config->Get<PerformanceSettings>();
    target_fps = performance_settings.target_fps;
    frame_clock.SetMaxDelta(Duration::FromSeconds(performance_settings.max_delta_seconds));

    // TODO: EngineCore가 Editor 폴더까지 알지 않도록, 모듈이 자기 폴더를 직접 마운트하게 수정
    VFS& vfs = VFS::Get();
    vfs.Mount("CoreAssets", root_path / "EngineCore/Assets");
    vfs.Mount("CoreShader", root_path / "EngineCore/Shaders");
    vfs.Mount("EditorAssets", root_path / "Editor/Assets");
    vfs.Mount("EditorShader", root_path / "Editor/Shaders");
    vfs.Mount("Cache", root_path / "Saved/Cache");
    vfs.Mount("Logs", root_path / "Logs");
    vfs.EnsureDirectories({ "Cache", "Logs" });

    job_system = std::make_unique<JobSystem>();
    async_file_io = std::make_unique<AsyncFileIO>();

    if (!events.Initialize())
    {
        Release();
        return false;
    }
    events.on_quit_requested.Add([this]
    {
        RequestQuit();
    })
    .Detach();

    // TODO: 추후 플러그인 기능 만들면 Subsystem을 추가하기 전에 플러그인 모듈 먼저 로드
    for (const SubsystemDesc* subsystem_desc : desc.subsystems)
    {
        subsystems.Add(*subsystem_desc);
    }
    if (!subsystems.Initialize(*this))
    {
        ConsoleLog(ELogLevel::Error, "Application: subsystems failed to initialize");
        Release();
        return false;
    }
    subsystems.RegisterFrameSchedule(frame_scheduler);

    last_tick_time = Duration::FromNanoseconds(static_cast<i64>(SDL_GetTicksNS()));
    return true;
}

void Application::Tick()
{
    const Duration now = Duration::FromNanoseconds(static_cast<i64>(SDL_GetTicksNS()));
    frame_clock.Tick(now - last_tick_time);
    last_tick_time = now;

    for (usize phase = 0; phase < enum_utility::Count<EFramePhase>(); ++phase)
    {
        const EFramePhase frame_phase = static_cast<EFramePhase>(phase);

        // PostUpdate까지 쌓인 메인 스레드 작업을 Render 전에 실행
        if (frame_phase == EFramePhase::Render)
        {
            ZoneScopedN("MainThreadJobs");
            job_system->ExecuteMainThreadJobs();
        }
        frame_scheduler.Schedule(frame_phase);
    }
}

void Application::Release()
{
    // Subsystem을 해제하기 전에 남은 작업을 모두 종료
    if (job_system)
    {
        job_system->Drain();
    }

    // 등록된 함수가 Subsystem을 참조하므로 먼저 정리
    frame_scheduler.Clear();
    subsystems.Release();
    events.Release();

    if (job_system)
    {
        async_file_io.reset();
        job_system.reset();
        job_allocator::Shutdown();
    }

    config.reset();
    SDL_Quit();

    ConsoleLog(ELogLevel::Info, "shutdown");
}

void Application::HandleEvent(const SDL_Event& event)
{
    events.HandleEvent(event);
}
} // namespace se
