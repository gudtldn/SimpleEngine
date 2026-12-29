#include "SimpleEditor/UI/EditorViewportSubsystem.h"
#include "SimpleEditor/Core/EditorContextSubsystem.h"

#include "SimpleEngine/Core/Input/InputSubsystem.h"
#include "SimpleEngine/Core/Math/MathReflection.h"
#include "SimpleEngine/Core/Math/TransformUtility.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Subsystem/Legacy/SubsystemRegistration.h"
#include "SimpleEngine/ECS/EntityPickId.h"
#include "SimpleEngine/ECS/EntitySubsystem.h"
#include "SimpleEngine/ECS/World.h"
#include "SimpleEngine/ECS/Components/ParentComponent.h"
#include "SimpleEngine/Graphics/Device/RenderDevice.h"
#include "SimpleEngine/Graphics/RenderSubsystem.h"
#include "SimpleEngine/Utility/SubsystemUtils.h"

#include "imgui.h"

#include <ranges>


namespace se::editor
{
using namespace se::math;

SE_REGISTER_LEGACY_SUBSYSTEM(EditorViewportSubsystem)
    .DependsOn<RenderSubsystem>()
    .DependsOn<InputSubsystem>()
    .DependsOn<EntitySubsystem>()
    .DependsOn<EditorContextSubsystem>()
    .UpdateDependsOn<EntitySubsystem>();

bool EditorViewportSubsystem::Initialize()
{
    input_subsystem = &GetSubsystemChecked<InputSubsystem>();
    entity_subsystem = &GetSubsystemChecked<EntitySubsystem>();
    editor_context = &GetSubsystemChecked<EditorContextSubsystem>();
    render_device = &GetSubsystemChecked<RenderSubsystem>().GetRenderDevice();
    return gizmo.Initialize(*render_device, *input_subsystem, *entity_subsystem, *editor_context)
        && picker.Initialize(*render_device);
}

void EditorViewportSubsystem::Release()
{
    gizmo.Release();
    picker.Release();

    if (render_device)
    {
        for (const ViewportState& state : viewports | std::views::values)
        {
            if (state.color_texture)
            {
                render_device->DestroyTexture(state.color_texture);
            }
        }
    }
    viewports.Clear();
    render_device = nullptr;
    input_subsystem = nullptr;
    entity_subsystem = nullptr;
    editor_context = nullptr;
}

void EditorViewportSubsystem::Update(f64 delta_time)
{
    // 우클릭으로 호버된 뷰포트의 카메라 제어를 활성화
    if (input_subsystem->IsMouseButtonPressed(EMouseButton::Right))
    {
        for (const auto& [id, state] : viewports)
        {
            if (state.is_hovered)
            {
                active_camera_viewport = id;
                last_mouse_pos = input_subsystem->GetLocalMousePosition();

                input_subsystem->SetRelativeMouseMode(true);
                break;
            }
        }
    }
    else if (input_subsystem->IsMouseButtonReleased(EMouseButton::Right))
    {
        if (active_camera_viewport != StringName::None)
        {
            ViewportState& release_state = viewports[active_camera_viewport];
            EditorCameraState& release_cam = release_state.GetActiveCamera();
            release_cam.velocity = Vector3::Zero();

            input_subsystem->SetLocalMousePosition(last_mouse_pos);
            input_subsystem->SetRelativeMouseMode(false);

            active_camera_viewport = StringName::None;
            last_mouse_pos = Vector2f::Zero();
        }
    }

    // TODO: 카메라 모드(flythrough/orbit 등)가 추가되거나 Update()가 비대해지면 EditorCameraSubsystem으로 분리할 것
    // 활성 카메라 입력 처리
    if (active_camera_viewport != StringName::None && input_subsystem->IsMouseButtonDown(EMouseButton::Right))
    {
        ViewportState& active_state = viewports[active_camera_viewport];
        EditorCameraState& camera = active_state.GetActiveCamera();

        const Vector2f mouse_delta = input_subsystem->GetMouseDelta();

        if (active_state.view_mode == EViewMode::Perspective)
        {
            // Perspective Flythrough
            // 마우스 회전 yaw(Z축), pitch(X축) | TODO: 나중에 쿼터니언으로 수정
            camera.rotation.yaw -= Degree{ mouse_delta.x * camera.look_sensitivity };
            camera.rotation.yaw = Degree{ Fmod(*camera.rotation.yaw, 360.0) };
            camera.rotation.pitch -= Degree{ mouse_delta.y * camera.look_sensitivity };
            camera.rotation.pitch = Degree{ Clamp(*camera.rotation.pitch, -89.0, 89.0) };

            // WASD/QE 이동
            const Vector3 forward = camera.rotation.GetForwardVector();
            const Vector3 right = camera.rotation.GetRightVector();
            const Vector3 up = camera.rotation.GetUpVector();

            Vector3 target_velocity = Vector3::Zero();
            if (input_subsystem->IsKeyDown(EKeyCode::W)) { target_velocity += forward; }
            if (input_subsystem->IsKeyDown(EKeyCode::S)) { target_velocity -= forward; }
            if (input_subsystem->IsKeyDown(EKeyCode::D)) { target_velocity += right; }
            if (input_subsystem->IsKeyDown(EKeyCode::A)) { target_velocity -= right; }
            if (input_subsystem->IsKeyDown(EKeyCode::E)) { target_velocity += Vector3::Up(); }
            if (input_subsystem->IsKeyDown(EKeyCode::Q)) { target_velocity -= Vector3::Up(); }
            if (input_subsystem->IsKeyDown(EKeyCode::R)) { target_velocity += up; }
            if (input_subsystem->IsKeyDown(EKeyCode::F)) { target_velocity -= up; }

            if (!target_velocity.IsNearlyZero())
            {
                target_velocity = target_velocity.GetNormalized() * camera.move_speed;
            }

            // Exponential smoothing: frame-rate independent 가속/감속 (smoothing이 클수록 반응이 빠름)
            constexpr f64 SMOOTHING = 12.0;
            const f64 alpha = 1.0 - Exp(-SMOOTHING * delta_time);
            camera.velocity = camera.velocity + (target_velocity - camera.velocity) * alpha;

            camera.position += camera.velocity * delta_time;

            // Perspective에서 스크롤로 이동 속도 조절
            const f32 scroll = input_subsystem->GetMouseWheel().y;
            if (scroll != 0.0f)
            {
                camera.move_speed *= (scroll > 0.0f) ? 1.1 : (1.0 / 1.1);
                camera.move_speed = Clamp(camera.move_speed, 0.1, 1000.0);
            }
        }
        else
        {
            // Pan 평면의 로컬 기저 벡터 도출 (Top/Bottom 뷰 특이점 우회)
            const Vector3 forward = camera.rotation.GetForwardVector();
            const bool is_top_bottom = (active_state.view_mode == EViewMode::Top || active_state.view_mode == EViewMode::Bottom);

            const Vector3 view_up = is_top_bottom ? Vector3{ 0.0, 1.0, 0.0 } : Vector3::Up();
            const Vector3 screen_right = view_up.Cross(forward).GetNormalized();
            const Vector3 screen_up = forward.Cross(screen_right);

            // 마우스 픽셀 이동량을 월드 스케일로 환산 (줌 레벨에 비례)
            const f64 viewport_w = static_cast<f64>(active_state.render_view.width);
            const f64 pan_scale = camera.ortho_width / viewport_w;

            // 카메라 이동
            camera.position += screen_right * (static_cast<f64>(mouse_delta.x) * pan_scale);
            camera.position += screen_up * (static_cast<f64>(mouse_delta.y) * pan_scale);
        }

        // 카메라가 활성화 되어있는 동안, 마우스를 last_pos에 고정
        input_subsystem->SetLocalMousePosition(last_mouse_pos);
    }

    // Ortho 줌: 우클릭 없이 호버 상태에서 스크롤로 가능
    {
        const f32 ortho_scroll = input_subsystem->GetMouseWheel().y;
        if (ortho_scroll != 0.0f)
        {
            for (ViewportState& state : viewports | std::views::values)
            {
                if (state.is_hovered && state.IsOrthographicView())
                {
                    state.ortho_camera.ortho_width *= (ortho_scroll > 0.0f) ? (1.0 / 1.1) : 1.1;
                    state.ortho_camera.ortho_width = Clamp(state.ortho_camera.ortho_width, 0.1, 10000.0);
                    break;
                }
            }
        }
    }

    // 기즈모 모드/좌표계 단축키 (카메라 비활성 + 텍스트 입력 아닐 때)
    if (active_camera_viewport == StringName::None && !ImGui::GetIO().WantTextInput)
    {
        if (focused_viewport != StringName::None && !gizmo.IsDragging())
        {
            if (input_subsystem->IsKeyPressed(EKeyCode::W))
            {
                SetViewportGizmoMode(focused_viewport, EGizmoMode::Translate);
            }
            else if (input_subsystem->IsKeyPressed(EKeyCode::E))
            {
                SetViewportGizmoMode(focused_viewport, EGizmoMode::Rotate);
            }
            else if (input_subsystem->IsKeyPressed(EKeyCode::R))
            {
                SetViewportGizmoMode(focused_viewport, EGizmoMode::Scale);
            }
            else if (input_subsystem->IsKeyPressed(EKeyCode::Space))
            {
                switch (GetViewportGizmoMode(focused_viewport))
                {
                case EGizmoMode::Translate: SetViewportGizmoMode(focused_viewport, EGizmoMode::Rotate); break;
                case EGizmoMode::Rotate:    SetViewportGizmoMode(focused_viewport, EGizmoMode::Scale); break;
                case EGizmoMode::Scale:     SetViewportGizmoMode(focused_viewport, EGizmoMode::Translate); break;
                default: SE_UNREACHABLE();
                }
            }
            else if (
                GetViewportGizmoMode(focused_viewport) != EGizmoMode::Scale
                && input_subsystem->HasModifier(EModifier::Ctrl)
                && input_subsystem->IsKeyPressed(EKeyCode::Grave)
            )
            {
                ToggleViewportCoordinateSpace(focused_viewport);
            }
        }
    }

    // 모든 뷰포트의 render_view에 최신 카메라 행렬을 반영
    for (ViewportState& state : viewports | std::views::values)
    {
        if (state.render_view.width == 0 || state.render_view.height == 0)
        {
            continue;
        }

        const EditorCameraState& camera = state.GetActiveCamera();
        const Vector3 forward_dir = camera.rotation.GetForwardVector();
        const f64 aspect = static_cast<f64>(state.render_view.width) / static_cast<f64>(state.render_view.height);

        // Top/Bottom 뷰는 Up을 Y축을 기준으로 설정
        const bool is_top_bottom = (state.view_mode == EViewMode::Top || state.view_mode == EViewMode::Bottom);
        const Vector3 view_up = is_top_bottom ? Vector3{ 0.0, 1.0, 0.0 } : Vector3::Up();

        if (state.IsPerspectiveView())
        {
            // 카메라 위치 설정
            state.render_view.camera_pos = camera.position;

            // VP 행렬 설정
            state.render_view.view_matrix = transform_utility::MakeViewMatrix(
                camera.position,
                camera.position + forward_dir,
                view_up
            );
            state.render_view.projection_matrix = transform_utility::MakePerspectiveMatrix(
                Radian{ camera.fov_y },
                aspect,
                camera.near_plane,
                camera.far_plane
            );
        }
        else
        {
            const f64 depth_half = camera.far_plane * 0.5;
            const Vector3 ortho_eye = camera.position
                - forward_dir * forward_dir.Dot(camera.position) // Depth 성분 제거
                - forward_dir * depth_half;                      // 이후 클리핑 공간의 정중앙에 물체를 두기 위해 카메라를 뒤로 이동

            // 카메라 위치 설정
            state.render_view.camera_pos = ortho_eye;

            // VP 행렬 설정
            state.render_view.view_matrix = transform_utility::MakeViewMatrix(
                ortho_eye,
                ortho_eye + forward_dir,
                view_up
            );

            const f64 ortho_height = camera.ortho_width / aspect;
            state.render_view.projection_matrix = transform_utility::MakeOrthographicMatrix(
                camera.ortho_width,
                ortho_height,
                camera.near_plane,
                camera.far_plane
            );
        }

        // 카메라 투영 관련 설정
        state.render_view.near_plane = camera.near_plane;
        state.render_view.far_plane = camera.far_plane;
        state.render_view.fov_y = camera.fov_y;
    }

    // 갱신된 카메라 행렬을 기준으로 기즈모 드래그를 처리
    gizmo.Update(*this);

    // 기즈모 드래그 여부가 갱신된 뒤에 클릭 선택을 처리
    HandleClickSelection();
    HandleDeleteShortcut();
}

void EditorViewportSubsystem::HandleDeleteShortcut()
{
    // 카메라 조작 중에는 처리하지 않음
    if (IsAnyCameraActive())
    {
        return;
    }

    // 텍스트 입력 중에는 처리하지 않음 (이름 변경 등)
    if (ImGui::GetIO().WantTextInput)
    {
        return;
    }

    // 에디터 윈도우가 포커스 상태가 아니면 처리하지 않음
    if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_AnyWindow))
    {
        return;
    }

    if (input_subsystem->IsKeyPressed(EKeyCode::Delete))
    {
        editor_context->DeleteSelectedEntities();
    }
}

