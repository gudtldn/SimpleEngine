#include "gtest/gtest.h"

#include "SimpleEditor/UI/ConsoleSettings.h"
#include "SimpleEngine/Core/Serialization/Serializer.h"
#include "SimpleEngine/Core/Serialization/TomlArchive.h"

#include <string>

using namespace se;

// Editor DLL이 정적 초기화에서 등록한 설정 구조체를 Editor DLL 밖(이 실행 파일)에서도 직렬화할 수 있는지 확인

TEST(EditorSettingsTest, ConsoleSettingsSerializesFromAnotherModule)
{
    // Editor DLL이 등록한 타입을 이 실행 파일에서 EnsureRegistered하고 Plan을 만들어 씀
    const editor::ConsoleSettings settings{ .auto_scroll = false, .show_timestamp = true, .max_log_lines = 500 };

    toml::table table;
    TomlWriter writer(table);
    ASSERT_TRUE(serde::Serialize(writer, settings).HasValue());

    EXPECT_EQ(table["auto_scroll"].value_exact<bool>(), false);
    EXPECT_EQ(table["show_timestamp"].value_exact<bool>(), true);
    EXPECT_EQ(table["show_thread_name"].value_exact<bool>(), false);
    EXPECT_EQ(table["show_location"].value_exact<bool>(), true);
    EXPECT_EQ(table["max_log_lines"].value_exact<i64>(), 500);
}
