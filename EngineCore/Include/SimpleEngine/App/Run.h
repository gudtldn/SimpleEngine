#pragma once

#include "SimpleEngine/App/Application.h"


namespace se
{
/**
 * Application을 시작하고 종료 요청이 올 때까지 프레임을 반복합니다.
 * @return 프로세스 종료 코드
 */
[[nodiscard]] SE_CORE_API int Run(const ApplicationDesc& desc);
} // namespace se
