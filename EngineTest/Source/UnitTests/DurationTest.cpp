#include "gtest/gtest.h"

#include "SimpleEngine/Core/Time/Duration.h"

#include <chrono>

using namespace se;


TEST(DurationTest, DefaultIsZero)
{
    constexpr Duration d;
    EXPECT_TRUE(d.IsZero());
    EXPECT_EQ(d.AsNanoseconds(), 0);
    EXPECT_EQ(d, Duration::Zero());
}

TEST(DurationTest, FactoriesAndGetters)
{
    EXPECT_EQ(Duration::FromNanoseconds(1'500).AsNanoseconds(), 1'500);
    EXPECT_EQ(Duration::FromMicroseconds(2.0).AsNanoseconds(), 2'000);
    EXPECT_EQ(Duration::FromMilliseconds(250.0).AsNanoseconds(), 250'000'000);
    EXPECT_EQ(Duration::FromSeconds(1.5).AsNanoseconds(), 1'500'000'000);

    const Duration d = Duration::FromSeconds(0.25);
    EXPECT_DOUBLE_EQ(d.AsSeconds(), 0.25);
    EXPECT_DOUBLE_EQ(d.AsMilliseconds(), 250.0);
    EXPECT_DOUBLE_EQ(d.AsMicroseconds(), 250'000.0);
}

TEST(DurationTest, Literals)
{
    EXPECT_EQ((10_ns).AsNanoseconds(), 10);
    EXPECT_EQ((3_us).AsNanoseconds(), 3'000);
    EXPECT_EQ((250_ms).AsNanoseconds(), 250'000'000);
    EXPECT_EQ((0.5_ms).AsNanoseconds(), 500'000);
    EXPECT_EQ((2_s).AsNanoseconds(), 2'000'000'000);
    EXPECT_EQ((0.25_s), 250_ms);
}

TEST(DurationTest, CompileTimeEvaluation)
{
    static_assert((250_ms).AsNanoseconds() == 250'000'000);
    static_assert(1_s > 999_ms);
    static_assert((1_s + 500_ms) == 1500_ms);
}

TEST(DurationTest, AddSubtract)
{
    Duration d = 1_s;
    d += 250_ms;
    EXPECT_EQ(d, 1250_ms);
    d -= 500_ms;
    EXPECT_EQ(d, 750_ms);
    EXPECT_EQ(1_s - 1500_ms, -(500_ms));
    EXPECT_TRUE((1_s - 1500_ms).IsNegative());
}

TEST(DurationTest, Comparison)
{
    EXPECT_LT(1_ms, 2_ms);
    EXPECT_GT(1_s, 999_ms);
    EXPECT_LE(1_s, 1000_ms);
    EXPECT_EQ(1_s, 1000_ms);
    EXPECT_NE(1_s, 1001_ms);
}

TEST(DurationTest, ScaleAndRatio)
{
    EXPECT_EQ(100_ms * 2.5, 250_ms);
    EXPECT_EQ(2.0 * 100_ms, 200_ms);
    EXPECT_EQ(1_s / 4.0, 250_ms);
    EXPECT_DOUBLE_EQ(500_ms / 1_s, 0.5);
}

TEST(DurationTest, RoundsToNearestNanosecond)
{
    EXPECT_EQ(Duration::FromSeconds(1.4e-9).AsNanoseconds(), 1);
    EXPECT_EQ(Duration::FromSeconds(1.6e-9).AsNanoseconds(), 2);
    EXPECT_EQ(Duration::FromSeconds(-1.6e-9).AsNanoseconds(), -2);
}

TEST(DurationTest, NoAccumulationError)
{
    // 60FPS에 가까운 값을 오래 더해도 정수 나노초라 오차가 쌓이지 않습니다.
    const Duration frame = Duration::FromNanoseconds(16'666'667);
    Duration total;
    for (int i = 0; i < 3600; ++i)
    {
        total += frame;
    }
    EXPECT_EQ(total.AsNanoseconds(), 16'666'667LL * 3600);
}

TEST(DurationTest, ChronoInterop)
{
    EXPECT_EQ(Duration(std::chrono::milliseconds(5)), 5_ms);
    EXPECT_EQ(Duration(std::chrono::duration<f64>(0.25)), 250_ms);
    EXPECT_EQ((250_ms).ToChrono(), std::chrono::milliseconds(250));
}
