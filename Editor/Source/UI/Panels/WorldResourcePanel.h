#pragma once

#include "SimpleEditor/UI/IEditorPanel.h"


namespace se { class EntitySubsystem; }

namespace se::editor
{
/**
 * World의 Resource를 표시하고 편집하는 패널
 */
class WorldResourcePanel : public IEditorPanel
{
public:
    explicit WorldResourcePanel(EntitySubsystem& in_entity_subsystem);

    [[nodiscard]] virtual const char* GetName() const override;

protected:
    virtual void DrawContent() override;

private:
    EntitySubsystem& entity_subsystem;
};
} // namespace se::editor
