#include "SimpleEditor/UI/EditorUISettings.h"

#include "SimpleEngine/Core/Config/ConfigAnnotations.h"
#include "SimpleEngine/Core/Reflection/DisplayAnnotations.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"


SE_REFLECT_BEGIN(se::editor::EditorUISettings, se::display::Hidden, se::ConfigSection<se::EditorConfig>("ui"))
    SE_FIELD(font_path)
    SE_FIELD(font_size)
SE_REFLECT_END()
