#include "SimpleEngine/Core/Time/FrameClock.h"

#include "SimpleEngine/Core/Logging/Logging.h"


namespace se
{
FrameClock::FrameClock(Duration in_max_delta)
{
    SetMaxDelta(in_max_delta);
}

void FrameClock::SetMaxDelta(Duration in_max_delta)
{
    max_delta = in_max_delta > Duration::Zero() ? in_max_delta : DEFAULT_MAX_DELTA;
}

void FrameClock::Tick(Duration raw_delta)
{
    if (raw_delta > max_delta)
    {
        ConsoleLog(
            ELogLevel::Debug, "FrameClock: delta clamped ({:.1f} ms -> {:.1f} ms)",
            raw_delta.AsMilliseconds(), max_delta.AsMilliseconds()
        );
        raw_delta = max_delta;
    }

    delta = raw_delta;
    elapsed += raw_delta;

    // 값이 모두 갱신된 뒤에 프레임 번호를 올립니다.
    frame_index.fetch_add(1, std::memory_order_relaxed);
}
} // namespace se
