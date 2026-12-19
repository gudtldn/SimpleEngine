#pragma once

#include "SimpleEngine/Core/Container/Optional.h"
#include "SimpleEngine/Core/Container/String.h"
#include "SimpleEngine/Core/Container/StringView.h"
#include "SimpleEngine/Core/Types/Path.h"


namespace se
{
/**
 * 명령줄 인자에서 "name 값" 또는 "name=값" 형태의 인자를 찾습니다.
 *
 * @param argc main의 argc
 * @param argv main의 argv
 * @param name 찾을 인자 이름 (예: "--project")
 * @return 인자의 값. 인자가 없거나 값이 비어 있으면 값이 없습니다.
 */
[[nodiscard]] SE_CORE_API Optional<String> FindArg(int argc, char* argv[], StringView name);

/**
 * 명령줄에서 프로젝트 파일(.seproject) 경로를 찾습니다. (--project)
 *
 * 출시 빌드(SE_BUILD_RELEASE)에서는 프로젝트 파일 없이 실행 파일 디렉토리가 루트이므로
 * 명령줄을 읽지 않고 값이 없는 Optional을 반환합니다.
 *
 * @return 프로젝트 파일 경로. --project가 없거나 출시 빌드이면 값이 없습니다.
 */
[[nodiscard]] SE_CORE_API Optional<Path> FindProjectFileArg(int argc, char* argv[]);
} // namespace se
