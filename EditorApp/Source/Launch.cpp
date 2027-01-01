#include "SimpleEditor/App/EditorModule.h"
#include "SimpleEngine/App/CommandLine.h"
#include "SimpleEngine/App/Run.h"


int main(int argc, char* argv[])
{
    se::editor::InitializeEditorModule();

    return se::Run({
        .app_name = "SimpleEngine_Editor",
        .project_file = se::FindProjectFileArg(argc, argv).ValueOrDefault(),
    });
}
