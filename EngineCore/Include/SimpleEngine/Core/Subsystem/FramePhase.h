#pragma once

#include "SimpleEngine/Core/HAL/PlatformTypes.h"

#include <utility>


namespace se
{
/** 한 프레임 안에서 작업을 실행하는 단계 (선언 순서대로 실행) */
enum class EFramePhase : u8
{
    FrameBegin,  // 프레임 시작 처리
    PreUpdate,   // Update 전 준비
    FixedUpdate, // 고정 시간 간격 갱신 (반복 횟수는 월드마다 다름)
    Update,      // 일반 갱신
    PostUpdate,  // Update 결과 후처리
    Render,      // 렌더링
    FrameEnd,    // 프레임 마무리

    Count,
};

/** 프레임 단계의 개수 */
inline constexpr usize FRAME_PHASE_COUNT = std::to_underlying(EFramePhase::Count);
} // namespace se
