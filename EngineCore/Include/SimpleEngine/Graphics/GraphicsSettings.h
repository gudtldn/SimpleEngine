#pragma once

#include "SimpleEngine/Core/HAL/PlatformTypes.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"


namespace se
{
/**
 * 프레젠트 모드 열거형
 */
enum class EPresentMode : u8
{
    Mailbox,
    VSync,
    Immediate,
};

/**
 * [graphics] 섹션 - 렌더링 설정
 */
struct SE_CORE_API GraphicsSettings
{
    /** 프레젠트 모드 */
    EPresentMode present_mode = EPresentMode::Mailbox;

    bool operator==(const GraphicsSettings&) const = default;
};
} // namespace se

SE_DECLARE_REFLECTION(se::EPresentMode, SE_CORE_API)
SE_DECLARE_REFLECTION(se::GraphicsSettings, SE_CORE_API)
