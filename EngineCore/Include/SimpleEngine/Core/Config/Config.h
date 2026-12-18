#pragma once

#include "SimpleEngine/Core/Config/ConfigAnnotations.h"
#include "SimpleEngine/Core/Config/ConfigLayer.h"
#include "SimpleEngine/Core/Container/FixedArray.h"
#include "SimpleEngine/Core/Container/HashMap.h"
#include "SimpleEngine/Core/Container/String.h"
#include "SimpleEngine/Core/Container/StringView.h"
#include "SimpleEngine/Core/Reflection/Registrar.h"
#include "SimpleEngine/Core/Reflection/TypeInfo.h"
#include "SimpleEngine/Core/Serialization/SerializePlanRegistry.h"
#include "SimpleEngine/Core/Serialization/TomlArchive.h"
#include "SimpleEngine/Core/Types/Path.h"
#include "SimpleEngine/Utility/Debug.h"

#include <concepts>
#include <utility>


namespace se
{
/**
 * 레이어(엔진, 프로젝트, 개인)으로 쌓은 설정을 읽고 저장합니다.
 * @note 스레드 안전하지 않습니다.
 */
class SE_CORE_API Config
{
public:
    /**
     * @param engine_dir 엔진 설정 폴더 경로. 비어 있으면 그 레이어는 건너뜁니다.
     * @param project_dir 프로젝트 설정 폴더 경로. 비어 있으면 그 레이어는 건너뜁니다.
     * @param user_dir 개인 설정 폴더 경로. 비어 있으면 그 레이어는 건너뛰고 Save는 실패합니다.
     */
    Config(Path engine_dir, Path project_dir, Path user_dir);

public:
    /**
     * 모든 레이어를 병합한 값으로 T를 읽습니다.
     * 섹션이나 필드가 없으면 구조체 기본값이 유지되고, 읽기에 실패하면 오류 로그를 남기고 기본 생성된 T를 돌려줍니다.
     * @tparam T ConfigSection 어노테이션이 붙은 리플렉션 구조체. 기본 생성할 수 있어야 합니다.
     */
    template <typename T>
        requires std::default_initializable<T>
    [[nodiscard]] T Get() const;

    /**
     * settings를 개인 레이어에 저장합니다.
     * 저장 직전에 해당 파일을 디스크에서 다시 읽고, 코드 기본값 위에 아래 레이어(엔진+프로젝트)를 병합한 값과 다른 키만 씁니다.
     * 같으면 키를 지우고, 섹션이 비면 섹션을 지웁니다. 개인 파일이 완전히 비면 파일을 지웁니다. 다른 섹션은 그대로 둡니다.
     * @return 파일에 썼으면 true. 개인 파일이 파싱 실패 상태이거나 쓰기에 실패하면 false
     */
    template <typename T>
        requires std::default_initializable<T>
    [[nodiscard]] bool Save(const T& settings);

    /** 모든 레이어 파일을 디스크에서 다시 읽어 바로 재병합합니다. */
    void Reload();

private:
    static constexpr usize LAYER_COUNT = std::to_underlying(EConfigLayer::Count);

    struct LayerData
    {
        toml::table table;

        /** 파일이 있는데 파싱에 실패한 경우. 이 레이어는 빈 레이어로 취급합니다. */
        bool parse_failed = false;
    };

    /** 각 레이어별 파일 목록. 인덱스는 EConfigLayer 값입니다. */
    struct FileData
    {
        FixedArray<LayerData, LAYER_COUNT> layers;
    };

private:
    template <typename T>
    [[nodiscard]] static const ConfigSectionAnnotation& SectionOf();

    [[nodiscard]] bool ReadSection(const ConfigSectionAnnotation& annotation, const SerializePlan& plan, void* out_value) const;
    [[nodiscard]] bool SaveSection(const ConfigSectionAnnotation& annotation, const SerializePlan& plan, const void* value, const void* default_value);

    [[nodiscard]] const Path& DirOf(EConfigLayer layer) const;
    [[nodiscard]] Path PathOf(EConfigLayer layer, StringView file) const;

    /** 파일 하나를 읽습니다. 없으면 빈 레이어이고, 파싱에 실패하면 오류를 남기고 parse_failed로 표시합니다. */
    [[nodiscard]] static LayerData LoadLayer(const Path& path);

    /** file의 모든 레이어를 캐시에서 찾고, 없으면 디스크에서 읽습니다. */
    [[nodiscard]] FileData& LoadFile(StringView file) const;

    /** 아래에서부터 layer_count개 레이어의 section을 키 단위로 병합합니다. */
    [[nodiscard]] static toml::table MergeSection(const FileData& data, StringView section, usize layer_count);

    /** 임시 파일에 쓴 뒤 이름을 바꿔서 저장합니다. 폴더가 없으면 만듭니다. */
    [[nodiscard]] static bool WriteLayerFile(const Path& path, const toml::table& table);

private:
    Path engine_dir;
    Path project_dir;
    Path user_dir;

    /** 파일 이름 -> 모든 레이어 */
    mutable HashMap<String, FileData> files;
};


template <typename T>
const ConfigSectionAnnotation& Config::SectionOf()
{
    const TypeInfo& info = EnsureRegistered<T>();
    const auto annotation = info.annotations.Find<ConfigSectionAnnotation>();
    SE_ASSERT(annotation.HasValue(), "Config: the type has no ConfigSection annotation.");
    return *annotation;
}

template <typename T>
    requires std::default_initializable<T>
T Config::Get() const
{
    // 읽다가 실패하면 내용을 보장할 수 없으므로 새 객체에 읽고, 성공했을 때만 반환
    T loaded{};
    if (!ReadSection(SectionOf<T>(), SerializePlanOf<T>(), &loaded))
    {
        return T{};
    }
    return loaded;
}

template <typename T>
    requires std::default_initializable<T>
bool Config::Save(const T& settings)
{
    const T defaults{};
    return SaveSection(SectionOf<T>(), SerializePlanOf<T>(), &settings, &defaults);
}
} // namespace se
