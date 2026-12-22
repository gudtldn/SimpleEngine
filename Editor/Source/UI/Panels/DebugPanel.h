#pragma once

#include "SimpleEditor/UI/IEditorPanel.h"

#include "SimpleEngine/Core/Container/Array.h"


namespace se::editor
{
class DebugPanel : public IEditorPanel
{
public:
    DebugPanel();

    [[nodiscard]] virtual const char* GetName() const override;

protected:
    [[nodiscard]] virtual ImGuiWindowFlags GetWindowFlags() const override;
    virtual void DrawContent() override;

private:
    static constexpr i32 MAX_FPS_SAMPLES = 200;

    /** FPS 그래프용 순환 버퍼 */
    Array<f32> fps_history = Array<f32>(MAX_FPS_SAMPLES, 0.0f);
    i32 fps_history_offset = 0;

    /** 처음 그릴 때 채웁니다. */
    const char* graphics_backend_name = nullptr;
};
} // namespace se::editor
