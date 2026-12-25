#include "SimpleEngine/Core/Subsystem/SubsystemRegistration.h"


namespace se
{
SubsystemRegistry& SubsystemRegistry::GetInstance()
{
    static SubsystemRegistry instance;
    return instance;
}

void SubsystemRegistry::Add(const SubsystemDesc& desc)
{
    descs.Push(&desc);
}

ArrayView<const SubsystemDesc* const> SubsystemRegistry::GetAll() const
{
    return descs;
}
} // namespace se
