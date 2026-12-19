#include "SimpleEditor/App/EditorApplication.h"
#include "SimpleEngine/App/CommandLine.h"

#include "SDL3/SDL.h"


int main(int argc, char* argv[])
{
    static se::editor::EditorApplication app;
    SDL_SetAppMetadata("SimpleEngine_Editor", "0.1.0", "com.editor.simpleengine");

    const auto project_file = se::FindProjectFileArg(argc, argv);
    app.Startup(project_file);
    app.Shutdown();

    return 0;
}
