#include "SimpleEditor/App/EditorApplication.h"
#include "SimpleEngine/App/CommandLine.h"
#include "SimpleEngine/Core/Container/String.h"

#include "SDL3/SDL.h"


int main(int argc, char* argv[])
{
    // 개발 빌드는 --project <.seproject 경로>가 필수입니다.
    const se::Optional<se::Path> project_file = se::FindProjectFileArg(argc, argv);
    if (!project_file.HasValue())
    {
        SDL_Log("Missing required argument: --project <path to .seproject>");
        return 1;
    }

    static se::editor::EditorApplication app;
    SDL_SetAppMetadata("SimpleEngine_Editor", "0.1.0", "com.editor.simpleengine");

    se::String cmd_line;
    for (int i = 1; i < argc; ++i)
    {
        cmd_line += argv[i];
        if (i != argc - 1)
        {
            cmd_line += " ";
        }
    }

    app.Startup(cmd_line, *project_file);
    app.Shutdown();

    return 0;
}
