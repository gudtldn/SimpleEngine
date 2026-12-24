#pragma once

#include "SimpleEditor/EditorCommon.h"
#include "SimpleEditor/UI/IEditorPanel.h"

#include "SimpleEngine/Core/Functional/MultiDelegate.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"
#include "SimpleEngine/Core/Reflection/Rtti.h"
#include "SimpleEngine/Core/Subsystem/IUpdatable.h"
#include "SimpleEngine/Core/Subsystem/Legacy/SubsystemBase.h"
#include "SimpleEngine/Utility/Debug.h"


namespace se::editor
{
class SE_EDITOR_API EditorUISubsystem : public LegacySubsystemBase, public IUpdatable
{
    friend struct ::se::Registrar<EditorUISubsystem>;

public:
    SE_RTTI(EditorUISubsystem)

    EditorUISubsystem() = default;
    virtual ~EditorUISubsystem() override = default;

    // unique_ptr 멤버로 인해 복사/이동 불가
    EditorUISubsystem(const EditorUISubsystem&) = delete;
    EditorUISubsystem& operator=(const EditorUISubsystem&) = delete;
    EditorUISubsystem(EditorUISubsystem&&) = delete;
    EditorUISubsystem& operator=(EditorUISubsystem&&) = delete;

public:
    //~ Begin LegacySubsystemBase
    [[nodiscard]] virtual bool Initialize() override;
    virtual void Release() override;
    //~ End LegacySubsystemBase

    //~ Begin IUpdatable
    virtual void PreUpdate() override;
    virtual void Update(f64 delta_time) override;
    virtual void PostUpdate() override;
    //~ End IUpdatable

public:
    template <typename PanelType, typename... Args>
        requires std::derived_from<PanelType, IEditorPanel>
    PanelType& RegisterPanel(const StringName& panel_id, Args&&... args);

    [[nodiscard]] Optional<const IEditorPanel&> GetPanel(const StringName& panel_id) const;

    /** 등록된 패널 중 하나라도 ImGui 포커스 상태인지 확인합니다. */
    [[nodiscard]] bool IsAnyPanelFocused() const;

private:
    void SetupDockSpace();
    void DrawMainMenu();

private:
    SE_ANNOTATE(panels, Ignore)
    HashMap<StringName, std::unique_ptr<IEditorPanel>> panels; // TODO: Key GUID로 바꿀까
    SE_ANNOTATE(sdl_event_handle, Ignore)
    ScopedDelegateHandle sdl_event_handle;
};

template <typename PanelType, typename... Args>
    requires std::derived_from<PanelType, IEditorPanel>
PanelType& EditorUISubsystem::RegisterPanel(const StringName& panel_id, Args&&... args)
{
    SE_ASSERT(!panels.Contains(panel_id), "Panel '{}' is already registered", panel_id);

    auto panel = std::make_unique<PanelType>(std::forward<Args>(args)...);
    PanelType& panel_ref = *panel;

    panels.Emplace(panel_id, std::move(panel));
    return panel_ref;
}
} // namespace se::editor

SE_DECLARE_REFLECTION(se::editor::EditorUISubsystem, SE_EDITOR_API)
