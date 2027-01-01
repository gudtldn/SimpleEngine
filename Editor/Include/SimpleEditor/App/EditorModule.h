#pragma once

#include "SimpleEditor/EditorCommon.h"


namespace se::editor
{
/**
 * 에디터 모듈을 준비합니다. se::Run보다 먼저 호출해야 합니다.
 *
 * @details 실행 파일이 Editor의 함수를 하나도 쓰지 않으면 링커가 Editor DLL을 연결하지 않아,
 *          에디터 서브시스템이 등록되지 않습니다. 이 함수를 호출하면 DLL이 항상 로드됩니다.
 */
SE_EDITOR_API void InitializeEditorModule();
} // namespace se::editor
