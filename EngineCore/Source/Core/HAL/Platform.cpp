#include "SimpleEngine/Core/HAL/Platform.h"
#include "SimpleEngine/Core/FileSystem/FileSystem.h"
#include "SimpleEngine/Utility/Debug.h"

#include "SDL3/SDL.h"


namespace se
{
Path Platform::GetExecutableDirectory()
{
    return { SDL_GetBasePath() };
}

Optional<Path> Platform::ResolveProjectRoot(const Path& project_file)
{
    if constexpr (SE_BUILD_RELEASE)
    {
        return GetExecutableDirectory();
    }
    else
    {
        if (!project_file.IsFile())
        {
            return NullOpt;
        }
        return fs::Absolute(project_file).Parent();
    }
}
} // namespace se
