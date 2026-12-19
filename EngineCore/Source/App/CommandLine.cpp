#include "SimpleEngine/App/CommandLine.h"
#include "SimpleEngine/Core/HAL/PlatformTypes.h"


namespace se
{
Optional<String> FindArg(int argc, char* argv[], StringView name)
{
    for (int i = 1; i < argc; ++i)
    {
        const StringView arg = argv[i];

        // "name 값" 형태
        if (arg == name)
        {
            if (i + 1 < argc && argv[i + 1][0] != '\0')
            {
                return String(argv[i + 1]);
            }
            return NullOpt;
        }

        // "name=값" 형태
        if (arg.StartsWith(name) && arg.ByteLen() > name.ByteLen() + 1 && arg.Data()[name.ByteLen()] == '=')
        {
            return String(arg.Substr(name.ByteLen() + 1));
        }
    }
    return NullOpt;
}

Optional<Path> FindProjectFileArg(int argc, char* argv[])
{
    if constexpr (SE_BUILD_RELEASE)
    {
        return NullOpt;
    }
    else
    {
        constexpr const char* PROJECT_ARG_NAME = "--project";

        Optional<String> value = FindArg(argc, argv, PROJECT_ARG_NAME);
        if (!value.HasValue())
        {
            return NullOpt;
        }
        return Path(*value);
    }
}
} // namespace se