void EditorViewportSubsystem::HandleClickSelection()
{
    // 카메라 조작 중에는 선택 처리하지 않음
    if (IsAnyCameraActive())
    {
        return;
    }

    // 기즈모 드래그 중에는 선택 처리하지 않음
    if (gizmo.IsDragging())
    {
        return;
    }

    // 좌클릭 시에만
    if (!input_subsystem->IsMouseButtonPressed(EMouseButton::Left))
    {
        return;
    }

    // 기즈모 축에 호버 중이면 기즈모 인터랙션 -> 선택 로직 건너뜀
    if (gizmo.GetHoveredAxis() != EGizmoAxis::None)
    {
        return;
    }

    // 호버된 뷰포트가 없으면 처리하지 않음
    if (!GetHoveredViewportInfo().HasValue())
    {
        return;
    }

    const EntityPickId pick_id = picker.GetPickId();
    if (const auto decoded_id = pick_id.Decode())
    {
        World& world = entity_subsystem->GetMainWorld().GetWorld();
        if (const auto resolved = world.TryResolveEntity(*decoded_id))
        {
            // pick된 entity(메시 자식)로부터 root entity까지 부모 체인 탐색
            // TODO: drill-down 구현 - root가 이미 선택된 상태에서 재클릭 시 자식 선택
            Entity target = *resolved;
            while (const auto parent = world.TryGetComponent<ParentComponent>(target))
            {
                if (!world.IsEntityAlive(parent->parent))
                {
                    break;
                }
                target = parent->parent;
            }

            const bool clear_others = !input_subsystem->HasModifier(EModifier::Ctrl);
            editor_context->GetSelection().SelectEntity(target, clear_others);
        }
        else
        {
            // stale entity id (이미 삭제됨) -> 빈 공간 클릭과 동일 처리
            editor_context->GetSelection().ClearSelection();
        }
    }
    else
    {
        // 빈 공간 클릭 -> 선택 해제
        editor_context->GetSelection().ClearSelection();
    }
}

