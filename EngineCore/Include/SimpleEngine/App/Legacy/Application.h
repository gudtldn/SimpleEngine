#pragma once

#include "SimpleEngine/App/ApplicationEvents.h"
#include "SimpleEngine/Core/Container/String.h"
#include "SimpleEngine/Core/Time/FrameClock.h"
#include "SimpleEngine/Core/Container/Optional.h"
#include "SimpleEngine/Core/HAL/PlatformTypes.h"
#include "SimpleEngine/Core/Types/Path.h"

#include <algorithm>
#include <atomic>
#include <memory>


namespace se
{
// forward declaration
class Engine;

enum class EApplicationMode : u8
{
    GameClient,
    Editor,
    GameServer,
};

/**
 * 애플리케이션의 전체 수명 주기와 전역 상태를 관리하는 기본 클래스
 */
class [[deprecated("Use se::Application and se::Run instead.")]] SE_CORE_API LegacyApplication
{
public:
    explicit LegacyApplication(EApplicationMode in_application_mode = EApplicationMode::GameClient);
    virtual ~LegacyApplication();

    LegacyApplication(const LegacyApplication&) = delete;
    LegacyApplication& operator=(const LegacyApplication&) = delete;
    LegacyApplication(LegacyApplication&&) = delete;
    LegacyApplication& operator=(LegacyApplication&&) = delete;

    static LegacyApplication& Get();

public:
    /**
     * 애플리케이션을 시작하고 메인 루프를 실행합니다.
     *
     * @param project_file 프로젝트 파일(.seproject) 경로
     * @note 출시 빌드에서는 무시되고, 개발 빌드에서 값이 없거나 파일이 아니면 시작하지 않습니다.
     */
    virtual void Startup(const Optional<Path>& project_file);

    virtual void Shutdown();

private:
    void MainLoop();

public:
    [[nodiscard]] bool IsInitialized() const { return is_initialized; }
    [[nodiscard]] bool IsRunning() const { return is_running; }

    // Application 종료 관련
    void RequestQuit() { quit_requested = true; }
    [[nodiscard]] bool IsQuitRequested() const { return quit_requested; }

    /** 애플리케이션이 실행 중인 모드를 지정하는 현재 애플리케이션 모드를 가져옵니다. */
    [[nodiscard]] EApplicationMode GetApplicationMode() const { return application_mode; }

    /** 엔진의 실제 시간(델타, 누적, 프레임 번호)을 읽는 시계를 반환합니다. */
    [[nodiscard]] const FrameClock& GetFrameClock() const { return frame_clock; }

protected:
    // 초기화 단계
    virtual bool PreInitialize();
    virtual void RegisterSubsystems();
    virtual bool InitializeEngine();
    virtual bool PostInitialize();

    // 메인 루프의 각 단계
    virtual void ProcessPlatformEvents();
    virtual void Update(f64 delta_time);

    virtual void Render();

    // 종료 단계
    virtual void PreRelease();
    virtual void ReleaseEngine();
    virtual void PostRelease();

public:
    [[nodiscard]] static u32 GetTargetFps()
    {
        return target_fps;
    }

    static void SetTargetFps(u32 new_fps)
    {
        target_fps = new_fps;
        target_frame_time = 1.0 / static_cast<f64>(target_fps);
    }

protected:
    std::unique_ptr<Engine> engine_instance;
    EApplicationMode application_mode;

    // Engine 생성에 넘길 프로젝트 파일 경로
    Path project_file_path;

private:
    static LegacyApplication* instance;

    // 프레임 pacing 정책
    static u32 target_fps;        // 목표 FPS
    static f64 target_frame_time; // 목표 FPS 시간

    // SDL 앱 이벤트
    ApplicationEvents events;

    // 엔진의 실제 시간. 프레임 시작에 MainLoop가 갱신합니다.
    FrameClock frame_clock;

    // Loop 제어 변수
    bool is_initialized = false;
    bool is_running = false;
    std::atomic<bool> quit_requested = false;
};
} // namespace se
