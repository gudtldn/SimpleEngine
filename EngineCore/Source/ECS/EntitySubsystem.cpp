#include "SimpleEngine/ECS/EntitySubsystem.h"

#include "SimpleEngine/App/Application.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Subsystem/FrameScheduler.h"
#include "SimpleEngine/Core/Subsystem/SubsystemRegistration.h"
#include "SimpleEngine/ECS/ECSRegistry.h"

#include "tracy/Tracy.hpp"

#include <ranges>


namespace se
{
SE_REGISTER_SUBSYSTEM(EntitySubsystem);

bool EntitySubsystem::Initialize()
{
    GetOrCreateWorld(GetMainWorldName());
    return true;
}

void EntitySubsystem::Release()
{
    worlds.Clear();
}

void EntitySubsystem::RegisterFrameSchedule(FrameScheduler& scheduler)
{
    scheduler.Add(EFramePhase::Update, [this] { Update(); });
}

void EntitySubsystem::Update()
{
    ZoneScoped;

    const f64 delta_time = GetApplication().GetFrameClock().GetDelta().AsSeconds();
    for (WorldContext& ctx : worlds | std::views::values)
    {
        ctx.RunAll(delta_time);
    }
}

WorldContext& EntitySubsystem::GetOrCreateWorld(const StringName& name)
{
    WorldContext& ctx = worlds.Entry(name).OrInsertWith([] { return WorldContext{}; });

    // Transient 리소스 (시간 등)를 최초 등록
    ECSRegistry::Get().InsertDefaultTransientResources(ctx.GetWorld());

    return ctx;
}

Optional<WorldContext&> EntitySubsystem::FindWorld(const StringName& name)
{
    return worlds.Find(name);
}

WorldContext& EntitySubsystem::GetMainWorld()
{
    return worlds.FindChecked(GetMainWorldName());
}

const WorldContext& EntitySubsystem::GetMainWorld() const
{
    return worlds.FindChecked(GetMainWorldName());
}

void EntitySubsystem::DestroyWorld(const StringName& name)
{
    worlds.Remove(name);
}

HashMap<StringName, WorldContext>& EntitySubsystem::GetWorlds()
{
    return worlds;
}

const HashMap<StringName, WorldContext>& EntitySubsystem::GetWorlds() const
{
    return worlds;
}

const StringName& EntitySubsystem::GetMainWorldName()
{
    static const StringName main_world_name = "Main";
    return main_world_name;
}
} // namespace se


SE_REFLECT_BEGIN(se::EntitySubsystem)
    SE_BASE(se::SubsystemBase)
    SE_FIELD(worlds)
SE_REFLECT_END()
