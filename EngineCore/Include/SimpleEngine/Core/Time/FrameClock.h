#pragma once

#include "SimpleEngine/Core/HAL/PlatformTypes.h"
#include "SimpleEngine/Core/Time/Duration.h"

#include <atomic>


namespace se
{
/**
 * 엔진의 실제 시간을 카운트하는 시계입니다.
 */
class SE_CORE_API FrameClock
{
public:
    /** 한 프레임 델타의 기본 상한. 디버거 정지나 끊김 뒤에 시간이 한꺼번에 튀는 것을 막습니다. */
    static constexpr Duration DEFAULT_MAX_DELTA = 250_ms;

    explicit FrameClock(Duration in_max_delta = DEFAULT_MAX_DELTA);

    /**
     * 이번 프레임의 실제 경과 시간으로 시계를 갱신합니다. (메인 스레드 전용, 프레임 시작에 한 번)
     * raw_delta가 상한보다 크면 상한으로 자릅니다.
     */
    void Tick(Duration raw_delta);

    /** 델타 상한을 바꿉니다. 0 이하면 기본값을 씁니다. */
    void SetMaxDelta(Duration in_max_delta);

    /** 이번 프레임의 경과 시간입니다. */
    [[nodiscard]] Duration GetDelta() const { return delta; }

    /** 엔진 시작부터 지금까지 흐른 시간입니다. */
    [[nodiscard]] Duration GetElapsed() const { return elapsed; }

    /** 현재 프레임 번호를 가져옵니다. */
    [[nodiscard]] u64 GetFrameIndex() const { return frame_index.load(std::memory_order_relaxed); }

private:
    Duration delta;
    Duration elapsed;
    Duration max_delta = DEFAULT_MAX_DELTA;

    std::atomic<u64> frame_index = 0;
};
} // namespace se
