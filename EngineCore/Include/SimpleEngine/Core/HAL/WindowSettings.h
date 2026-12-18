#pragma once

#include "SimpleEngine/Core/Container/String.h"
#include "SimpleEngine/Core/HAL/PlatformTypes.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"


namespace se
{
/**
 * [window] 섹션 - 윈도우 설정
 */
struct SE_CORE_API WindowSettings
{
    // 창 이름
    String title = "SimpleEngine Editor";

    // 창 크기 설정
    u32 width = 1280;
    u32 height = 720;

    // 전체화면 여부
    bool fullscreen = false;

    // 전체화면 창모드 여부
    bool borderless = false;

    // 창 크기 조절할 수 있는지 여부
    bool resizable = true;

    bool operator==(const WindowSettings&) const = default;
};
} // namespace se

SE_DECLARE_REFLECTION(se::WindowSettings, SE_CORE_API)