void EditorViewportSubsystem::UpdateViewportSize(const StringName& viewport_id, u32 new_width, u32 new_height)
{
    if (new_width == 0 || new_height == 0)
    {
        if (const auto state = viewports.Find(viewport_id))
        {
            if (state->color_texture)
            {
                render_device->DestroyTexture(
                    std::exchange(state->color_texture, {})
                );
            }
        }
        return;
    }

    // 텍스처가 없거나, 크기가 변경된 경우 재생성
    ViewportState& state = viewports.Entry(viewport_id).OrDefault();

    // 최초 뷰포트 등록 시 기본 포커스 대상으로 설정
    if (focused_viewport == StringName::None)
    {
        focused_viewport = viewport_id;
    }

    if (
        !state.color_texture.IsValid()
        || state.render_view.width != new_width
        || state.render_view.height != new_height
    )
    {
        if (state.color_texture)
        {
            render_device->DestroyTexture(state.color_texture);
        }

        state.color_texture = render_device->CreateTexture({
            .type = SDL_GPU_TEXTURETYPE_2D,
            .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB,
            .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
            .width = new_width,
            .height = new_height,
            .layer_count_or_depth = 1,
            .num_levels = 1,
            .sample_count = SDL_GPU_SAMPLECOUNT_1,
        }, "Viewport_ColorTarget");
        state.render_view.width = new_width;
        state.render_view.height = new_height;
        state.color_target_name = viewport_id;
        state.depth_target_name = String::Format("{}_Depth", viewport_id);
    }
}

