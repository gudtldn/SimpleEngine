#include "SimpleEngine/Core/HAL/WindowSubsystem.h"

#include "SimpleEngine/App/ApplicationEvents.h"
#include "SimpleEngine/Core/Config/Config.h"
#include "SimpleEngine/Core/Engine/Engine.h"
#include "SimpleEngine/Core/HAL/WindowSettings.h"
#include "SimpleEngine/Core/Logging/Logging.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Subsystem/Legacy/SubsystemRegistration.h"

#include <ranges>


namespace se
{
SE_REGISTER_LEGACY_SUBSYSTEM(WindowSubsystem);

namespace
{
/** 설정값으로 메인 윈도우의 생성 파라미터를 만듭니다. */
WindowDesc MakeMainWindowDesc(const WindowSettings& settings)
{
    u32 flags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (settings.fullscreen) { flags |= SDL_WINDOW_FULLSCREEN; }
    if (settings.borderless) { flags |= SDL_WINDOW_BORDERLESS; }
    if (settings.resizable)  { flags |= SDL_WINDOW_RESIZABLE;  }

    return {
        .title = settings.title,
        .width = settings.width,
        .height = settings.height,
        .sdl_window_flags = flags,
    };
}
} // namespace

bool WindowSubsystem::Initialize()
{
    ConsoleLog(ELogLevel::Info, "Initializing Window Subsystem...");

    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
    {
        ConsoleLog(ELogLevel::Error, "SDL_InitSubSystem(VIDEO) failed: {}", SDL_GetError());
        return false;
    }
    ConsoleLog(ELogLevel::Info, "SDL_InitSubSystem(VIDEO) succeeded");

    // raw SDL 이벤트를 구독
    if (ApplicationEvents* events = Engine::Get().GetApplicationEvents())
    {
        sdl_event_handle = events->on_sdl_event.Add([this](const SDL_Event& event)
        {
            OnSDLEvent(event);
        });
    }
    else
    {
        ConsoleLog(ELogLevel::Warning, "WindowSubsystem: ApplicationEvents is not set, SDL events are not subscribed");
    }

    ConsoleLog(ELogLevel::Info, "Creating main window...");

    const auto window_result = CreateWindow(MakeMainWindowDesc(Engine::GetConfig().Get<WindowSettings>()));
    if (!window_result)
    {
        ConsoleLog(ELogLevel::Error, "{}", window_result.Error().What());
        return false;
    }
    main_window_id = *window_result;

    SDL_ShowWindow(GetWindow(main_window_id));
    ConsoleLog(ELogLevel::Info, "Main window created");

    ConsoleLog(ELogLevel::Info, "Window Subsystem initialized");
    return true;
}

void WindowSubsystem::Release()
{
    ConsoleLog(ELogLevel::Info, "Releasing Window Subsystem...");

    // 이벤트 구독 해제
    sdl_event_handle.Reset();

    for (const auto& [native_handle, _] : windows | std::views::values)
    {
        SDL_DestroyWindow(native_handle);
    }
    windows.Clear();
    main_window_id = 0;
    focused_window_id = 0;

    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

Expected<SDL_WindowID, WindowCreateError> WindowSubsystem::CreateWindow(const WindowDesc& window_desc)
{
    const char* window_title_c = window_desc.title.CStr();
    SDL_Window* new_window = SDL_CreateWindow(
        window_title_c,
        static_cast<int>(window_desc.width),
        static_cast<int>(window_desc.height),
        window_desc.sdl_window_flags
    );

    if (!new_window)
    {
        return Unexpected<WindowCreateError>{
            WindowCreateError::CreationFailed,
            String::Format("SDL_CreateWindow failed: {}", SDL_GetError())
        };
    }

    const SDL_WindowID new_window_id = SDL_GetWindowID(new_window);
    RegisterWindow(new_window_id, new_window, window_desc);

    // GPU Claim은 RenderSubsystem에서 등록된 Delegate에서 수행
    on_window_created.Broadcast(new_window_id, new_window, window_desc);

    return new_window_id;
}

bool WindowSubsystem::DestroyWindow(SDL_WindowID window_id)
{
    if (!windows.Contains(window_id) || window_id == main_window_id)
    {
        return false;
    }

    SDL_Window* window = windows.FindChecked(window_id).native_handle;

    // 파괴 직전 Broadcast -> RenderSubsystem이 GPU Release 수행
    on_window_destroyed.Broadcast(window_id, window);

    SDL_DestroyWindow(window);
    UnregisterWindow(window_id);
    return true;
}

SDL_Window* WindowSubsystem::GetWindow(SDL_WindowID window_id) const
{
    return windows.Find(window_id).Map([](const WindowEntry& entry)
    {
        return entry.native_handle;
    })
    .ValueOrDefault();
}

Optional<const WindowDesc&> WindowSubsystem::GetWindowDesc(SDL_WindowID window_id) const
{
    return windows.Find(window_id).Map([](const WindowEntry& entry) -> const WindowDesc&
    {
        return entry.desc;
    });
}

Optional<const WindowEntry&> WindowSubsystem::GetWindowEntry(SDL_WindowID window_id) const
{
    return windows.Find(window_id);
}

bool WindowSubsystem::HasWindow(SDL_WindowID window_id) const
{
    return windows.Contains(window_id);
}

u32 WindowSubsystem::GetWindowCount() const
{
    return static_cast<u32>(windows.Len());
}

bool WindowSubsystem::IsFullscreen(SDL_WindowID window_id) const
{
    if (SDL_Window* window = GetWindow(window_id))
    {
        return (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
    }
    return false;
}

// ReSharper disable once CppMemberFunctionMayBeConst
void WindowSubsystem::SetFullscreen(SDL_WindowID window_id, bool fullscreen) // NOLINT(*-make-member-function-const)
{
    if (SDL_Window* window = GetWindow(window_id))
    {
        if (IsFullscreen(window_id) != fullscreen)
        {
            SDL_SetWindowFullscreen(window, fullscreen);
        }
    }
}

void WindowSubsystem::RegisterWindow(SDL_WindowID window_id, SDL_Window* window, const WindowDesc& desc)
{
    windows.Emplace(window_id, WindowEntry{
        .native_handle = window,
        .desc = desc,
    });
}

void WindowSubsystem::UnregisterWindow(SDL_WindowID window_id)
{
    windows.Remove(window_id);
}

void WindowSubsystem::OnSDLEvent(const SDL_Event& event)
{
    switch (event.type)
    {
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        focused_window_id = event.window.windowID;
        on_window_focus_gained.Broadcast(event.window.windowID);
        break;

    case SDL_EVENT_WINDOW_FOCUS_LOST:
        on_window_focus_lost.Broadcast(event.window.windowID);
        if (focused_window_id == event.window.windowID)
        {
            focused_window_id = 0;
        }
        break;

    case SDL_EVENT_WINDOW_RESIZED:
        on_window_resized.Broadcast(
            event.window.windowID,
            static_cast<u32>(event.window.data1),
            static_cast<u32>(event.window.data2)
        );
        break;

    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        on_window_close_requested.Broadcast(event.window.windowID);
        break;

    default:
        break;
    }
}
} // namespace se


SE_REFLECT_BEGIN(se::WindowDesc)
    SE_FIELD(title)
    SE_FIELD(width)
    SE_FIELD(height)
    SE_FIELD(sdl_window_flags)
SE_REFLECT_END()

SE_REFLECT_BEGIN(se::WindowEntry)
    SE_FIELD(native_handle)
    SE_FIELD(desc)
SE_REFLECT_END()

SE_REFLECT_BEGIN(se::WindowSubsystem)
    SE_BASE(se::LegacySubsystemBase)
    SE_FIELD(on_window_created)
    SE_FIELD(on_window_destroyed)
    SE_FIELD(on_window_focus_gained)
    SE_FIELD(on_window_focus_lost)
    SE_FIELD(on_window_resized)
    SE_FIELD(on_window_close_requested)
    SE_FIELD(main_window_id)
    SE_FIELD(focused_window_id)
    SE_FIELD(windows)
    SE_FIELD(sdl_event_handle)
SE_REFLECT_END()
