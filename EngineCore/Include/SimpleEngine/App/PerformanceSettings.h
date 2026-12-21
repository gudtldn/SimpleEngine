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

    // 한 프레임 델타의 상한(초)
    // 끊김이나 디버거 정지 뒤에 시간이 한꺼번에 튀는 것을 막습니다.
    f32 max_delta_seconds = 0.25f;

    bool operator==(const PerformanceSettings&) const = default;
};
} // namespace se

SE_DECLARE_REFLECTION(se::PerformanceSettings, SE_CORE_API)
