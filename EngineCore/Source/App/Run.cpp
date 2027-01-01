#include "SimpleEngine/App/Run.h"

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

            // 실행 중에 바뀔 수 있으므로 매 프레임 읽음 (0이면 제한 없음)
            const u32 target_fps = application.GetTargetFps();
            const Duration target_frame_time = target_fps > 0 ? Duration::FromSeconds(1.0 / static_cast<f64>(target_fps)) : Duration::Zero();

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
