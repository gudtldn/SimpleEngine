#pragma once

#include "Asset/EditorAssetSubsystem.h"

#include "SimpleEditor/EditorCommon.h"
#include "SimpleEditor/Core/EditorContextSubsystem.h"
#include "SimpleEditor/UI/EditorViewportSubsystem.h"
#include "SimpleEditor/UI/IEditorPanel.h"

#include "SimpleEngine/Asset/AssetSubsystem.h"
#include "SimpleEngine/Core/Functional/MultiDelegate.h"
#include "SimpleEngine/Core/HAL/WindowSubsystem.h"
#include "SimpleEngine/Core/Input/InputSubsystem.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"
#include "SimpleEngine/Core/Reflection/Rtti.h"
#include "SimpleEngine/Core/Subsystem/SubsystemBase.h"
#include "SimpleEngine/ECS/EntitySubsystem.h"
#include "SimpleEngine/Graphics/RenderSubsystem.h"
#include "SimpleEngine/Utility/Debug.h"


namespace se::editor
{
class EditorUISubsystem : public SubsystemBase
{
    friend struct ::se::Registrar<EditorUISubsystem>;

public:
    SE_RTTI(EditorUISubsystem)

    using Requires = Dependencies<
        WindowSubsystem,
        AssetSubsystem,
        RenderSubsystem,
        InputSubsystem,
        EntitySubsystem,
        EditorContextSubsystem,
        EditorAssetSubsystem,
        EditorViewportSubsystem
    >;

    EditorUISubsystem() = default;
    virtual ~EditorUISubsystem() override = default;

    // unique_ptr 멤버로 인해 복사/이동 불가
    EditorUISubsystem(const EditorUISubsystem&) = delete;
    EditorUISubsystem& operator=(const EditorUISubsystem&) = delete;
    EditorUISubsystem(EditorUISubsystem&&) = delete;
    EditorUISubsystem& operator=(EditorUISubsystem&&) = delete;

public:
    //~ Begin SubsystemBase
    [[nodiscard]] virtual bool Initialize() override;
    virtual void Release() override;
    virtual void RegisterFrameSchedule(FrameScheduler& scheduler) override;
    //~ End SubsystemBase

public:
    template <typename PanelType, typename... Args>
        requires std::derived_from<PanelType, IEditorPanel>
    PanelType& RegisterPanel(const StringName& panel_id, Args&&... args);

    [[nodiscard]] Optional<const IEditorPanel&> GetPanel(const StringName& panel_id) const;

    /** 등록된 패널 중 하나라도 ImGui 포커스 상태인지 확인합니다. */
    [[nodiscard]] bool IsAnyPanelFocused() const;

private:
    /** ImGui 프레임을 시작합니다. */
    void BeginImGuiFrame();

    /** 메뉴와 보이는 패널을 모두 그립니다. */
    void DrawUI();

    /** ImGui 프레임을 끝내고 메인 윈도우 밖으로 꺼낸 패널의 윈도우를 갱신합니다. */
    void EndImGuiFrame();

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

SE_DECLARE_REFLECTION(se::editor::EditorUISubsystem)
