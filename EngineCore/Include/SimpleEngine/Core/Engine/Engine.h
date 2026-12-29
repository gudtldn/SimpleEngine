#pragma once

#include "SimpleEngine/Core/Container/Array.h"
#include "SimpleEngine/Core/Container/HashMap.h"
#include "SimpleEngine/Core/Reflection/TypeId.h"
#include "SimpleEngine/Core/Types/Path.h"

#include <concepts>
#include <memory>


namespace se
{
// forward declaration
class ApplicationEvents;
class AsyncFileIO;
class Config;
class FrameClock;
class IUpdatable;
class JobSystem;
class LegacySubsystemBase;

/**
 * 엔진의 핵심 기능을 담당하는 클래스입니다.
 * Subsystem의 Register, Initialize, Release 및 Update와 같은 동작을 관리합니다.
 */
class [[deprecated("Use se::Application instead.")]] SE_CORE_API Engine
{
public:
    /**
     * @param project_file 프로젝트 파일(.seproject) 경로. 출시 빌드에서는 무시되고 실행 파일 디렉토리가 루트입니다.
     */
    explicit Engine(const Path& project_file);
    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    Engine(Engine&&) = delete;
    Engine& operator=(Engine&&) = delete;

public:
    static Engine& Get();

    void SetFrameClock(const FrameClock* in_frame_clock) { frame_clock = in_frame_clock; }

    /** 프레임 시계를 반환합니다. 설정되지 않았으면 nullptr입니다. */
    [[nodiscard]] const FrameClock* GetFrameClock() const { return frame_clock; }

    void SetApplicationEvents(ApplicationEvents* in_events) { application_events = in_events; }

    /** 앱 이벤트를 반환합니다. */
    [[nodiscard]] ApplicationEvents* GetApplicationEvents() const { return application_events; }

    /** Engine의 raw delta(초)를 반환합니다. */
    [[nodiscard]] static f64 GetDeltaTime();

    /** Engine의 누적 경과 시간(초)를 반환합니다. */
    [[nodiscard]] static f64 GetElapsedTime();

    /** Engine의 현재 프레임 카운트를 반환합니다. */
    [[nodiscard]] static u64 GetFrameCount();

    /** 엔진이 소유한 설정(Config)을 반환합니다. */
    [[nodiscard]] static Config& GetConfig();

    /** 프로젝트 루트 디렉토리를 반환합니다. */
    [[nodiscard]] static const Path& GetProjectRoot();

public:
    /**
     * 전역 레지스트리에 자동 등록된 서브시스템들을 엔진에 로드합니다.
     *
     * 프로그램 시작 시 SE_REGISTER_LEGACY_SUBSYSTEM 매크로에 의해 전역 레지스트리에 등록된
     * 서브시스템 팩토리 함수들을 실행하여 각 서브시스템의 인스턴스를 생성합니다.
     * 이 함수는 엔진 초기화 과정에서 반드시 한 번만 호출되어야 합니다.
     */
    void LoadRegisteredSubsystems();

    /**
     * 등록된 Subsystem을 가져옵니다.
     * @return 등록된 Subsystem 포인터. 없을 경우 nullptr를 반환합니다.
     */
    [[nodiscard]] LegacySubsystemBase* GetSubsystem(TypeId type_id) const;

    /**
     * 등록된 Subsystem을 가져옵니다.
     * @return 등록된 T 타입의 Subsystem 포인터. 없을 경우 nullptr를 반환합니다.
     */
    template <typename T>
        requires std::derived_from<T, LegacySubsystemBase>
    [[nodiscard]] T* GetSubsystem() const;

public:
    /** Engine을 초기화 합니다 */
    [[nodiscard]] bool Initialize();

    /** Engine이 가지고 있던 객체를 정리합니다. */
    void Release();

    /** 모든 Subsystem에 대해 위상 정렬된 순서대로 Update을 호출합니다. */
    void UpdateFrame(f64 in_delta_time);

private:
    /** 모든 Subsystem을 위상 정렬된 순서대로 초기화 합니다. */
    [[nodiscard]] bool InitializeAllSubsystems();

    /** 모든 Subsystem을 위상 정렬된 순서의 역순으로 정리합니다. */
    void ReleaseAllSubsystems();

    /**
     * 의존성 그래프를 기반으로 서브시스템의 실행 순서를 위상 정렬합니다.
     * 순환 의존성이 발견되면 false를 반환합니다.
     *
     * @see https://en.wikipedia.org/wiki/Topological_sorting
     */
    [[nodiscard]] bool SortSubsystems();

private:
    struct UpdatableEntry
    {
        IUpdatable* updatable;
        StringView name;
    };

private:
    static Engine* instance;

    // Type별 Subsystem 목록
    HashMap<TypeId, std::unique_ptr<LegacySubsystemBase>> subsystems;

    // 초기화/종료 순서 관리를 위한 벡터
    Array<LegacySubsystemBase*> sorted_subsystems;

    // Update가 필요한 Subsystem 목록
    Array<UpdatableEntry> updatable_systems;

    // 프로젝트 루트 디렉토리
    Path project_root;

    // 엔진, 프로젝트, 개인 레이어를 병합해 제공하는 설정
    std::unique_ptr<Config> config;

    // JobSystem의 싱글톤 Instance를 Engine에서 관리하기 위한 포인터
    std::unique_ptr<JobSystem> job_system;

    // AsyncFileIO의 싱글톤 Instance를 Engine에서 관리하기 위한 포인터
    std::unique_ptr<AsyncFileIO> async_io_service;

    const FrameClock* frame_clock = nullptr;
    ApplicationEvents* application_events = nullptr;
};

template <typename T>
    requires std::derived_from<T, LegacySubsystemBase>
T* Engine::GetSubsystem() const
{
    return static_cast<T*>(GetSubsystem(TypeId::Of<T>()));
}
} // namespace se
