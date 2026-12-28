#pragma once

#include "SimpleEngine/Core/Functional/MultiDelegate.h"
#include "SimpleEngine/Core/Types/Path.h"

#include "SDL3/SDL.h"


namespace se
{
/**
 * SDL 이벤트 폴링 및 브로드캐스팅을 담당하는 앱 이벤트
 */
class SE_CORE_API ApplicationEvents
{
public:
    ApplicationEvents() = default;
    ~ApplicationEvents() = default;

    ApplicationEvents(const ApplicationEvents&) = delete;
    ApplicationEvents& operator=(const ApplicationEvents&) = delete;
    ApplicationEvents(ApplicationEvents&&) = delete;
    ApplicationEvents& operator=(ApplicationEvents&&) = delete;

public:
    /** SDL 이벤트 시스템을 초기화합니다. */
    [[nodiscard]] bool Initialize();

    /** SDL 이벤트 시스템을 해제합니다. */
    void Release();

    /** 매 프레임 호출하여 SDL 이벤트를 폴링하고 Delegate를 Broadcast합니다. */
    [[deprecated("Use se::Run, or poll SDL events and pass each one to HandleEvent().")]]
    void PollEvents();

    /** SDL 이벤트를 Broadcast합니다. */
    void HandleEvent(const SDL_Event& event);

public:
    /** SDL 이벤트가 발생할 때마다 Broadcast됩니다. */
    MultiDelegate<void(const SDL_Event&)> on_sdl_event;

    /** SDL_EVENT_QUIT 이벤트 발생 시 Broadcast됩니다. */
    MultiDelegate<void()> on_quit_requested;

    /**
     * OS에서 파일이 드롭되었을 때 Broadcast됩니다. (탐색기 -> 에디터 창)
     * @param file_path 드롭된 파일의 물리 경로
     */
    MultiDelegate<void(const Path& file_path)> on_file_dropped;
};
} // namespace se
