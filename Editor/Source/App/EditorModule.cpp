#include "SimpleEditor/App/EditorModule.h"

#include "Core/Logging/Backend/EditorConsoleBackend.h"

#include "SimpleEngine/Core/Logging/LogBackendManager.h"


namespace se::editor
{
void InitializeEditorModule()
{
    // 엔진이 시작하면서 남기는 로그도 콘솔 패널에 보이도록 가장 먼저 추가
    LogBackendManager::Get().AddBackend<EditorConsoleBackend>();
}
} // namespace se::editor
