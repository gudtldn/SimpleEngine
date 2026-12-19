#include "SimpleEditor/App/EditorApplication.h"
#include "SimpleEngine/App/CommandLine.h"

#include "SDL3/SDL.h"


int main(int argc, char* argv[])
{
    // 개발 빌드는 --project <.seproject 경로>가 필요합니다. 없으면 Startup이 에러를 남기고 시작하지 않습니다.
    const auto project_file = se::FindProjectFileArg(argc, argv);

    static se::editor::EditorApplication app;
    SDL_SetAppMetadata("SimpleEngine_Editor", "0.1.0", "com.editor.simpleengine");

    app.Startup(project_file);
    app.Shutdown();

    return 0;
}
