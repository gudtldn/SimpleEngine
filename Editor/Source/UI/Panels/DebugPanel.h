#pragma once

#include "SimpleEditor/UI/IEditorPanel.h"

#include "SimpleEngine/Core/Container/FixedArray.h"


namespace se
{
class Application;
class FrameClock;
class InputSubsystem;
class RenderSubsystem;
} // namespace se

namespace se::editor
{
class DebugPanel : public IEditorPanel
{
public:
    DebugPanel(
        Application& in_application,
        const FrameClock& in_frame_clock,
        const RenderSubsystem& in_render_subsystem,
        InputSubsystem& in_input_subsystem
    );

    [[nodiscard]] virtual const char* GetName() const override;

protected:
    [[nodiscard]] virtual ImGuiWindowFlags GetWindowFlags() const override;
    virtual void DrawContent() override;

private:
    static constexpr i32 MAX_FPS_SAMPLES = 200;

    Application& application;
    const FrameClock& frame_clock;
    const RenderSubsystem& render_subsystem;
    InputSubsystem& input_subsystem;

    /** FPS 그래프용 순환 버퍼 */
    FixedArray<f32, MAX_FPS_SAMPLES> fps_history{};
    i32 fps_history_offset = 0;

    /** 그래픽스 백엔드 이름 캐시 */
    const char* graphics_backend_name = nullptr;
};
} // namespace se::editor
