#include "SimpleEngine/App/PerformanceSettings.h"

#include "SimpleEngine/Core/Config/ConfigAnnotations.h"
#include "SimpleEngine/Core/Reflection/DisplayAnnotations.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"


SE_REFLECT_BEGIN(se::PerformanceSettings, se::display::Hidden, se::ConfigSection<se::EngineConfig>("performance"))
    SE_FIELD(target_fps)
    SE_FIELD(max_delta_seconds)
SE_REFLECT_END()
