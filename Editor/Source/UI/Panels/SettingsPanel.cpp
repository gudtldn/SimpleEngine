#include "UI/Panels/SettingsPanel.h"
#include "SimpleEditor/UI/PropertyDrawer/PropertyDrawer.h"

#include "SimpleEngine/App/Application.h"
#include "SimpleEngine/Core/Config/Config.h"
#include "SimpleEngine/Core/Engine/Engine.h"
#include "SimpleEngine/Core/Logging/Logging.h"
#include "SimpleEngine/Core/Reflection/TypeRegistry.h"

#include "imgui.h"


namespace se::editor
{
SettingsPanel::SettingsPanel()
{
    is_visible = false;  // 기본적으로 숨김 상태로 시작
}

const char* SettingsPanel::GetName() const
{
    return "Settings";
}

ImGuiWindowFlags SettingsPanel::GetWindowFlags() const
{
    return ImGuiWindowFlags_MenuBar;
}

void SettingsPanel::DrawContent()
{
    if (needs_reload)
    {
        LoadSettings();
        needs_reload = false;
    }

    // 메뉴 바
    if (ImGui::BeginMenuBar())
    {
        if (ImGui::MenuItem("Save"))
        {
            SaveSettings();
        }
        if (ImGui::MenuItem("Reload"))
        {
            needs_reload = true;
        }
        ImGui::EndMenuBar();
    }

    // 2열 레이아웃: 카테고리 목록 | 설정 편집기
    if (ImGui::BeginTable("SettingsLayout", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV))
    {
        ImGui::TableSetupColumn("Categories", ImGuiTableColumnFlags_WidthFixed, 150.0f);
        ImGui::TableSetupColumn("Editor", ImGuiTableColumnFlags_WidthStretch);

        // 좌측: 카테고리 목록
        ImGui::TableNextColumn();
        ImGui::BeginChild("CategoryList");
        {
            struct CategoryEntry
            {
                ECategory value;
                const char* name;
            };

            static constexpr CategoryEntry CATEGORY_ENTRIES[] = {
                { .value = ECategory::Window, .name = "Window" },
                { .value = ECategory::UI, .name = "UI" },
                { .value = ECategory::Console, .name = "Console" },
                { .value = ECategory::Performance, .name = "Performance" },
                { .value = ECategory::Graphics, .name = "Graphics" },
            };

            for (const auto& [value, name] : CATEGORY_ENTRIES)
            {
                const bool is_selected = (current_category == value);
                if (ImGui::Selectable(name, is_selected))
                {
                    current_category = value;
                }
            }
        }
        ImGui::EndChild();

        // 우측: 설정 편집기
        ImGui::TableNextColumn();
        ImGui::BeginChild("SettingsEditor");
        {
            switch (current_category)
            {
            case ECategory::Window:
            {
                needs_save |= DrawSettings("Window", TypeId::Of<WindowSettings>(), &window_settings);
                ImGui::TextDisabled("(Window settings apply on next launch)");
                break;
            }
            case ECategory::UI:
            {
                needs_save |= DrawSettings("Editor UI", TypeId::Of<EditorUISettings>(), &ui_settings);
                ImGui::TextDisabled("(Font and theme changes apply on next launch)");
                break;
            }
            case ECategory::Console:
            {
                needs_save |= DrawSettings("Console", TypeId::Of<ConsoleSettings>(), &console_settings);
                break;
            }
            case ECategory::Performance:
            {
                needs_save |= DrawSettings("Performance", TypeId::Of<PerformanceSettings>(), &performance_settings);
                ImGui::TextDisabled("Target FPS applies immediately on save.");
                ImGui::TextDisabled("Busy wait ratio affects frame timing precision vs CPU usage.");
                break;
            }
            case ECategory::Graphics:
            {
                needs_save |= DrawSettings("Graphics", TypeId::Of<GraphicsSettings>(), &graphics_settings);
                ImGui::TextDisabled("(Present mode applies on next launch)");
                break;
            }
            default:
                SE_UNREACHABLE();
            }
        }
        ImGui::EndChild();

        ImGui::EndTable();
    }

    // 하단 저장 안내
    if (needs_save)
    {
        ImGui::Separator();
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "Unsaved changes. Click Save or Ctrl+S to apply.");
    }
}

void SettingsPanel::LoadSettings()
{
    // 모든 레이어를 병합한 값을 읽습니다.
    Config& config = Engine::GetConfig();
    window_settings = config.Get<WindowSettings>();
    performance_settings = config.Get<PerformanceSettings>();
    graphics_settings = config.Get<GraphicsSettings>();
    ui_settings = config.Get<EditorUISettings>();
    console_settings = config.Get<ConsoleSettings>();

    needs_save = false;
}

void SettingsPanel::SaveSettings()
{
    // 유저 레이어에 기본값과 다른 값만 저장합니다.
    Config& config = Engine::GetConfig();
    bool saved = true;
    saved &= config.Save(window_settings);
    saved &= config.Save(performance_settings);
    saved &= config.Save(graphics_settings);
    saved &= config.Save(ui_settings);
    saved &= config.Save(console_settings);

    if (!saved)
    {
        ConsoleLog(ELogLevel::Error, "Failed to save some settings.");
    }
    else
    {
        ConsoleLog(ELogLevel::Info, "Settings saved.");
        needs_save = false;

        // 즉시 적용 가능한 설정 반영
        Application::SetTargetFps(performance_settings.target_fps);
        Application::SetBusyWaitRatio(performance_settings.busy_wait_ratio);
    }
}

bool SettingsPanel::DrawSettings(const char* label, TypeId type_id, void* settings_ptr)
{
    ImGui::SeparatorText(label);

    const TypeInfo& settings = TypeRegistry::Get().FindChecked(type_id);
    return DrawerRegistry::Get().DrawProperties(settings, settings_ptr);
}
} // namespace se::editor
