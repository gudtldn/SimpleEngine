#pragma once

#include "SimpleEngine/Core/HAL/PlatformTypes.h"


namespace se
{
/**
 * CPU의 하드웨어 기능 지원 여부를 제공하는 함수 모음
 */
namespace cpu_info
{
// x86/x64 SIMD Support
[[nodiscard]] SE_CORE_API bool HasSSE();
[[nodiscard]] SE_CORE_API bool HasSSE2();
[[nodiscard]] SE_CORE_API bool HasSSE3();
[[nodiscard]] SE_CORE_API bool HasSSSE3();
[[nodiscard]] SE_CORE_API bool HasSSE4_1();
[[nodiscard]] SE_CORE_API bool HasSSE4_2();
[[nodiscard]] SE_CORE_API bool HasAVX();
[[nodiscard]] SE_CORE_API bool HasAVX2();
[[nodiscard]] SE_CORE_API bool HasFMA3();
[[nodiscard]] SE_CORE_API bool HasFMA4();
[[nodiscard]] SE_CORE_API bool HasAVX512F(); // AVX512 Foundation

// ARM SIMD Support
[[nodiscard]] SE_CORE_API bool HasNEON();

/**
 * SE_SIMD_LEVEL로 빌드된 SIMD 명령어를 현재 CPU가 지원하는지 검증합니다.
 * 만약 미지원 시, 프로그램을 종료합니다.
 */
SE_CORE_API void ValidateSimdSupport();
} // namespace cpu_info
} // namespace se
