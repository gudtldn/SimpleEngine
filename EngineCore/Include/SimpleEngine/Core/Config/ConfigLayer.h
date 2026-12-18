#pragma once

#include "SimpleEngine/Core/HAL/PlatformTypes.h"


namespace se
{
/** 설정을 가져올 레이어 종류 */
enum class EConfigLayer : u8
{
    Engine,
    Project,
    User,

    Count,
};
} // namespace se
