#include "SimpleEditor/Core/EditorContextSubsystem.h"

#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Subsystem/Legacy/SubsystemRegistration.h"
#include "SimpleEngine/ECS/EntitySubsystem.h"
#include "SimpleEngine/ECS/World.h"
#include "SimpleEngine/ECS/Components/ChildrenComponent.h"
#include "SimpleEngine/ECS/Components/ParentComponent.h"
#include "SimpleEngine/Utility/SubsystemUtils.h"


namespace se::editor
{
SE_REGISTER_LEGACY_SUBSYSTEM(EditorContextSubsystem)
    .DependsOn<EntitySubsystem>();

bool EditorContextSubsystem::Initialize()
{
    entity_subsystem = &GetSubsystemChecked<EntitySubsystem>();
    return true;
}

void EditorContextSubsystem::Release()
{
    entity_subsystem = nullptr;
}

void EditorContextSubsystem::DeleteEntity(Entity entity)
{
    World& world = entity_subsystem->GetMainWorld().GetWorld();
    DeleteEntityRecursive(world, entity);
}

void EditorContextSubsystem::DeleteSelectedEntities()
{
    World& world = entity_subsystem->GetMainWorld().GetWorld();

    // 삭제 도중 selection이 변경되므로 먼저 복사
    const Array<Entity> to_delete = Array<Entity>::FromRange(selection.GetSelectedEntities());
    for (const Entity& entity : to_delete)
    {
        if (world.IsEntityAlive(entity))
        {
            DeleteEntityRecursive(world, entity);
        }
    }
}

void EditorContextSubsystem::DeleteEntityRecursive(World& world, Entity entity)
{
    // 자식들을 먼저 재귀적으로 삭제
    if (const auto children = world.TryGetComponent<ChildrenComponent>(entity))
    {
        const Array<Entity> children_copy = children->children;
        for (const Entity& child : children_copy)
        {
            DeleteEntityRecursive(world, child);
        }
    }

    // 부모의 ChildrenComponent에서 자신을 제거
    if (const auto parent = world.TryGetComponent<ParentComponent>(entity))
    {
        if (const auto parent_children = world.TryGetComponent<ChildrenComponent>(parent->parent))
        {
            parent_children->children.Remove(entity);
        }
    }

    selection.DeselectEntity(entity);
    world.DestroyEntity(entity);
}
} // namespace se::editor


SE_REFLECT_BEGIN(se::editor::EditorContextSubsystem)
    SE_BASE(se::LegacySubsystemBase)
    SE_FIELD(selection)
    SE_FIELD(entity_subsystem)
SE_REFLECT_END()
