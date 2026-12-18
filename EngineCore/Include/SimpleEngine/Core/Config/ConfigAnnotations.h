#pragma once

#include "SimpleEngine/Core/Container/FixedString.h"
#include "SimpleEngine/Core/Container/StringView.h"


namespace se
{
/**
 * 설정 구조체가 어느 파일의 어느 섹션에 있는지를 담은 어노테이션 값
 */
struct ConfigSectionAnnotation
{
    /** 파일 이름 */
    StringView file;

    /** 파일 안 최상위 테이블 이름 */
    StringView section;
};

/**
 * 설정 파일 하나를 가리키는 태그
 */
template <FixedString Name>
struct ConfigFileTag
{
    /** 확장자 없는 파일 이름(예: "Engine") */
    static constexpr StringView FILE_NAME = Name;
};

/**
 * 설정 위치를 적는 어노테이션
 * @tparam FileTag ConfigFileTag<"이름">으로 만든 파일 태그 타입
 */
template <typename FileTag>
[[nodiscard]] consteval ConfigSectionAnnotation ConfigSection(StringView section)
{
    return {
        .file = FileTag::FILE_NAME,
        .section = section,
    };
}

/** Engine.toml 파일 태그 */
using EngineConfig = ConfigFileTag<"Engine">;

/** Editor.toml 파일 태그 */
using EditorConfig = ConfigFileTag<"Editor">;
} // namespace se
