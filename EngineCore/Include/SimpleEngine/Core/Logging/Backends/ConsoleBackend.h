#pragma once

#include "SimpleEngine/Core/HAL/PlatformTypes.h"
#include "SimpleEngine/Core/Logging/Backends/ILogBackend.h"


namespace se
{
/**
 * ConsoleBackend의 색상 출력 방식
 */
enum class ELogColorMode : u8
{
    Auto, // 터미널이 ANSI 색상을 지원할 때만 색상 출력을 사용함
    Always, // 항상 색상 출력을 사용함
    Never, // 색상 출력을 사용 안함
};

/**
 * 표준 출력(stdout/stderr)을 통해 콘솔에 로그를 남기는 Backend 클래스
 */
class SE_CORE_API ConsoleBackend : public ILogBackend
{
public:
    explicit ConsoleBackend(ELogColorMode color_mode = ELogColorMode::Auto);

    virtual void WriteLog(const LogEntry& entry) override;
    virtual void Flush() override;

    /**
     * 색상 모드와 터미널 지원 여부로 색상을 쓸지 정합니다.
     *
     * @param color_mode 설정된 색상 모드
     * @param terminal_supports_color 터미널이 색상을 지원하는지 여부 (Auto일 때만 쓰입니다)
     */
    [[nodiscard]] static bool ResolveUseColor(ELogColorMode color_mode, bool terminal_supports_color);

private:
    bool use_color;
};
} // namespace se
