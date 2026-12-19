#include "SimpleEngine/Core/Logging/Backends/ConsoleBackend.h"

#ifdef SE_PLATFORM_WINDOWS
    #include <Windows.h>
#else
    #include "SimpleEngine/Core/Container/StringView.h"
    #include <cstdlib>
#endif

#include <iostream>
#include <print>


namespace
{
namespace LogColors
{
constexpr const char* COLOR_DEBUG   = "\x1b[36m"; // Cyan
constexpr const char* COLOR_INFO    = "\x1b[32m"; // Green
constexpr const char* COLOR_WARNING = "\x1b[33m"; // Yellow
constexpr const char* COLOR_ERROR   = "\x1b[31m"; // Red
constexpr const char* COLOR_FATAL   = "\x1b[35m"; // Magenta
constexpr const char* COLOR_RESET   = "\x1b[0m";  // Reset
}

/** 터미널이 ANSI 색상을 지원하는지 확인합니다. */
bool DetectColorSupport()
{
#ifdef SE_PLATFORM_WINDOWS
    HANDLE console = GetStdHandle(STD_OUTPUT_HANDLE);
    if (console == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    DWORD mode = 0;
    if (GetConsoleMode(console, &mode))
    {
        return (mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
    }
    return false;
#else
    const char* term = std::getenv("TERM");
    return term && StringView{ term } != "dumb";
#endif
}

const char* GetColorForLevel(se::ELogLevel level)
{
    switch (level)
    {
    case se::ELogLevel::Debug: return LogColors::COLOR_DEBUG;
    case se::ELogLevel::Info: return LogColors::COLOR_INFO;
    case se::ELogLevel::Warning: return LogColors::COLOR_WARNING;
    case se::ELogLevel::Error: return LogColors::COLOR_ERROR;
    case se::ELogLevel::Fatal: return LogColors::COLOR_FATAL;
    default: return "";
    }
}
} // namespace

namespace se
{
ConsoleBackend::ConsoleBackend(ELogColorMode color_mode)
    : use_color(ResolveUseColor(color_mode, color_mode == ELogColorMode::Auto && DetectColorSupport()))
{
}

bool ConsoleBackend::ResolveUseColor(ELogColorMode color_mode, bool terminal_supports_color)
{
    switch (color_mode)
    {
    case ELogColorMode::Always: return true;
    case ELogColorMode::Never:  return false;
    case ELogColorMode::Auto:   return terminal_supports_color;
    default:                    return false;
    }
}

void ConsoleBackend::WriteLog(const LogEntry& entry)
{
    const char* color = use_color ? GetColorForLevel(entry.level) : "";
    const char* reset = use_color ? LogColors::COLOR_RESET : "";

    std::println(
        "{}{:<7} [{}:{}] {}{}",
        color, entry.GetLevelString(), entry.GetPrettyFileName(), entry.location.line(), entry.formatted_message, reset
    );
}

void ConsoleBackend::Flush()
{
    std::flush(std::cout);
}
} // namespace se
