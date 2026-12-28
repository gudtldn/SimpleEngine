#include "SimpleEngine/App/Legacy/Application.h"
#include "SimpleEngine/App/CommandLine.h"
#include "SimpleEngine/Core/Container/String.h"

#include "SDL3/SDL.h"


/**
 * 게임 런타임 전용 Application
 * Editor 없이 순수 엔진 + 게임 로직만 실행합니다.
 */
class RuntimeApplication : public se::LegacyApplication
{
public:
    RuntimeApplication()
        : LegacyApplication(se::EApplicationMode::GameClient)
    {
    }
};


int main(int argc, char* argv[])
{
    // TODO: Runtime Logic 작성

    // static RuntimeApplication app;
    // SDL_SetAppMetadata("SimpleEngine_Runtime", "0.1.0", "com.runtime.simpleengine");

    // const auto project_file = se::FindProjectFileArg(argc, argv);
    // app.Startup(project_file);
    // app.Shutdown();

    return 0;
}
