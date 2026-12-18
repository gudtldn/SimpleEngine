#include "SimpleEngine/Graphics/GraphicsSettings.h"

#include "SimpleEngine/Core/Config/ConfigAnnotations.h"
#include "SimpleEngine/Core/Reflection/DisplayAnnotations.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"


SE_REFLECT_ENUM_BEGIN(se::EPresentMode)
    SE_ENUM_VALUE(Mailbox)
    SE_ENUM_VALUE(VSync)
    SE_ENUM_VALUE(Immediate)
SE_REFLECT_ENUM_END()

SE_REFLECT_BEGIN(se::GraphicsSettings, se::display::Hidden, se::ConfigSection<se::EngineConfig>("graphics"))
    SE_FIELD(present_mode)
SE_REFLECT_END()
