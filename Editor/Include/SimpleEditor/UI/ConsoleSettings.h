#pragma once

#include "SimpleEditor/EditorCommon.h"

#include "SimpleEngine/Core/Reflection/Registrar.h"


namespace se::editor
{
/**
 * [console] 섹션 - 콘솔 패널 설정
 */
struct SE_EDITOR_API ConsoleSettings
{
    bool auto_scroll = true;
    bool show_timestamp = false;
    bool show_thread_name = false;
    bool show_location = true;
    u32 max_log_lines = 2000;

    bool operator==(const ConsoleSettings&) const = default;
};
} // namespace se::editor

SE_DECLARE_REFLECTION(se::editor::ConsoleSettings, SE_EDITOR_API)
