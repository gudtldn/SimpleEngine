#pragma once

#include "SimpleEngine/Core/Container/Array.h"
#include "SimpleEngine/Core/Container/Optional.h"
#include "SimpleEngine/Core/HAL/PlatformTypes.h"
#include "SimpleEngine/Core/Reflection/TypeId.h"
#include "SimpleEngine/Core/Subsystem/SubsystemBase.h"
#include "SimpleEngine/Core/Subsystem/SubsystemDesc.h"

#include <concepts>
#include <memory>


namespace se
{
// forward declaration
class Application;

/**
 * Subsystem의 의존성 정렬과 수명을 관리하는 클래스
 */
class SE_CORE_API SubsystemCollection
{
public:
    SubsystemCollection() = default;
    ~SubsystemCollection();

    SubsystemCollection(const SubsystemCollection&) = delete;
    SubsystemCollection& operator=(const SubsystemCollection&) = delete;
    SubsystemCollection(SubsystemCollection&&) = delete;
    SubsystemCollection& operator=(SubsystemCollection&&) = delete;

public:
    /**
     * 의존 순서대로 Subsystem을 생성하고 초기화합니다.
     * 실패하면 이미 초기화한 것을 역순으로 해제하고 false를 반환합니다.
     */
    [[nodiscard]] bool Initialize(Application& application);

    /** 초기화한 순서의 역순으로 해제합니다. */
    void Release();

    /** Subsystem을 추가합니다. */
    template <typename T>
        requires std::derived_from<T, SubsystemBase>
    void Add()
    {
        // TODO: is_initialized 추가해서 assert?
        Add(SUBSYSTEM_DESC<T>);
    }

    void Add(const SubsystemDesc& desc);

    /** 초기화된 Subsystem의 함수를 FrameScheduler에 등록합니다. */
    void RegisterFrameSchedule(FrameScheduler& scheduler);

    /** 초기화된 Subsystem을 가져옵니다. */
    template <typename T>
        requires std::derived_from<T, SubsystemBase>
    [[nodiscard]] Optional<T&> TryGet() const
    {
        const auto entry = FindEntry(TypeId::Of<T>());
        if (entry && entry->instance)
        {
            return static_cast<T&>(*entry->instance);
        }
        return NullOpt;
    }

private:
    struct Entry
    {
        TypeId id;
        const SubsystemDesc* desc;

        // Initialize 전과 Release 후에는 비어 있음
        std::unique_ptr<SubsystemBase> instance;
    };

private:
    [[nodiscard]] Optional<const Entry&> FindEntry(TypeId id) const;

    /** entries를 의존성대로 정렬합니다. */
    [[nodiscard]] bool SortByDependencies();

    /** 배치하지 못한 Subsystem에서 순환을 찾아 로그로 남깁니다. */
    void LogCycle(usize placed_count) const;

private:
    // 추가한 Subsystem 목록
    Array<Entry> entries;
};
} // namespace se
