#pragma once

#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"
#include "SimpleEngine/Core/Reflection/Rtti.h"
#include "SimpleEngine/Core/Subsystem/Legacy/SubsystemBase.h"

#include "SDL3/SDL_gpu.h"


namespace se
{
class AssetSubsystem;
class EntitySubsystem;
class FrameClock;
class RenderSubsystem;
struct FramePacket;
} // namespace se

namespace se::editor
{
class EditorUISubsystem;
class EditorViewportSubsystem;

/**
 * 뷰포트와 에디터 UI를 그리는 Subsystem
 */
class EditorRenderSubsystem : public LegacySubsystemBase
{
    friend struct ::se::Registrar<EditorRenderSubsystem>;

public:
    SE_RTTI(EditorRenderSubsystem)

    [[nodiscard]] virtual bool Initialize() override;
    virtual void Release() override;

    /** 보이는 뷰포트와 에디터 UI를 한 프레임 렌더링합니다. */
    void Render();

private:
    /** Asset Load 및 residency 체크 후 FramePacket의 mesh/texture_upload_requests를 채웁니다. */
    void PrepareGpuUploads(FramePacket& fp) const;

    /** GPU Upload를 수행합니다. */
    void ExecuteGpuUploads(SDL_GPUCommandBuffer* cmd, const FramePacket& fp) const;

private:
    SE_ANNOTATE(frame_clock, Ignore)
    const FrameClock* frame_clock = nullptr;

    SE_ANNOTATE(asset_subsystem, Ignore)
    AssetSubsystem* asset_subsystem = nullptr;

    SE_ANNOTATE(render_subsystem, Ignore)
    RenderSubsystem* render_subsystem = nullptr;

    SE_ANNOTATE(entity_subsystem, Ignore)
    const EntitySubsystem* entity_subsystem = nullptr;

    SE_ANNOTATE(viewport_subsystem, Ignore)
    EditorViewportSubsystem* viewport_subsystem = nullptr;

    SE_ANNOTATE(ui_subsystem, Ignore)
    const EditorUISubsystem* ui_subsystem = nullptr;
};
} // namespace se::editor

SE_DECLARE_REFLECTION(se::editor::EditorRenderSubsystem)
