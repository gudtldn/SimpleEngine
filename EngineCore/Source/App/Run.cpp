#include "SimpleEngine/App/Run.h"

#include "SimpleEngine/App/PerformanceSettings.h"
#include "SimpleEngine/Core/Config/Config.h"

#include "tracy/Tracy.hpp"

#include <cstdlib>


namespace se
{
int Run(const ApplicationDesc& desc)
{
    Application application;
    if (!application.Initialize(desc))
    {
        return EXIT_FAILURE;
    }

    // target_fps가 0이면 프레임 제한 안함
    const u32 target_fps = application.GetConfig().Get<PerformanceSettings>().target_fps;
    const Duration target_frame_time = target_fps > 0 ? Duration::FromSeconds(1.0 / static_cast<f64>(target_fps)) : Duration::Zero();

    while (!application.IsQuitRequested())
    {
        ZoneScoped;
        const u64 frame_start_ns = SDL_GetTicksNS();

        {
            ZoneScopedN("Frame Tick");

            SDL_Event event;
            while (SDL_PollEvent(&event))
            {
                application.HandleEvent(event);
            }
            application.Tick();
        }
        {
            ZoneScopedN("Frame Wait");

            const Duration elapsed = Duration::FromNanoseconds(static_cast<i64>(SDL_GetTicksNS() - frame_start_ns));
            const Duration time_to_wait = target_frame_time - elapsed;

            if (time_to_wait > Duration::Zero())
            {
                SDL_DelayPrecise(static_cast<u64>(time_to_wait.AsNanoseconds()));
            }
        }

        FrameMark;
    }

    application.Release();
    return application.HasError() ? EXIT_FAILURE : EXIT_SUCCESS;
}
} // namespace se
