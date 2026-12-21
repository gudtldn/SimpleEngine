#pragma once

#include "SimpleEngine/Core/HAL/PlatformTypes.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"


namespace se
{
/**
 * [performance] 섹션 - 성능 설정
 */
struct SE_CORE_API PerformanceSettings
{
    // 목표 프레임 레이트
    u32 target_fps = 240;

    bool operator==(const PerformanceSettings&) const = default;
};
} // namespace se

SE_DECLARE_REFLECTION(se::PerformanceSettings, SE_CORE_API)
