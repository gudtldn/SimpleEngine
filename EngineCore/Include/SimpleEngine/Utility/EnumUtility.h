#pragma once

#include "SimpleEngine/Core/HAL/PlatformTypes.h"

#include <type_traits>
#include <utility>


namespace se::enum_utility
{
/** 마지막 열거값이 Count인 enum E의 열거값 개수를 반환합니다. */
template <typename E>
    requires std::is_enum_v<E> && requires { E::Count; }
[[nodiscard]] consteval usize Count() noexcept
{
    return static_cast<usize>(std::to_underlying(E::Count));
}
} // namespace se::enum_utility
