#include "../UnitTestEnvironment.h"
#include "gtest/gtest.h"

#include "SimpleEngine/Core/Config/Config.h"
#include "SimpleEngine/Core/Container/Array.h"
#include "SimpleEngine/Core/Container/String.h"
#include "SimpleEngine/Core/Reflection/ReflectMacros.h"

#include <filesystem>
#include <fstream>
#include <sstream>


using namespace se;

namespace config_test
{
struct WindowSettings
{
    u32 width = 1280;
    u32 height = 720;
    String title = "SimpleEngine";

    bool operator==(const WindowSettings&) const = default;
};

struct ScanSettings
{
    Array<String> schemes = { "Default" };
};

struct InnerSettings
{
    u32 x = 1;
    u32 y = 2;
};

/** 중첩 구조체(하위 테이블)를 가진 설정 */
struct NestedSettings
{
    InnerSettings inner;
    u32 level = 5;
};
} // namespace config_test

SE_DECLARE_REFLECTION(config_test::WindowSettings)
SE_DECLARE_REFLECTION(config_test::ScanSettings)
SE_DECLARE_REFLECTION(config_test::InnerSettings)
SE_DECLARE_REFLECTION(config_test::NestedSettings)

SE_REFLECT_BEGIN(config_test::WindowSettings, se::ConfigSection<se::EngineConfig>("window"))
    SE_FIELD(width)
    SE_FIELD(height)
    SE_FIELD(title)
SE_REFLECT_END()

SE_REFLECT_BEGIN(config_test::ScanSettings, se::ConfigSection<se::EngineConfig>("scan"))
    SE_FIELD(schemes)
SE_REFLECT_END()

SE_REFLECT_BEGIN(config_test::InnerSettings)
    SE_FIELD(x)
    SE_FIELD(y)
SE_REFLECT_END()

SE_REFLECT_BEGIN(config_test::NestedSettings, se::ConfigSection<se::EngineConfig>("nested"))
    SE_FIELD(inner)
    SE_FIELD(level)
SE_REFLECT_END()


namespace
{
namespace stdfs = std::filesystem;

class ConfigTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        root = stdfs::temp_directory_path() / "se_config_test";
        stdfs::remove_all(root);
        stdfs::create_directories(root / "engine");
        stdfs::create_directories(root / "project");
        // 개인 폴더는 일부러 만들지 않습니다. Save가 만들어야 합니다.
    }

    void TearDown() override
    {
        stdfs::remove_all(root);
    }

    static Path ToPath(const stdfs::path& path)
    {
        return Path{ path.generic_string().c_str() };
    }

    Config MakeConfig() const
    {
        return Config{ ToPath(root / "engine"), ToPath(root / "project"), ToPath(root / "user") };
    }

    void Write(const char* layer, const char* content) const
    {
        stdfs::create_directories(root / layer);
        std::ofstream{ root / layer / "Engine.toml" } << content;
    }

    toml::table ReadUser() const
    {
        return toml::parse_file((root / "user" / "Engine.toml").string()).table();
    }

    std::string ReadUserText() const
    {
        std::ostringstream oss;
        oss << std::ifstream{ root / "user" / "Engine.toml" }.rdbuf();
        return oss.str();
    }

    stdfs::path root;
};
} // namespace


TEST_F(ConfigTest, NoFilesReturnsDefaults)
{
    const auto window = MakeConfig().Get<config_test::WindowSettings>();
    EXPECT_EQ(window, config_test::WindowSettings{});
}

TEST_F(ConfigTest, HigherLayerWinsPerKey)
{
    Write("engine", "[window]\nwidth = 800\nheight = 600\ntitle = 'Engine'\n");
    Write("project", "[window]\nwidth = 1600\ntitle = 'Game'\n");
    Write("user", "[window]\nwidth = 1920\n");

    const auto window = MakeConfig().Get<config_test::WindowSettings>();
    EXPECT_EQ(window.width, 1920u);        // 개인
    EXPECT_EQ(window.title, "Game");       // 프로젝트
    EXPECT_EQ(window.height, 600u);        // 엔진
}

TEST_F(ConfigTest, ArraysAreReplacedNotMerged)
{
    Write("engine", "[scan]\nschemes = ['A', 'B']\n");
    Write("project", "[scan]\nschemes = ['C']\n");

    const auto scan = MakeConfig().Get<config_test::ScanSettings>();
    ASSERT_EQ(scan.schemes.Len(), 1u);
    EXPECT_EQ(scan.schemes[0], "C");
}

TEST_F(ConfigTest, SaveWritesOnlyKeysDifferentFromLowerLayers)
{
    Write("project", "[window]\nwidth = 1600\n");

    Config config = MakeConfig();
    auto window = config.Get<config_test::WindowSettings>();
    window.height = 900; // 코드 기본값(720)과 다릅니다. width(1600)는 프로젝트 레이어와 같습니다.
    ASSERT_TRUE(config.Save(window));

    const toml::table saved = ReadUser();
    EXPECT_EQ(saved["window"]["height"].value<int>(), 900);
    EXPECT_FALSE(saved["window"].as_table()->contains("width"));
    EXPECT_FALSE(saved["window"].as_table()->contains("title"));
}

TEST_F(ConfigTest, SavedValueIsVisibleToGet)
{
    Config config = MakeConfig();
    auto window = config.Get<config_test::WindowSettings>();
    window.width = 2560;
    ASSERT_TRUE(config.Save(window));

    EXPECT_EQ(config.Get<config_test::WindowSettings>().width, 2560u);
    EXPECT_EQ(MakeConfig().Get<config_test::WindowSettings>().width, 2560u); // 새 인스턴스도 디스크에서 읽습니다.
}