void EditorViewportSubsystem::UpdateViewportFocus(const StringName& viewport_id, bool focused, bool hovered)
{
    if (const auto state = viewports.Find(viewport_id))
    {
        state->is_focused = focused;
        state->is_hovered = hovered;
    }

    if (focused)
    {
        focused_viewport = viewport_id;
    }
    // 포커스를 잃어도 focused_viewport를 초기화하지 않음
    // -> 마지막으로 포커스된 뷰포트를 기준으로 기즈모 등이 계속 렌더링됨
}

void EditorViewportSubsystem::SetViewportRenderingMode(const StringName& viewport_id, ERenderingMode mode)
{
    if (const auto state = viewports.Find(viewport_id))
    {
        state->render_view.rendering_mode = mode;
    }
}

void EditorViewportSubsystem::SetViewportShowFlags(const StringName& viewport_id, ShowFlags flags)
{
    if (const auto state = viewports.Find(viewport_id))
    {
        state->render_view.show_flags = flags;
    }
}

void EditorViewportSubsystem::SetViewportGizmoMode(const StringName& viewport_id, EGizmoMode mode)
{
    if (const auto state = viewports.Find(viewport_id))
    {
        const EGizmoMode prev_mode = state->gizmo_mode;
        state->gizmo_mode = mode;

        // Scale -> 다른 모드: 이전 좌표계 복원
        if (prev_mode == EGizmoMode::Scale && mode != EGizmoMode::Scale)
        {
            state->coordinate_space = state->pre_scale_coordinate_space;
        }
        // 다른 모드 -> Scale: 현재 좌표계 백업 후 Local 강제
        else if (prev_mode != EGizmoMode::Scale && mode == EGizmoMode::Scale)
        {
            state->pre_scale_coordinate_space = state->coordinate_space;
            state->coordinate_space = ECoordinateSpace::Local;
        }
    }
}

