#pragma once

#include "SimpleEngine/Asset/AssetSubsystem.h"
#include "SimpleEngine/Core/Functional/FunctionRef.h"
#include "SimpleEngine/Core/Functional/MultiDelegate.h"
#include "SimpleEngine/Core/HAL/WindowSubsystem.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"
#include "SimpleEngine/Core/Reflection/Rtti.h"
#include "SimpleEngine/Core/Subsystem/SubsystemBase.h"
#include "SimpleEngine/Debug/DebugLineBuffer.h"
#include "SimpleEngine/Graphics/Device/RenderDevice.h"
#include "SimpleEngine/Graphics/Manager/PSOManager.h"
#include "SimpleEngine/Graphics/Material/SamplerCache.h"
#include "SimpleEngine/Graphics/Memory/GpuResourceManager.h"
#include "SimpleEngine/Graphics/RenderGraph/RenderGraphBuilder.h"
#include "SimpleEngine/Graphics/RenderGraph/RenderGraphExecutor.h"
#include "SimpleEngine/Shader/ShaderBundleSource.h"

#include "SDL3/SDL.h"

#include <memory>


namespace se
{
class SE_CORE_API RenderSubsystem : public SubsystemBase
{
    friend struct ::se::Registrar<RenderSubsystem>;

public:
    SE_RTTI(RenderSubsystem)

    using Requires = Dependencies<WindowSubsystem, AssetSubsystem>;

    [[nodiscard]] virtual bool Initialize() override;
    virtual void Release() override;

    /**
     * GPU Resource를 업로드 후, 각 Window별로 RenderGraph를 구축하여 프레임을 렌더링합니다.
     * @param upload_fn 데이터 전송(Copy)을 위한 콜백 (void(SDL_GPUCommandBuffer*))
     * @param build_fn Window별 Pass 구성을 위한 콜백 (void(RGTextureHandle swapchain, RenderGraphBuilder& builder))
     */
    void RenderFrame(
        FunctionRef<void(SDL_GPUCommandBuffer*)> upload_fn,
        FunctionRef<void(RGTextureHandle, RenderGraphBuilder&)> build_fn
    ) const;

public:
    [[nodiscard]] RenderDevice& GetRenderDevice() const { return *render_device; }
    [[nodiscard]] PSOManager& GetPSOManager() const { return *pso_manager; }
    [[nodiscard]] SamplerCache& GetSamplerCache() const { return *sampler_cache; }
    [[nodiscard]] GpuResourceManager& GetResourceManager() const { return *resource_manager; }
    [[nodiscard]] DebugLineBuffer& GetDebugLines() { return debug_lines; }
    [[nodiscard]] const DebugLineBuffer& GetDebugLines() const { return debug_lines; }

public:
    [[nodiscard]] SDL_GPUPresentMode DetermineBestPresentMode(SDL_Window* window) const;

private:
    /** WindowSubsystem의 on_window_created에서 호출되어 GPU Claim 및 스왑체인 설정을 수행합니다. */
    void OnWindowCreated(SDL_WindowID window_id, SDL_Window* window);

    /** WindowSubsystem의 on_window_destroyed에서 호출되어 GPU Release를 수행합니다. */
    void OnWindowDestroyed(SDL_WindowID window_id, SDL_Window* window);

    /** GraphicsSettings에 맞춰 윈도우의 스왑체인을 설정합니다. GPU Claim 이후에 호출해야 합니다. */
    void ConfigureSwapchain(SDL_WindowID window_id, SDL_Window* window) const;

private:
    SE_ANNOTATE(render_device, Ignore)
    std::unique_ptr<RenderDevice> render_device;

    SE_ANNOTATE(render_graph_builder, Ignore)
    std::unique_ptr<RenderGraphBuilder> render_graph_builder;

    SE_ANNOTATE(render_graph_executor, Ignore)
    std::unique_ptr<RenderGraphExecutor> render_graph_executor;

    SE_ANNOTATE(shader_bundle_source, Ignore)
    std::unique_ptr<DdcShaderBundleSource> shader_bundle_source;

    SE_ANNOTATE(pso_manager, Ignore)
    std::unique_ptr<PSOManager> pso_manager;

    SE_ANNOTATE(sampler_cache, Ignore)
    std::unique_ptr<SamplerCache> sampler_cache;

    SE_ANNOTATE(resource_manager, Ignore)
    std::unique_ptr<GpuResourceManager> resource_manager;

    SE_ANNOTATE(debug_lines, Ignore)
    DebugLineBuffer debug_lines;


    SE_ANNOTATE(window_created_handle, Ignore)
    ScopedDelegateHandle window_created_handle;

    SE_ANNOTATE(window_destroyed_handle, Ignore)
    ScopedDelegateHandle window_destroyed_handle;
};
} // namespace se

SE_DECLARE_REFLECTION(se::RenderSubsystem, SE_CORE_API)
