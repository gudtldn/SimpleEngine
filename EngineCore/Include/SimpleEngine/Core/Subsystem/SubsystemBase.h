#pragma once

#include "SimpleEngine/Core/Container/Array.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"
#include "SimpleEngine/Core/Reflection/Rtti.h"
#include "SimpleEngine/Traits/TypeList.h"

#include <concepts>
#include <tuple>


namespace se
{
// forward declaration
class Application;
class FrameScheduler;
class SubsystemBase;

namespace detail
{
/** 검사를 통과한 의존 목록 */
template <typename... Subsystems>
struct DependencyList
{
    static_assert(
        (requires { sizeof(Subsystems); } && ...),
        "Dependencies: include the header of every required subsystem. If it is already included, the headers require each other or the subsystem requires itself."
    );
    static_assert(
        (std::derived_from<Subsystems, SubsystemBase> && ...),
        "Dependencies: every type must be a subsystem"
    );
    static_assert(
        traits::IsUnique<traits::TypeList<Subsystems...>>,
        "Dependencies: duplicate type"
    );

    using Type = DependencyList;
};
} // namespace detail

/** Requires에 적을 의존 목록을 만듭니다. */
template <typename... Subsystems>
using Dependencies = detail::DependencyList<Subsystems...>::Type;

/**
 * Subsystem의 기반 클래스
 */
class SE_CORE_API SubsystemBase
{
    friend class SubsystemCollection;

public:
    SE_RTTI_ROOT();

    using Requires = Dependencies<>;

    SubsystemBase() = default;
    virtual ~SubsystemBase() = default;

    SubsystemBase(const SubsystemBase&) = delete;
    SubsystemBase& operator=(const SubsystemBase&) = delete;
    SubsystemBase(SubsystemBase&&) = default;
    SubsystemBase& operator=(SubsystemBase&&) = default;

public:
    /** 의존하고 있는 Subsystem이 모두 초기화된 뒤 호출됩니다. */
    [[nodiscard]] virtual bool Initialize() = 0;

    /** Subsystem이 해제되기 직전에 호출됩니다. */
    virtual void Release() = 0;

    /** 매 프레임 실행할 함수를 FrameScheduler에 등록합니다. */
    virtual void RegisterFrameSchedule([[maybe_unused]] FrameScheduler& scheduler) {}

protected:
    /** Application을 가져옵니다. */
    [[nodiscard]] Application& GetApplication() const { return *application; }

    /** 의존 목록에 있는 서브시스템을 가져옵니다. */
    template <typename Subsystem, typename Self>
    [[nodiscard]] Subsystem& GetRequired(this const Self& self)
    {
        static_assert(std::derived_from<Subsystem, SubsystemBase>, "GetRequired: the type is not a subsystem");
        static_assert(traits::Contains<typename Self::Requires, Subsystem>, "GetRequired: add the type to Requires");

        return *static_cast<Subsystem*>(self.dependencies[traits::IndexOf<typename Self::Requires, Subsystem>]);
    }

    /** 의존 목록에 있는 모든 서브시스템을 가져옵니다. */
    template <typename Self>
    [[nodiscard]] auto GetAllRequired(this const Self& self)
    {
        return traits::ApplyTypes<typename Self::Requires>([&]<typename... Subsystem>
        {
            return std::tuple<Subsystem&...>{ self.template GetRequired<Subsystem>()... };
        });
    }

protected:
    Application* application = nullptr;

    // Requires에 적은 의존성을 순서대로 담는 배열
    Array<SubsystemBase*> dependencies;
};
} // namespace se

SE_DECLARE_REFLECTION(se::SubsystemBase, SE_CORE_API)
