#pragma once

#include "SimpleEditor/EditorCommon.h"
#include "SimpleEditor/Core/EditorSelection.h"

#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"
#include "SimpleEngine/Core/Reflection/Rtti.h"
#include "SimpleEngine/Core/Subsystem/Legacy/SubsystemBase.h"
#include "SimpleEngine/ECS/Entity.h"


namespace se
{
class EntitySubsystem;
class World;
} // namespace se

namespace se::editor
{
/**
 * 에디터의 선택 상태를 관리하고 선택한 대상을 삭제합니다.
 */
class SE_EDITOR_API EditorContextSubsystem : public LegacySubsystemBase
{
    friend struct ::se::Registrar<EditorContextSubsystem>;

public:
    SE_RTTI(EditorContextSubsystem)

    //~ Begin LegacySubsystemBase
    [[nodiscard]] virtual bool Initialize() override;
    virtual void Release() override;
    //~ End LegacySubsystemBase

public:
    [[nodiscard]] EditorSelection& GetSelection() { return selection; }
    [[nodiscard]] const EditorSelection& GetSelection() const { return selection; }

    /** 특정 Entity 하나를 자식 계층 포함하여 삭제합니다. */
    void DeleteEntity(Entity entity);

    /** EditorSelection에 선택된 모든 Entity를 삭제합니다. */
    void DeleteSelectedEntities();

private:
    void DeleteEntityRecursive(World& world, Entity entity);

private:
    SE_ANNOTATE(selection, Ignore)
    EditorSelection selection;

    SE_ANNOTATE(entity_subsystem, Ignore)
    EntitySubsystem* entity_subsystem = nullptr;
};
} // namespace se::editor

SE_DECLARE_REFLECTION(se::editor::EditorContextSubsystem, SE_EDITOR_API)
