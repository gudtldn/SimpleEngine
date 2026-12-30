#include "SimpleEditor/App/EditorApplication.h"

#include "Core/Logging/Backend/EditorConsoleBackend.h"
#include "Graphics/EditorRenderSubsystem.h"

#include "SimpleEngine/Core/Logging/LogBackendManager.h"
#include "SimpleEngine/Utility/SubsystemUtils.h"


namespace se::editor
{
EditorApplication::EditorApplication()
    : LegacyApplication(se::EApplicationMode::Editor)
{
}

void EditorApplication::Startup(const Optional<Path>& project_file)
{
    {
        LogBackendManager& manager = LogBackendManager::Get();

        manager.AddBackend<EditorConsoleBackend>();
    }

    LegacyApplication::Startup(project_file);
}

bool EditorApplication::PostInitialize()
{
    return LegacyApplication::PostInitialize();
}

void EditorApplication::Render()
{
    LegacyApplication::Render();

    GetSubsystemChecked<EditorRenderSubsystem>().Render();
}
} // namespace se::editor
