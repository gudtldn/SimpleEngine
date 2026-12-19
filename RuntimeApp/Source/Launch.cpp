#include "SimpleEngine/App/Application.h"
#include "SimpleEngine/App/CommandLine.h"
#include "SimpleEngine/Core/Container/String.h"

#include "SDL3/SDL.h"


/**
 * 게임 런타임 전용 Application
 * Editor 없이 순수 엔진 + 게임 로직만 실행합니다.
 */
class RuntimeApplication : public se::Application
{
public:
    RuntimeApplication()
        : Application(se::EApplicationMode::GameClient)
    {
    }
};


int main(int argc, char* argv[])
{
    // TODO: Runtime Logic 작성
    // 개발 빌드는 --project 인자가 필수입니다. (EditorApp/Source/Launch.cpp 참고)
    // const se::Optional<se::Path> project_file = se::FindProjectFileArg(argc, argv);

    // static RuntimeApplication app;
    // SDL_SetAppMetadata("SimpleEngine_Runtime", "0.1.0", "com.runtime.simpleengine");
    //
    // se::String cmd_line;
    // for (int i = 1; i < argc; ++i)
    // {
    //     cmd_line += argv[i];
    //     if (i != argc - 1)
    //     {
    //         cmd_line += " ";
    //     }
    // }
    //
    // app.Startup(cmd_line, *project_file);
    // app.Shutdown();

    return 0;
}
