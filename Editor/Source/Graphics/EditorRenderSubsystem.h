#pragma once

#include "UI/EditorUISubsystem.h"

#include "SimpleEditor/UI/EditorViewportSubsystem.h"

#include "SimpleEngine/Asset/AssetSubsystem.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"
#include "SimpleEngine/Core/Reflection/Rtti.h"
#include "SimpleEngine/Core/Subsystem/SubsystemBase.h"
#include "SimpleEngine/ECS/EntitySubsystem.h"
#include "SimpleEngine/Graphics/RenderSubsystem.h"

#include "SDL3/SDL_gpu.h"


namespace se
{
struct FramePacket;
} // namespace se

namespace se::editor
{
/**
 * 뷰포트와 에디터 UI를 그리는 Subsystem
 */
class EditorRenderSubsystem : public SubsystemBase
{
    friend struct ::se::Registrar<EditorRenderSubsystem>;

public:
    SE_RTTI(EditorRenderSubsystem)

    using Requires = Dependencies<
        AssetSubsystem,
        RenderSubsystem,
        EntitySubsystem,
        EditorViewportSubsystem,
        EditorUISubsystem
    >;

    [[nodiscard]] virtual bool Initialize() override { return true; }
    virtual void Release() override;
    virtual void RegisterFrameSchedule(FrameScheduler& scheduler) override;

private:
    /** 보이는 뷰포트와 에디터 UI를 한 프레임 렌더링합니다. */
    void Render();

    /** Asset Load 및 residency 체크 후 FramePacket의 mesh/texture_upload_requests를 채웁니다. */
    void PrepareGpuUploads(FramePacket& fp) const;

    /** GPU Upload를 수행합니다. */
    void ExecuteGpuUploads(SDL_GPUCommandBuffer* cmd, const FramePacket& fp) const;
};
} // namespace se::editor

SE_DECLARE_REFLECTION(se::editor::EditorRenderSubsystem)
