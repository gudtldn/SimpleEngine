#include "SimpleEngine/Core/Config/Config.h"

#include "SimpleEngine/Core/FileSystem/FileSystem.h"
#include "SimpleEngine/Core/Logging/Logging.h"
#include "SimpleEngine/Core/Serialization/Serializer.h"
#include "SimpleEngine/Utility/Common.h"

#include <algorithm>
#include <sstream>


namespace se
{
// NOLINTBEGIN(*-no-recursion)
namespace
{
constexpr usize USER_INDEX = std::to_underlying(EConfigLayer::User);

/** node를 dst의 key로 복사합니다. 이미 있으면 바꿉니다. */
void CopyNode(toml::table& dst, std::string_view key, const toml::node& node)
{
    node.visit([&](const auto& concrete)
    {
        dst.insert_or_assign(key, concrete);
    });
}

/**
 * src를 dst에 키 단위로 병합합니다.
 * 양쪽이 모두 테이블이면 재귀하고, 그 밖에는(배열 포함) src 값으로 통째 교체합니다.
 */
void MergeTable(toml::table& dst, const toml::table& src)
{
    for (const auto& [key, node] : src)
    {
        if (const toml::table* src_child = node.as_table())
        {
            toml::node* dst_node = dst.get(key.str());
            if (dst_node && dst_node->is_table())
            {
                MergeTable(*dst_node->as_table(), *src_child);
                continue;
            }
        }
        CopyNode(dst, key.str(), node);
    }
}

/** 두 노드가 같은 값인지 봅니다. 정수와 실수는 숫자로 비교합니다. 날짜/시간 값은 지원하지 않아 다르다고 봅니다. */
bool NodeEquals(const toml::node& a, const toml::node& b)
{
    if (const toml::table* ta = a.as_table())
    {
        const toml::table* tb = b.as_table();
        if (!tb || ta->size() != tb->size())
        {
            return false;
        }
        return std::ranges::all_of(*ta, [tb](const auto& entry)
        {
            const auto& [key, node] = entry;
            const toml::node* other = tb->get(key.str());
            return other && NodeEquals(node, *other);
        });
    }

    if (const toml::array* aa = a.as_array())
    {
        const toml::array* ab = b.as_array();
        if (!ab || aa->size() != ab->size())
        {
            return false;
        }
        for (usize i = 0; i < aa->size(); ++i)
        {
            if (!NodeEquals(*aa->get(i), *ab->get(i)))
            {
                return false;
            }
        }
        return true;
    }

    if (const auto* sa = a.as_string())
    {
        const auto* sb = b.as_string();
        return sb && sa->get() == sb->get();
    }

    if (const auto* ba = a.as_boolean())
    {
        const auto* bb = b.as_boolean();
        return bb && ba->get() == bb->get();
    }

    if (a.is_integer() && b.is_integer())
    {
        return a.as_integer()->get() == b.as_integer()->get();
    }

    if ((a.is_integer() || a.is_floating_point()) && (b.is_integer() || b.is_floating_point()))
    {
        // floating 값에 대해 오차가 계속 생기는 경우, 여기에 허용오차를 추가
        return a.value<double>().value() == b.value<double>().value();
    }

    return false;
}

/** value에서 base와 다른 키만 out에 담습니다. 테이블은 재귀합니다. */
void DiffTable(const toml::table& value, const toml::table& base, toml::table& out)
{
    for (const auto& [key, node] : value)
    {
        const toml::node* base_node = base.get(key.str());
        if (base_node && node.is_table() && base_node->is_table())
        {
            toml::table child;
            DiffTable(*node.as_table(), *base_node->as_table(), child);
            if (!child.empty())
            {
                out.insert_or_assign(key.str(), std::move(child));
            }
            continue;
        }

        if (!base_node || !NodeEquals(node, *base_node))
        {
            CopyNode(out, key.str(), node);
        }
    }
}
} // namespace
// NOLINTEND(*-no-recursion)

Config::Config(Path engine_dir, Path project_dir, Path user_dir)
    : engine_dir(std::move(engine_dir))
    , project_dir(std::move(project_dir))
    , user_dir(std::move(user_dir))
{
}

void Config::Reload()
{
    files.Clear();
}

const Path& Config::DirOf(EConfigLayer layer) const
{
    switch (layer)
    {
    case EConfigLayer::Engine:  return engine_dir;
    case EConfigLayer::Project: return project_dir;
    case EConfigLayer::User:    return user_dir;
    default:                    SE_UNREACHABLE();
    }
}

Path Config::PathOf(EConfigLayer layer, StringView file) const
{
    const Path& dir = DirOf(layer);
    if (dir.IsEmpty())
    {
        return {};
    }
    return dir / Path{ String::Format("{}.toml", file) };
}

Config::LayerData Config::LoadLayer(const Path& path)
{
    LayerData layer;
    if (path.IsEmpty() || !fs::Exists(path))
    {
        return layer; // 파일이 없는 경우 빈 레이어로 사용
    }

    toml::parse_result result = toml::parse_file(path.CStr());
    if (result.failed())
    {
        ConsoleLog(
            ELogLevel::Error,
            "Config: Failed to parse '{}'. This layer is skipped. {}",
            path, result.error().description()
        );
        layer.parse_failed = true;
        return layer;
    }

    layer.table = std::move(result).table();
    return layer;
}

Config::FileData& Config::LoadFile(StringView file) const
{
    const String key{ file };
    if (const auto found = files.Find(key))
    {
        return found.Value();
    }

    FileData data;
    data.layers[std::to_underlying(EConfigLayer::Engine)] = LoadLayer(PathOf(EConfigLayer::Engine, file));
    data.layers[std::to_underlying(EConfigLayer::Project)] = LoadLayer(PathOf(EConfigLayer::Project, file));
    data.layers[std::to_underlying(EConfigLayer::User)] = LoadLayer(PathOf(EConfigLayer::User, file));
    return files.Insert(key, std::move(data));
}

toml::table Config::MergeSection(const FileData& data, StringView section, usize layer_count)
{
    toml::table merged;
    for (usize i = 0; i < layer_count; ++i)
    {
        const toml::node* node = data.layers[i].table.get(section);
        if (node && node->is_table())
        {
            MergeTable(merged, *node->as_table());
        }
    }
    return merged;
}

bool Config::ReadSection(const ConfigSectionAnnotation& annotation, const SerializePlan& plan, void* out_value) const
{
    const FileData& data = LoadFile(annotation.file);
    const toml::table merged = MergeSection(data, annotation.section, enum_utility::Count<EConfigLayer>());
    if (merged.empty())
    {
        return true; // 어느 레이어에도 값이 없으면 기본값 그대로 사용
    }

    TomlReader reader(merged);
    const auto result = serde::Deserialize(reader, plan, out_value);

    // 필드 이름을 바꿨거나 오타 낸 키에 대해 경고
    for (const String& warning : reader.GetWarnings())
    {
        ConsoleLog(ELogLevel::Warning, "Config: Section '{}': {}", annotation.section, warning);
    }

    if (result.HasError())
    {
        ConsoleLog(
            ELogLevel::Error,
            "Config: Failed to read section '{}' at '{}', using default values. {}",
            annotation.section, result.Error().path, result.Error().message
        );
        return false;
    }
    return true;
}

bool Config::SaveSection(const ConfigSectionAnnotation& annotation, const SerializePlan& plan, const void* value, const void* default_value)
{
    const Path user_path = PathOf(EConfigLayer::User, annotation.file);
    if (user_path.IsEmpty())
    {
        ConsoleLog(ELogLevel::Error, "Config::Save: The user layer folder is not set.");
        return false;
    }

    // 1. 밖에서 고친 값이 저장 때 되돌려지지 않게, 이 파일의 모든 레이어를 디스크에서 다시 불러옵니다.
    files.Remove(String{ annotation.file });
    FileData& data = LoadFile(annotation.file);
    LayerData& user_layer = data.layers[USER_INDEX];
    if (user_layer.parse_failed)
    {
        ConsoleLog(
            ELogLevel::Error,
            "Config::Save: '{}' failed to parse, so it is not overwritten.", user_path
        );
        return false;
    }

    // 2. 새 테이블에 직렬화
    //    실패해도 기존 내용은 그대로임을 보장합니다.
    toml::table fresh;
    TomlWriter writer(fresh);
    if (const auto result = serde::Serialize(writer, plan, value); result.HasError())
    {
        ConsoleLog(
            ELogLevel::Error,
            "Config::Save: Failed to write section '{}' at '{}'. {}",
            annotation.section, result.Error().path, result.Error().message
        );
        return false;
    }

    // 3. 코드 기본값 위에 유저 레이어 아래(엔진+프로젝트)를 병합한 값과 다른 키만 남깁니다.
    toml::table base;
    TomlWriter default_writer(base);
    if (const auto result = serde::Serialize(default_writer, plan, default_value); result.HasError())
    {
        ConsoleLog(
            ELogLevel::Error,
            "Config::Save: Failed to write default values of section '{}' at '{}'. {}",
            annotation.section, result.Error().path, result.Error().message
        );
        return false;
    }
    MergeTable(base, MergeSection(data, annotation.section, USER_INDEX));
    toml::table diff;
    DiffTable(fresh, base, diff);

    // 4. 복사본에 적용해서 파일 쓰기가 성공했을 때만 캐시에 반영합니다.
    //    이 섹션 밖의 내용(타입이 없는 섹션 포함)은 건드리지 않습니다.
    //    섹션 안에서 T에 없는 키는 사라집니다.
    toml::table updated{ user_layer.table };
    if (diff.empty())
    {
        updated.erase(annotation.section);
    }
    else
    {
        updated.insert_or_assign(annotation.section, std::move(diff));
    }

    if (updated.empty())
    {
        // 유저 파일에 저장할 내용이 없으면 삭제
        if (fs::Exists(user_path) && !fs::Remove(user_path))
        {
            ConsoleLog(ELogLevel::Error, "Config::Save: Failed to remove empty file: {}", user_path);
            return false;
        }
    }
    else if (!WriteLayerFile(user_path, updated))
    {
        return false;
    }
    user_layer.table = std::move(updated);
    return true;
}

bool Config::WriteLayerFile(const Path& path, const toml::table& table)
{
    if (const auto parent = path.Parent())
    {
        fs::CreateDirectories(parent.Value());
    }

    std::ostringstream oss;
    oss << table;

    const Path temp_path = Path{ path.ToString() + ".tmp" };
    SE_SCOPE_DEFER_NAMED(rollback) {
        fs::Remove(temp_path);
    };

    if (!fs::WriteString(temp_path, oss.view()))
    {
        ConsoleLog(ELogLevel::Error, "Config::Save: Failed to write temp file: {}", temp_path);
        return false;
    }

    if (!fs::Rename(temp_path, path))
    {
        ConsoleLog(ELogLevel::Error, "Config::Save: Failed to rename '{}' -> '{}'", temp_path, path);
        return false;
    }

    rollback.Discard();
    return true;
}
} // namespace se
