#include "SimpleEngine/App/Legacy/Application.h"

#include "SimpleEngine/App/PerformanceSettings.h"
#include "SimpleEngine/Asset/AssetSubsystem.h"
#include "SimpleEngine/Core/Config/Config.h"
#include "SimpleEngine/Core/Engine/Engine.h"
#include "SimpleEngine/Core/HAL/CpuInfo.h"
#include "SimpleEngine/Core/HAL/Platform.h"
#include "SimpleEngine/Core/HAL/WindowSubsystem.h"
#include "SimpleEngine/Core/Input/InputSubsystem.h"
#include "SimpleEngine/Core/Logging/LogBackendManager.h"
#include "SimpleEngine/Core/Logging/Logging.h"
#include "SimpleEngine/Core/Logging/Backends/ConsoleBackend.h"
#include "SimpleEngine/Core/Logging/Backends/FileBackend.h"
#include "SimpleEngine/Utility/Debug.h"
#include "SimpleEngine/Utility/StringUtils.h"

#include "SDL3/SDL.h"
#include "tracy/Tracy.hpp"

#define RETURN_IF_FAILED(x) do { if (!(x)) { ConsoleLog(ELogLevel::Error, "Initialize Failed!: {}", #x); return; } } while (false);


namespace se
{
u32 LegacyApplication::target_fps = 240;
f64 LegacyApplication::target_frame_time = 1.0 / static_cast<f64>(target_fps);

LegacyApplication* LegacyApplication::instance = nullptr;


LegacyApplication::LegacyApplication(EApplicationMode in_application_mode)
    : application_mode(in_application_mode)
{
    SE_ASSERT(!instance, "Application instance already exists!");
    instance = this;
}

LegacyApplication::~LegacyApplication()
{
    // Engine이 읽는 frame_clock과 events가 Engine보다 먼저 사라지지 않도록 Engine을 먼저 해제합니다.
    engine_instance.reset();

    instance = nullptr;
}

LegacyApplication& LegacyApplication::Get()
{
    SE_ASSERT(instance, "Application instance is null! Startup must be called first.");
    return *instance;
}

void LegacyApplication::Startup(const Optional<Path>& project_file)
{
    platform::SetCurrentThreadName("Main Thread");

    // add log backends
    {
        LogBackendManager& manager = LogBackendManager::Get();

        manager.AddBackend<ConsoleBackend>(SE_BUILD_DEBUG ? ELogColorMode::Always : ELogColorMode::Auto);
    }

    // 프로젝트 루트를 정하지 못하면 시작하지 않습니다.
    project_file_path = project_file.ValueOrDefault();
    const auto project_root = platform::ResolveProjectRoot(project_file_path);
    if (!project_root.HasValue())
    {
        ConsoleLog(ELogLevel::Error, "Invalid project file: '{}'. Use --project <path to .seproject>.", project_file_path);
        return;
    }

    LogBackendManager::Get().AddBackend<FileBackend>(*project_root / "Logs/latest.log");

    ConsoleLog(ELogLevel::Info, "startup");

    {
        using PairType = std::pair<bool, String>;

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
            | std::views::transform([](const PairType& p) { return p.second.Bytes(); });

        auto off_view = features
            | std::views::filter([](const PairType& p) { return !p.first; })
            | std::views::transform([](const PairType& p) { return p.second.Bytes(); });

        ConsoleLog(ELogLevel::Debug, "CPU Features:");
        ConsoleLog(ELogLevel::Debug, "- On:  {}", str::Join(on_view, ", "));
        ConsoleLog(ELogLevel::Debug, "- Off: {}", str::Join(off_view, ", "));
    }

    cpu_info::ValidateSimdSupport();

    RETURN_IF_FAILED(PreInitialize());
    RegisterSubsystems();
    RETURN_IF_FAILED(InitializeEngine());

    // 설정을 읽고 나서 목표 FPS와 델타 상한을 적용
    {
        const auto performance_settings = Engine::GetConfig().Get<PerformanceSettings>();
        SetTargetFps(performance_settings.target_fps);
        frame_clock.SetMaxDelta(Duration::FromSeconds(performance_settings.max_delta_seconds));
    }

    RETURN_IF_FAILED(PostInitialize());
    is_initialized = true;

    MainLoop();
}

void LegacyApplication::Shutdown()
{
    PreRelease();
    ReleaseEngine();
    PostRelease();

    ConsoleLog(ELogLevel::Info, "shutdown");
}

void LegacyApplication::MainLoop()
{
    is_running = true;

    u64 last_frame_ns = SDL_GetTicksNS();
    while (is_running && !quit_requested)
    {
        ZoneScoped;

        {
            ZoneScopedN("Frame Tick");

            // 프레임 시작에 실제 경과 시간으로 시간을 갱신
            const u64 frame_start_ns = SDL_GetTicksNS();
            frame_clock.Tick(Duration::FromNanoseconds(static_cast<i64>(frame_start_ns - last_frame_ns)));
            last_frame_ns = frame_start_ns;

            ProcessPlatformEvents();

            Update(frame_clock.GetDelta().AsSeconds());

            Render();

            // TODO: 임시 코드. InputSubsystem이 FrameEnd 단계에 EndFrame을 직접 등록하면 제거
            if (InputSubsystem* input_sys = engine_instance->GetSubsystem<InputSubsystem>())
            {
                input_sys->EndFrame();
            }
        }
        {
            ZoneScopedN("Frame Wait");

            const Duration elapsed = Duration::FromNanoseconds(static_cast<i64>(SDL_GetTicksNS() - last_frame_ns));
            const Duration time_to_wait = Duration::FromSeconds(target_frame_time) - elapsed;

            if (time_to_wait > Duration::Zero())
            {
                SDL_DelayPrecise(static_cast<u64>(time_to_wait.AsNanoseconds()));
            }
        }

        FrameMark;
    }
}

bool LegacyApplication::PreInitialize()
{
    engine_instance = std::make_unique<Engine>(project_file_path);
    if (engine_instance == nullptr)
    {
        ConsoleLog(ELogLevel::Error, "Failed to create engine instance!");
        return false;
    }

    engine_instance->SetFrameClock(&frame_clock);
    engine_instance->SetApplicationEvents(&events);
    return true;
}

void LegacyApplication::RegisterSubsystems()
{
    engine_instance->LoadRegisteredSubsystems();
}

bool LegacyApplication::InitializeEngine()
{
    if (!events.Initialize())
    {
        return false;
    }

    if (!engine_instance->Initialize())
    {
        ConsoleLog(ELogLevel::Error, "Engine failed to initialize!");
        return false;
    }
    return true;
}

bool LegacyApplication::PostInitialize()
{
    // 이벤트 핸들러 등록
    events.on_quit_requested.Add([this]
    {
        RequestQuit();
    })
    .Detach();

    // 윈도우 닫기 이벤트 핸들러 등록
    if (WindowSubsystem* window_sys = engine_instance->GetSubsystem<WindowSubsystem>())
    {
        window_sys->on_window_close_requested.Add([this, window_sys](SDL_WindowID window_id)
        {
            if (window_id == window_sys->GetMainWindowID())
            {
                RequestQuit();
            }
            else
            {
                window_sys->DestroyWindow(window_id);
            }
        }).Detach();
    }

    return true;
}

void LegacyApplication::ProcessPlatformEvents()
{
    events.PollEvents();
}

void LegacyApplication::Update(f64 delta_time)
{
    engine_instance->UpdateFrame(delta_time);

    if (AssetSubsystem* asset = engine_instance->GetSubsystem<AssetSubsystem>())
    {
        asset->EndFrame();
    }
}

void LegacyApplication::Render()
{
}

void LegacyApplication::PreRelease()
{
}

void LegacyApplication::ReleaseEngine()
{
    if (is_initialized)
    {
        engine_instance->Release();
        events.Release();
    }
}

void LegacyApplication::PostRelease()
{
}
} // namespace se