EGizmoMode EditorViewportSubsystem::GetViewportGizmoMode(const StringName& viewport_id) const
{
    return viewports.Find(viewport_id).Map([](const ViewportState& state)
    {
        return state.gizmo_mode;
    }).ValueOr(EGizmoMode::Translate);
}

void EditorViewportSubsystem::SetViewportCoordinateSpace(const StringName& viewport_id, ECoordinateSpace space)
{
    if (const auto state = viewports.Find(viewport_id))
    {
        state->coordinate_space = space;
    }
}

void EditorViewportSubsystem::ToggleViewportCoordinateSpace(const StringName& viewport_id)
{
    if (const auto state = viewports.Find(viewport_id))
    {
        state->coordinate_space = (state->coordinate_space == ECoordinateSpace::Local)
                                      ? ECoordinateSpace::World
                                      : ECoordinateSpace::Local;
    }
}

ECoordinateSpace EditorViewportSubsystem::GetViewportCoordinateSpace(const StringName& viewport_id) const
{
    return viewports.Find(viewport_id).Map([](const ViewportState& state)
    {
        return state.coordinate_space;
    }).ValueOr(ECoordinateSpace::World);
}

void EditorViewportSubsystem::SetViewportViewMode(const StringName& viewport_id, EViewMode mode)
{
    if (const auto state = viewports.Find(viewport_id))
    {
        state->view_mode = mode;
        if (mode != EViewMode::Perspective)
        {
            state->ortho_camera.velocity = Vector3::Zero(); // 관성 초기화
            switch (mode)
            {
            case EViewMode::Top:    state->ortho_camera.rotation = Rotator{ -90.0_deg, 0.0_deg,   0.0_deg }; break;
            case EViewMode::Bottom: state->ortho_camera.rotation = Rotator{  90.0_deg, 0.0_deg,   0.0_deg }; break;
            case EViewMode::Front:  state->ortho_camera.rotation = Rotator{   0.0_deg, 0.0_deg, 180.0_deg }; break;
            case EViewMode::Back:   state->ortho_camera.rotation = Rotator{   0.0_deg, 0.0_deg,   0.0_deg }; break;
            case EViewMode::Right:  state->ortho_camera.rotation = Rotator{   0.0_deg, 0.0_deg,  90.0_deg }; break;
            case EViewMode::Left:   state->ortho_camera.rotation = Rotator{   0.0_deg, 0.0_deg, -90.0_deg }; break;
            default: break;
            }
        }
    }
}

