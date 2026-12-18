#pragma once

#include "SimpleEditor/EditorCommon.h"

#include "SimpleEngine/Core/Container/String.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"


namespace se::editor
{
/**
 * [ui] 섹션 - 에디터 UI 설정
 */
struct SE_EDITOR_API EditorUISettings
{
    String font_path = "CoreAssets://Font/malgun.ttf";
    f32 font_size = 17.0f;

    bool operator==(const EditorUISettings&) const = default;
};
} // namespace se::editor

SE_DECLARE_REFLECTION(se::editor::EditorUISettings, SE_EDITOR_API)
