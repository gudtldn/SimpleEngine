#pragma once

#include "SimpleEngine/App/ApplicationEvents.h"
#include "SimpleEngine/Core/Container/ArrayView.h"
#include "SimpleEngine/Core/Container/String.h"
#include "SimpleEngine/Core/Subsystem/FrameScheduler.h"
#include "SimpleEngine/Core/Subsystem/SubsystemCollection.h"
#include "SimpleEngine/Core/Subsystem/SubsystemRegistration.h"
#include "SimpleEngine/Core/Time/FrameClock.h"
#include "SimpleEngine/Core/Types/Path.h"

#include <atomic>
#include <memory>


namespace se
{
// forward declaration
class AsyncFileIO;
class Config;
class JobSystem;

/** Application 초기화에 필요한 정보 */
struct ApplicationDesc
{
    String app_name;
    Path project_file;

    // 초기화 할 Subsystem 목록
    ArrayView<const SubsystemDesc* const> subsystems = SubsystemRegistry::GetInstance().GetAll();
};

/** 엔진의 전체 수명 주기를 관리하는 클래스 */
class SE_CORE_API Application final
{
public:
    Application();
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    Application(Application&&) = delete;
    Application& operator=(Application&&) = delete;

public:
    /**
     * 엔진을 시작합니다. 실패하면 false를 반환합니다.
     * @note 실패한 경우를 포함해 한 번만 부를 수 있습니다. 다시 시작하려면 Application을 새로 만듭니다.
     */
    [[nodiscard]] bool Initialize(const ApplicationDesc& desc);

    /** 한 프레임을 실행합니다. */
    void Tick();

    /** Initialize의 반대 순서로 정리합니다. */
    void Release();

    /** 플랫폼 이벤트를 구독자에게 알립니다. */
    void HandleEvent(const SDL_Event& event);

public:
    /** 정상 종료를 요청합니다. */
    void RequestQuit() { quit_requested = true; }

    /** 오류로 인한 종료를 요청합니다. */
    void RequestErrorQuit()
    {
        // 종료 요청을 본 스레드가 오류 여부도 볼 수 있도록 has_error를 먼저 저장
        has_error = true;
        quit_requested = true;
    }

    [[nodiscard]] bool IsQuitRequested() const { return quit_requested; }
    [[nodiscard]] bool HasError() const { return has_error; }

    /** 목표 FPS를 바꿉니다. 다음 프레임부터 적용되며, 0이면 제한하지 않습니다. */
    void SetTargetFps(u32 fps) { target_fps = fps; }
    [[nodiscard]] u32 GetTargetFps() const { return target_fps; }

    [[nodiscard]] Config& GetConfig() const { return *config; }
    [[nodiscard]] ApplicationEvents& GetEvents() { return events; }
    [[nodiscard]] const FrameClock& GetFrameClock() const { return frame_clock; }

private:
    std::atomic<bool> quit_requested = false;
    std::atomic<bool> has_error = false;

    // Initialize를 부른 적이 있는지 검사
    bool was_initialized = false;

    // 목표 FPS (0이면 제한 없음)
    u32 target_fps = 0;

    // 이전 Tick의 시작 시각 (SDL 시작 기준)
    Duration last_tick_time;

    std::unique_ptr<Config> config;
    ApplicationEvents events;
    FrameClock frame_clock;
    FrameScheduler frame_scheduler;

    std::unique_ptr<JobSystem> job_system;
    std::unique_ptr<AsyncFileIO> async_file_io;

    SubsystemCollection subsystems;
};
} // namespace se
