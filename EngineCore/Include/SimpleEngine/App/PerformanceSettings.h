#pragma once

#include "SimpleEngine/Core/HAL/PlatformTypes.h"
#include "SimpleEngine/Core/Reflection/DisplayAnnotations.h"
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

    /** 프레임 대기 시 Busy-wait 비율 (0.0 ~ 1.0) */
    SE_ANNOTATE(busy_wait_ratio, display::Range(0.0f, 1.0f))
    f32 busy_wait_ratio = 0.1f;

    bool operator==(const PerformanceSettings&) const = default;
};
} // namespace se

SE_DECLARE_REFLECTION(se::PerformanceSettings, SE_CORE_API)