TEST_F(ConfigTest, SavingBackToLowerLayerValueRemovesSection)
{
    Write("project", "[window]\nwidth = 1600\n");
    Write("user", "[window]\nwidth = 1920\n");

    Config config = MakeConfig();
    auto window = config.Get<config_test::WindowSettings>();
    window.width = 1600; // 아래 레이어와 같아집니다.
    ASSERT_TRUE(config.Save(window));

    EXPECT_FALSE(stdfs::exists(root / "user" / "Engine.toml")); // 개인 파일에 남은 내용이 없어 파일이 지워집니다.
}

TEST_F(ConfigTest, SaveKeepsOtherSections)
{
    Write("user", "[vfs]\nCache = 'Saved/Cache'\n");

    Config config = MakeConfig();
    auto window = config.Get<config_test::WindowSettings>();
    window.width = 1000;
    ASSERT_TRUE(config.Save(window));

    const toml::table saved = ReadUser();
    EXPECT_EQ(saved["vfs"]["Cache"].value<std::string>(), "Saved/Cache");
    EXPECT_EQ(saved["window"]["width"].value<int>(), 1000);
}

TEST_F(ConfigTest, SaveRereadsDiskSoExternalEditsSurvive)
{
    Write("user", "[a]\nx = 1\n");
    Config config = MakeConfig();
    auto window = config.Get<config_test::WindowSettings>(); // 개인 파일을 캐시에 읽어 둡니다.

    Write("user", "[b]\ny = 2\n"); // 밖에서 파일을 바꿉니다.

    window.width = 1000;
    ASSERT_TRUE(config.Save(window));

    const toml::table saved = ReadUser();
    EXPECT_TRUE(saved.contains("b"));
    EXPECT_FALSE(saved.contains("a"));
}

TEST_F(ConfigTest, UnparsableLayerIsSkippedAndUserFileIsNotOverwritten)
{
    Write("project", "[window]\nwidth = 1600\n");
    Write("user", "[window\nwidth = ");  // 깨진 TOML

    Config config = MakeConfig();
    auto window = config.Get<config_test::WindowSettings>();
    EXPECT_EQ(window.width, 1600u);           // 깨진 레이어만 건너뜁니다.

    window.width = 1000;
    EXPECT_FALSE(config.Save(window));
    EXPECT_EQ(ReadUserText(), "[window\nwidth = ");
}

TEST_F(ConfigTest, ReloadPicksUpExternalChanges)
{
    Write("project", "[window]\nwidth = 1600\n");
    Config config = MakeConfig();
    EXPECT_EQ(config.Get<config_test::WindowSettings>().width, 1600u);

    Write("project", "[window]\nwidth = 1700\n");
    EXPECT_EQ(config.Get<config_test::WindowSettings>().width, 1600u); // 캐시를 씁니다.

    config.Reload();
    EXPECT_EQ(config.Get<config_test::WindowSettings>().width, 1700u);
}

TEST_F(ConfigTest, NestedTablesMergeRecursivelyAcrossLayers)
{
    Write("engine", "[nested.inner]\ny = 20\n");
    Write("user", "[nested.inner]\nx = 10\n");

    const auto nested = MakeConfig().Get<config_test::NestedSettings>();
    EXPECT_EQ(nested.inner.x, 10u); // 개인 레이어
    EXPECT_EQ(nested.inner.y, 20u); // 엔진 레이어: 같은 하위 테이블의 다른 키가 살아 있어야 합니다.
    EXPECT_EQ(nested.level, 5u);    // 코드 기본값
}

TEST_F(ConfigTest, NestedSaveWritesOnlyChangedSubKey)
{
    Config config = MakeConfig();
    auto nested = config.Get<config_test::NestedSettings>();
    nested.inner.x = 3;
    ASSERT_TRUE(config.Save(nested));

    const toml::table saved = ReadUser();
    EXPECT_EQ(saved["nested"]["inner"]["x"].value<int>(), 3);
    EXPECT_FALSE(saved["nested"]["inner"].as_table()->contains("y"));
    EXPECT_FALSE(saved["nested"].as_table()->contains("level"));
}

TEST_F(ConfigTest, NestedRevertRemovesEmptyTablesAndSection)
{
    Write("user", "[vfs]\nCache = 'c'\n\n[nested.inner]\nx = 3\n");

    Config config = MakeConfig();
    auto nested = config.Get<config_test::NestedSettings>();
    ASSERT_EQ(nested.inner.x, 3u);
    nested.inner.x = 1; // 코드 기본값으로 되돌립니다.
    ASSERT_TRUE(config.Save(nested));

    const toml::table saved = ReadUser();
    EXPECT_FALSE(saved.contains("nested")); // 빈 inner 테이블과 nested 섹션이 모두 사라집니다.
    EXPECT_TRUE(saved.contains("vfs"));     // 다른 섹션은 그대로입니다.
}

TEST_F(ConfigTest, EmptyUserFileIsDeleted)
{
    Write("user", "[nested.inner]\nx = 3\n");

    Config config = MakeConfig();
    auto nested = config.Get<config_test::NestedSettings>();
    nested.inner.x = 1;
    ASSERT_TRUE(config.Save(nested));

    EXPECT_FALSE(stdfs::exists(root / "user" / "Engine.toml"));
    EXPECT_EQ(config.Get<config_test::NestedSettings>().inner.x, 1u); // 캐시에도 반영됩니다.
}

TEST_F(ConfigTest, SavingDefaultsWithoutUserFileCreatesNothing)
{
    Config config = MakeConfig();
    ASSERT_TRUE(config.Save(config.Get<config_test::NestedSettings>()));

    EXPECT_FALSE(stdfs::exists(root / "user" / "Engine.toml"));
}
