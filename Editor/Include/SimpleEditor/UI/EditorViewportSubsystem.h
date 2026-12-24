#pragma once

#include "SimpleEditor/EditorCommon.h"
#include "SimpleEditor/Camera/EditorCameraState.h"
#include "SimpleEditor/Gizmo/ViewportGizmo.h"
#include "SimpleEditor/Gizmo/GizmoTypes.h"
#include "SimpleEditor/Picking/ViewportPicker.h"
#include "SimpleEditor/UI/ViewModeTypes.h"

#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"
#include "SimpleEngine/Core/Reflection/Rtti.h"
#include "SimpleEngine/Core/Subsystem/IUpdatable.h"
#include "SimpleEngine/Core/Subsystem/Legacy/SubsystemBase.h"
#include "SimpleEngine/Core/Types/StringName.h"
#include "SimpleEngine/Graphics/Device/RID.h"
#include "SimpleEngine/Graphics/View/RenderView.h"

// forward declaration
namespace se
{
class EntitySubsystem;
class InputSubsystem;
class RenderDevice;
namespace editor
{
class EditorContextSubsystem;
class ViewportPanel;
} // namespace editor
} // namespace se


namespace se::editor
{
/**
 * 뷰포트 하나의 모든 상태를 담는 구조체
 */
struct ViewportState
{
public:
    // 렌더 리소스
    RID color_texture;
    RenderView render_view;
    StringName color_target_name;
    StringName depth_target_name;
    bool is_focused = false;
    bool is_hovered = false;

    // 카메라
    EditorCameraState persp_camera;               // Perspective 전용
    EditorCameraState ortho_camera;               // Orthographic 전용
    EViewMode view_mode = EViewMode::Perspective; // 현재 활성 뷰 모드

    // 인터랙션
    EGizmoMode gizmo_mode = EGizmoMode::Translate;
    ECoordinateSpace coordinate_space = ECoordinateSpace::World;
    ECoordinateSpace pre_scale_coordinate_space = ECoordinateSpace::World; // Scale 모드 진입 전 좌표계 백업
    Vector2f cursor_viewport_pos;  // 뷰포트 로컬 커서 좌표 (0,0 = content 좌상단)

public:
    /** 현재 활성화된 ViewMode에 대한 카메라를 가져옵니다. */
    [[nodiscard]] FORCE_INLINE EditorCameraState& GetActiveCamera() { return (view_mode == EViewMode::Perspective) ? persp_camera : ortho_camera; }
    [[nodiscard]] FORCE_INLINE const EditorCameraState& GetActiveCamera() const { return (view_mode == EViewMode::Perspective) ? persp_camera : ortho_camera; }

    [[nodiscard]] FORCE_INLINE bool IsPerspectiveView() const { return view_mode == EViewMode::Perspective; }
    [[nodiscard]] FORCE_INLINE bool IsOrthographicView() const { return view_mode != EViewMode::Perspective; }
};

/**
 * 에디터 내의 뷰포트(씬 렌더링 창) 상태와 렌더링 리소스를 관리하는 Subsystem
 */
class SE_EDITOR_API EditorViewportSubsystem : public LegacySubsystemBase, public IUpdatable
{
    friend struct ::se::Registrar<EditorViewportSubsystem>;

public:
    SE_RTTI(EditorViewportSubsystem)

    [[nodiscard]] virtual bool Initialize() override;
    virtual void Release() override;

    //~ Begin IUpdatable
    virtual void Update(f64 delta_time) override;
    //~ End IUpdatable

public:
    /** 기즈모 접근자 */
    [[nodiscard]] ViewportGizmo& GetGizmo() { return gizmo; }
    [[nodiscard]] const ViewportGizmo& GetGizmo() const { return gizmo; }

    /** 엔티티 피커 접근자 */
    [[nodiscard]] ViewportPicker& GetPicker() { return picker; }
    [[nodiscard]] const ViewportPicker& GetPicker() const { return picker; }

public:
    /**
     * 뷰포트의 크기를 갱신합니다.
     * @note 크기가 변경되었거나 없을 경우 렌더 타겟을 재생성합니다.
     */
    void UpdateViewportSize(const StringName& viewport_id, u32 new_width, u32 new_height);

    /** 뷰포트의 ImGui 포커스/호버 상태를 갱신합니다. */
    void UpdateViewportFocus(const StringName& viewport_id, bool focused, bool hovered);

    /** 뷰포트의 RenderingMode를 설정합니다. */
    void SetViewportRenderingMode(const StringName& viewport_id, ERenderingMode mode);

    /** 뷰포트의 ShowFlags를 설정합니다. */
    void SetViewportShowFlags(const StringName& viewport_id, ShowFlags flags);

