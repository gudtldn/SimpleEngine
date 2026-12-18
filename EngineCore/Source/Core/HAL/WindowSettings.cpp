#include "SimpleEngine/Core/HAL/WindowSettings.h"

#include "SimpleEngine/Core/Config/ConfigAnnotations.h"
#include "SimpleEngine/Core/Reflection/DisplayAnnotations.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"


SE_REFLECT_BEGIN(se::WindowSettings, se::display::Hidden, se::ConfigSection<se::EngineConfig>("window"))
    SE_FIELD(title)
    SE_FIELD(width)
    SE_FIELD(height)
    SE_FIELD(fullscreen)
    SE_FIELD(borderless)
    SE_FIELD(resizable)
SE_REFLECT_END()
