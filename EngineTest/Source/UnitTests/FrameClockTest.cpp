#include "gtest/gtest.h"

#include "SimpleEngine/Core/Time/FrameClock.h"

using namespace se;


TEST(FrameClockTest, InitialState)
{
    const FrameClock clock;
    EXPECT_EQ(clock.GetDelta(), Duration::Zero());
    EXPECT_EQ(clock.GetElapsed(), Duration::Zero());
    EXPECT_EQ(clock.GetFrameIndex(), 0u);
}

TEST(FrameClockTest, TickUpdatesDeltaElapsedAndFrameIndex)
{
    FrameClock clock;

    clock.Tick(16_ms);
    EXPECT_EQ(clock.GetDelta(), 16_ms);
    EXPECT_EQ(clock.GetElapsed(), 16_ms);
    EXPECT_EQ(clock.GetFrameIndex(), 1u);

    clock.Tick(20_ms);
    EXPECT_EQ(clock.GetDelta(), 20_ms);
    EXPECT_EQ(clock.GetElapsed(), 36_ms);
    EXPECT_EQ(clock.GetFrameIndex(), 2u);
}

TEST(FrameClockTest, ElapsedIsExactSum)
{
    FrameClock clock;
    const Duration frame = Duration::FromNanoseconds(16'666'667);
    for (int i = 0; i < 3600; ++i)
    {
        clock.Tick(frame);
    }
    EXPECT_EQ(clock.GetElapsed().AsNanoseconds(), 16'666'667LL * 3600);
    EXPECT_EQ(clock.GetFrameIndex(), 3600u);
}

TEST(FrameClockTest, DeltaIsClampedToDefaultMax)
{
    FrameClock clock;

    clock.Tick(2_s);
    EXPECT_EQ(clock.GetDelta(), FrameClock::DEFAULT_MAX_DELTA);
    EXPECT_EQ(clock.GetDelta(), 250_ms);

    // 누적에는 잘린 값만 더해집니다.
    EXPECT_EQ(clock.GetElapsed(), 250_ms);
}

TEST(FrameClockTest, DeltaAtLimitIsNotClamped)
{
    FrameClock clock;
    clock.Tick(250_ms);
    EXPECT_EQ(clock.GetDelta(), 250_ms);
}

TEST(FrameClockTest, ConstructorMaxDelta)
{
    FrameClock clock(100_ms);
    clock.Tick(500_ms);
    EXPECT_EQ(clock.GetDelta(), 100_ms);
}

TEST(FrameClockTest, SetMaxDeltaChangesLimit)
{
    FrameClock clock;
    clock.SetMaxDelta(50_ms);
    clock.Tick(200_ms);
    EXPECT_EQ(clock.GetDelta(), 50_ms);
}

TEST(FrameClockTest, NonPositiveMaxDeltaFallsBackToDefault)
{
    FrameClock clock;
    clock.SetMaxDelta(Duration::Zero());
    clock.Tick(2_s);
    EXPECT_EQ(clock.GetDelta(), FrameClock::DEFAULT_MAX_DELTA);

    clock.SetMaxDelta(-(10_ms));
    clock.Tick(2_s);
    EXPECT_EQ(clock.GetDelta(), FrameClock::DEFAULT_MAX_DELTA);
}
