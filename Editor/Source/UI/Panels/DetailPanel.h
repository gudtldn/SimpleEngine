#pragma once

#include "SimpleEditor/UI/IEditorPanel.h"

#include "SimpleEngine/Core/Container/HashMap.h"
#include "SimpleEngine/Core/Math/Math.h"
#include "SimpleEngine/ECS/Entity.h"


namespace se { class EntitySubsystem; }
namespace se::editor { class EditorContextSubsystem; }

namespace se::editor
{
class DetailPanel : public IEditorPanel
{
public:
    DetailPanel(EntitySubsystem& in_entity_subsystem, const EditorContextSubsystem& in_editor_context);

    [[nodiscard]] virtual const char* GetName() const override;

protected:
    virtual void DrawContent() override;

private:
    struct CachedRotator
    {
        Quaternion source_quat = Quaternion::Identity();
        Rotator euler = Rotator::ZeroRotator();
        bool is_editing = false;
    };

    EntitySubsystem& entity_subsystem;
    const EditorContextSubsystem& editor_context;

    /** 선택 유효성 체크를 위한 마지막으로 선택된 Entity */
    Entity last_selected_entity;

    /** 컴포넌트 추가 팝업의 검색어 */
    char component_filter[64] = "";

    /** TransformComponent Rotation 편집용 Euler 캐시 */
    HashMap<Entity, CachedRotator> rotator_cache;
};
} // namespace se::editor