void EditorViewportSubsystem::SetViewportCursorPosition(const StringName& viewport_id, const Vector2f& pos)
{
    if (const auto state = viewports.Find(viewport_id))
    {
        state->cursor_viewport_pos = pos;
    }
}

EViewMode EditorViewportSubsystem::GetViewportViewMode(const StringName& viewport_id) const
{
    return viewports.Find(viewport_id).Map([](const ViewportState& state)
    {
        return state.view_mode;
    }).ValueOr(EViewMode::Perspective);
}

void* EditorViewportSubsystem::GetViewportTextureID(const StringName& viewport_id) const
{
    if (const auto state = viewports.Find(viewport_id))
    {
        if (state->color_texture.IsValid())
        {
            if (const auto tex_resource = render_device->GetTexture(state->color_texture))
            {
                return tex_resource->handle;
            }
        }
    }
    return nullptr;
}

Optional<const EditorCameraState&> EditorViewportSubsystem::GetViewportCamera(const StringName& viewport_id) const
{
    return viewports.Find(viewport_id).Map([](const ViewportState& state) -> const EditorCameraState&
    {
        return (state.view_mode == EViewMode::Perspective) ? state.persp_camera : state.ortho_camera;
    });
}

Optional<EditorCameraState&> EditorViewportSubsystem::GetViewportCamera(const StringName& viewport_id)
{
    return viewports.Find(viewport_id).Map([](ViewportState& state) -> EditorCameraState&
    {
        return (state.view_mode == EViewMode::Perspective) ? state.persp_camera : state.ortho_camera;
    });
}
} // namespace se::editor


SE_REFLECT_BEGIN(se::editor::ViewportState)
    SE_FIELD(color_texture)
    SE_FIELD(render_view)
    SE_FIELD(color_target_name)
    SE_FIELD(depth_target_name)
    SE_FIELD(is_focused)
    SE_FIELD(is_hovered)
    SE_FIELD(persp_camera)
    SE_FIELD(ortho_camera)
    SE_FIELD(view_mode)
    SE_FIELD(gizmo_mode)
    SE_FIELD(coordinate_space)
    SE_FIELD(pre_scale_coordinate_space)
    SE_FIELD(cursor_viewport_pos)
SE_REFLECT_END()

SE_REFLECT_BEGIN(se::editor::EditorViewportSubsystem)
    SE_BASE(se::LegacySubsystemBase)
    SE_BASE(se::IUpdatable)
    SE_FIELD(input_subsystem)
    SE_FIELD(render_device)
    SE_FIELD(entity_subsystem)
    SE_FIELD(editor_context)
    SE_FIELD(gizmo)
    SE_FIELD(picker)
    SE_FIELD(viewports)
    SE_FIELD(focused_viewport)
    SE_FIELD(active_camera_viewport)
    SE_FIELD(last_mouse_pos)
SE_REFLECT_END()
