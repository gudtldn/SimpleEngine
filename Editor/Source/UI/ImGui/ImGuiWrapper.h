#pragma once

#include "imgui.h"


namespace se { class InputSubsystem; }

namespace ImGui
{
/** DragScalarNInfinity가 마우스를 제어할 때 쓸 InputSubsystem을 설정합니다. nullptr이면 일반 드래그로 동작합니다. */
void SetDragInputSubsystem(se::InputSubsystem* in_input_subsystem);

bool DragScalarNInfinity(
    const char* label, ImGuiDataType data_type, void* p_data, int components,
    f32 v_speed = 1.0f, const void* p_min = nullptr, const void* p_max = nullptr, const char* format = nullptr,
    ImGuiSliderFlags flags = 0
);
} // namespace ImGui
