#pragma once

#include "SimpleEngine/Core/Container/Array.h"
#include "SimpleEngine/Core/Container/ArrayView.h"
#include "SimpleEngine/Core/Subsystem/SubsystemDesc.h"


namespace se
{
/** SE_REGISTER_SUBSYSTEM으로 등록한 서브시스템의 목록 */
class SE_CORE_API SubsystemRegistry
{
public:
    [[nodiscard]] static SubsystemRegistry& GetInstance();

    SubsystemRegistry(const SubsystemRegistry&) = delete;
    SubsystemRegistry& operator=(const SubsystemRegistry&) = delete;

public:
    void Add(const SubsystemDesc& desc);

    [[nodiscard]] ArrayView<const SubsystemDesc* const> GetAll() const;

private:
    SubsystemRegistry() = default;

    Array<const SubsystemDesc*> descs;
};

/** 생성될 때 T를 SubsystemRegistry에 추가합니다. */
template <typename Subsystem>
struct SubsystemRegistrar
{
    SubsystemRegistrar() { SubsystemRegistry::GetInstance().Add(SUBSYSTEM_DESC<Subsystem>); }
};
} // namespace se

/** 서브시스템 클래스의 .cpp 파일에서 호출해 등록합니다. */
#define SE_REGISTER_SUBSYSTEM(type) \
    static const ::se::SubsystemRegistrar<type> type##_Registrar
