#pragma once

#include "SimpleEngine/Core/HAL/PlatformTypes.h"

#include <chrono>
#include <compare>


namespace se
{
/**
 * 시간 간격을 나타내는 값 타입
 * @details 내부에는 부호 있는 나노초(i64) 하나만 들고 있어 누적 오차가 없습니다. (약 ±292년)
 */
class Duration
{
public:
    constexpr Duration() = default;

    /** std::chrono 기간에서 만듭니다. */
    template <typename Rep, typename Period>
    explicit constexpr Duration(std::chrono::duration<Rep, Period> d)
        : nanoseconds(std::chrono::duration_cast<std::chrono::nanoseconds>(d).count())
    {
    }

    [[nodiscard]] static constexpr Duration Zero() { return Duration{}; }

    [[nodiscard]] static constexpr Duration FromNanoseconds(i64 ns) { return Duration(ns, RawTag{}); }
    [[nodiscard]] static constexpr Duration FromMicroseconds(f64 us) { return FromScaled(us, 1.0e3); }
    [[nodiscard]] static constexpr Duration FromMilliseconds(f64 ms) { return FromScaled(ms, 1.0e6); }
    [[nodiscard]] static constexpr Duration FromSeconds(f64 sec) { return FromScaled(sec, 1.0e9); }

    [[nodiscard]] constexpr i64 AsNanoseconds() const { return nanoseconds; }
    [[nodiscard]] constexpr f64 AsMicroseconds() const { return static_cast<f64>(nanoseconds) * 1.0e-3; }
    [[nodiscard]] constexpr f64 AsMilliseconds() const { return static_cast<f64>(nanoseconds) * 1.0e-6; }
    [[nodiscard]] constexpr f64 AsSeconds() const { return static_cast<f64>(nanoseconds) * 1.0e-9; }

    [[nodiscard]] constexpr std::chrono::nanoseconds ToChrono() const { return std::chrono::nanoseconds{ nanoseconds }; }

    [[nodiscard]] constexpr bool IsZero() const { return nanoseconds == 0; }
    [[nodiscard]] constexpr bool IsNegative() const { return nanoseconds < 0; }

    // 비교
    [[nodiscard]] constexpr auto operator<=>(const Duration&) const = default;

    // 산술
    [[nodiscard]] constexpr Duration operator+(Duration rhs) const { return Duration(nanoseconds + rhs.nanoseconds, RawTag{}); }
    [[nodiscard]] constexpr Duration operator-(Duration rhs) const { return Duration(nanoseconds - rhs.nanoseconds, RawTag{}); }
    [[nodiscard]] constexpr Duration operator-() const { return Duration(-nanoseconds, RawTag{}); }
    constexpr Duration& operator+=(Duration rhs) { nanoseconds += rhs.nanoseconds; return *this; }
    constexpr Duration& operator-=(Duration rhs) { nanoseconds -= rhs.nanoseconds; return *this; }

    /** 배수를 곱합니다. 결과는 가장 가까운 나노초로 반올림합니다. */
    [[nodiscard]] constexpr Duration operator*(f64 scale) const { return FromScaled(static_cast<f64>(nanoseconds), scale); }
    [[nodiscard]] friend constexpr Duration operator*(f64 scale, Duration d) { return d * scale; }
    [[nodiscard]] constexpr Duration operator/(f64 divisor) const { return FromScaled(static_cast<f64>(nanoseconds), 1.0 / divisor); }

    /** 두 기간의 비율을 반환합니다. */
    [[nodiscard]] constexpr f64 operator/(Duration rhs) const
    {
        return static_cast<f64>(nanoseconds) / static_cast<f64>(rhs.nanoseconds);
    }

private:
    struct RawTag {};

    constexpr Duration(i64 ns, RawTag) : nanoseconds(ns) {}

    /** value * scale을 가장 가까운 나노초로 반올림해서 만듭니다. */
    [[nodiscard]] static constexpr Duration FromScaled(f64 value, f64 scale)
    {
        const f64 ns = value * scale;
        return Duration(static_cast<i64>(ns >= 0.0 ? ns + 0.5 : ns - 0.5), RawTag{});
    }

    i64 nanoseconds = 0;
};
} // namespace se

// Duration 리터럴 (예: 250_ms, 0.25_s)
constexpr se::Duration operator""_ns(unsigned long long ns) { return se::Duration::FromNanoseconds(static_cast<i64>(ns)); }
constexpr se::Duration operator""_us(unsigned long long us) { return se::Duration::FromMicroseconds(static_cast<f64>(us)); }
constexpr se::Duration operator""_us(long double us) { return se::Duration::FromMicroseconds(static_cast<f64>(us)); }
constexpr se::Duration operator""_ms(unsigned long long ms) { return se::Duration::FromMilliseconds(static_cast<f64>(ms)); }
constexpr se::Duration operator""_ms(long double ms) { return se::Duration::FromMilliseconds(static_cast<f64>(ms)); }
constexpr se::Duration operator""_s(unsigned long long sec) { return se::Duration::FromSeconds(static_cast<f64>(sec)); }
constexpr se::Duration operator""_s(long double sec) { return se::Duration::FromSeconds(static_cast<f64>(sec)); }