    /** 뷰포트의 기즈모 모드를 설정합니다. */
    void SetViewportGizmoMode(const StringName& viewport_id, EGizmoMode mode);

    /** 특정 뷰포트의 기즈모 모드를 반환합니다. */
    [[nodiscard]] EGizmoMode GetViewportGizmoMode(const StringName& viewport_id) const;

    /** 뷰포트의 기즈모 좌표계를 설정합니다. */
    void SetViewportCoordinateSpace(const StringName& viewport_id, ECoordinateSpace space);

    /** 뷰포트의 기즈모 좌표계를 토글합니다. */
    void ToggleViewportCoordinateSpace(const StringName& viewport_id);

    /** 특정 뷰포트의 기즈모 좌표계를 반환합니다. */
    [[nodiscard]] ECoordinateSpace GetViewportCoordinateSpace(const StringName& viewport_id) const;

    /** 뷰포트의 뷰 모드를 설정합니다. */
    void SetViewportViewMode(const StringName& viewport_id, EViewMode mode);

    /** 뷰포트 로컬 커서 좌표를 설정합니다. */
    void SetViewportCursorPosition(const StringName& viewport_id, const Vector2f& pos);

    /** 특정 뷰포트의 뷰 모드를 반환합니다. */
    [[nodiscard]] EViewMode GetViewportViewMode(const StringName& viewport_id) const;

public:
    /** 현재 관리 중인 모든 뷰포트의 상태를 반환합니다. */
    [[nodiscard]] const HashMap<StringName, ViewportState>& GetViewports() const { return viewports; }

    /** 특정 뷰포트의 상태를 반환합니다. */
    [[nodiscard]] Optional<const ViewportState&> GetViewportInfo(const StringName& viewport_id) const { return viewports.Find(viewport_id); }

    /** ImGui로 렌더링하기 위한 TextureID(void*)를 반환합니다. */
    [[nodiscard]] void* GetViewportTextureID(const StringName& viewport_id) const;

    /**
     * 현재 포커스된 뷰포트의 ID를 반환합니다.
     * @return 현재 포커스된 뷰포트의 ID, 없으면 StringName::None
     */
    [[nodiscard]] StringName GetFocusedViewportId() const { return focused_viewport; }

    /** 현재 포커스된 뷰포트의 상태를 반환합니다. */
    [[nodiscard]] Optional<const ViewportState&> GetFocusedViewportInfo() const { return viewports.Find(focused_viewport); }

    /** 현재 마우스가 호버 중인 뷰포트의 상태를 반환합니다. */
    [[nodiscard]] Optional<const ViewportState&> GetHoveredViewportInfo() const
    {
        for (const ViewportState& state : viewports | std::views::values)
        {
            if (state.is_hovered) { return state; }
        }
        return NullOpt;
    }

    /** 카메라 조작(우클릭 드래그) 중인 뷰포트가 있는지 확인합니다. */
    [[nodiscard]] bool IsAnyCameraActive() const { return active_camera_viewport != StringName::None; }

    /** 특정 뷰포트의 카메라 상태를 반환합니다. */
    [[nodiscard]] Optional<const EditorCameraState&> GetViewportCamera(const StringName& viewport_id) const;
    [[nodiscard]] Optional<EditorCameraState&> GetViewportCamera(const StringName& viewport_id);

private:
    /** 좌클릭 시 커서 아래 Entity를 선택합니다. */
    void HandleClickSelection();

    /** Delete 키를 누르면 선택된 Entity를 삭제합니다. */
    void HandleDeleteShortcut();

private:
    SE_ANNOTATE(input_subsystem, Ignore)
    InputSubsystem* input_subsystem = nullptr;

    SE_ANNOTATE(render_device, Ignore)
    RenderDevice* render_device = nullptr;

    SE_ANNOTATE(entity_subsystem, Ignore)
    EntitySubsystem* entity_subsystem = nullptr;

    SE_ANNOTATE(editor_context, Ignore)
    EditorContextSubsystem* editor_context = nullptr;

    SE_ANNOTATE(gizmo, Ignore)
    ViewportGizmo gizmo;

    SE_ANNOTATE(picker, Ignore)
    ViewportPicker picker;

    HashMap<StringName, ViewportState> viewports;

    StringName focused_viewport;
    StringName active_camera_viewport;
    Vector2f last_mouse_pos;
};
} // namespace se::editor

SE_DECLARE_REFLECTION(se::editor::ViewportState, SE_EDITOR_API)
SE_DECLARE_REFLECTION(se::editor::EditorViewportSubsystem, SE_EDITOR_API)
