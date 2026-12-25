#pragma once

#include "SimpleEngine/Core/Container/ArrayView.h"
#include "SimpleEngine/Core/Container/FixedArray.h"
#include "SimpleEngine/Core/Container/StringView.h"
#include "SimpleEngine/Core/Reflection/TypeId.h"
#include "SimpleEngine/Core/Reflection/TypeName.h"
#include "SimpleEngine/Core/Subsystem/SubsystemBase.h"
#include "SimpleEngine/Traits/TypeList.h"

#include <concepts>
#include <memory>


namespace se
{
/** 서브시스템 하나가 요구하는 의존 대상 */
struct SubsystemDependency
{
    TypeId id;
    StringView name;
};

/** 서브시스템을 만들기 전에 알아야 하는 정보 */
struct SubsystemDesc
{
    TypeId id;
    StringView name;
    ArrayView<const SubsystemDependency> dependencies;
    std::unique_ptr<SubsystemBase> (*create)();
};

namespace detail
{
/** T::Requires를 배열로 바꿉니다. */
template <typename Subsystem>
inline constexpr auto SUBSYSTEM_DEPENDENCIES = traits::ApplyTypes<typename Subsystem::Requires>([]<typename... Deps>
{
    static_assert((std::derived_from<Deps, SubsystemBase> && ...), "Requires: every type must be a subsystem");
    static_assert(!traits::IsAnyOfUnqualified<Subsystem, Deps...>, "Requires: a subsystem cannot require itself");
    static_assert(traits::IsUnique<typename Subsystem::Requires>, "Requires: duplicate type");

    return FixedArray<SubsystemDependency, sizeof...(Deps)>{
        SubsystemDependency{ .id = TypeId::Of<Deps>(), .name = TypeNameOf<Deps>() }...
    };
});
} // namespace detail

/**
 * 타입마다 하나인 SubsystemDesc를 만듭니다.
 * DLL마다 사본이 생길 수 있으므로 주소가 아니라 id로 비교합니다.
 */
template <typename Subsystem>
    requires std::derived_from<Subsystem, SubsystemBase>
inline constexpr SubsystemDesc SUBSYSTEM_DESC{
    .id = TypeId::Of<Subsystem>(),
    .name = TypeNameOf<Subsystem>(),
    .dependencies = detail::SUBSYSTEM_DEPENDENCIES<Subsystem>,
    .create = [] static -> std::unique_ptr<SubsystemBase> { return std::make_unique<Subsystem>(); },
};
} // namespace se
