#include "SimpleEditor/UI/ConsoleSettings.h"

#include "SimpleEngine/Core/Config/ConfigAnnotations.h"
#include "SimpleEngine/Core/Reflection/DisplayAnnotations.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"


SE_REFLECT_BEGIN(se::editor::ConsoleSettings, se::display::Hidden, se::ConfigSection<se::EditorConfig>("console"))
    SE_FIELD(auto_scroll)
    SE_FIELD(show_timestamp)
    SE_FIELD(show_location)
    SE_FIELD(show_thread_name)
    SE_FIELD(max_log_lines)
SE_REFLECT_END()
