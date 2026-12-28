#include "SimpleEngine/App/ApplicationEvents.h"

#include "SimpleEngine/Core/Logging/Logging.h"


namespace se
{
bool ApplicationEvents::Initialize()
{
    if (!SDL_InitSubSystem(SDL_INIT_EVENTS))
    {
        ConsoleLog(ELogLevel::Error, "SDL_InitSubSystem(EVENTS) failed: {}", SDL_GetError());
        return false;
    }
    return true;
}

void ApplicationEvents::Release()
{
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
}

// ReSharper disable once CppMemberFunctionMayBeConst
void ApplicationEvents::PollEvents() // NOLINT(*-make-member-function-const)
{
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        HandleEvent(event);
    }
}

void ApplicationEvents::HandleEvent(const SDL_Event& event)
{
    on_sdl_event.Broadcast(event);

    switch (event.type)
    {
    case SDL_EVENT_QUIT:
        on_quit_requested.Broadcast();
        break;

    case SDL_EVENT_DROP_FILE:
        if (event.drop.data)
        {
            on_file_dropped.Broadcast(Path{ event.drop.data });
        }
        break;

    default:
        break;
    }
}
} // namespace se

