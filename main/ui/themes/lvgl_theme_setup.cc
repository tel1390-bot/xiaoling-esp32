#include "lvgl_theme_setup.h"

#include "resource/resource.h"
#include "board.h"
#include "display/display.h"
#include "lvgl_theme.h"
#include "system/settings.h"
#include "ui/theme_mode.h"
#include "ui/utils/emoji/emoji_repository.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cbin_font.h>
#include <esp_log.h>
#include <memory>
#include <vector>

namespace {

#if CONFIG_SPIRAM
#define RESOURCE_TEXT_FONT_FILE "font_puhui_common_16_4.bin"
#else
#define RESOURCE_TEXT_FONT_FILE "font_puhui_common_14_1.bin"
#endif

constexpr char kTag[] = "LvglThemeSetup";

void RegisterLcdThemes() {
    // 三套配色都注册，运行期可切换；晨光作为白天默认，夜幕用于夜间。
    auto light_theme = std::make_unique<LvglTheme>("light");
    light_theme->set_background_color(lv_color_hex(0xF6F2E9));
    light_theme->set_text_color(lv_color_hex(0x2A2F36));
    light_theme->set_chat_background_color(lv_color_hex(0xEFE9DC));
    light_theme->set_user_bubble_color(lv_color_hex(0xD5E8D0));
    light_theme->set_assistant_bubble_color(lv_color_hex(0xFFFDF8));
    light_theme->set_system_bubble_color(lv_color_hex(0xF6F2E9));
    light_theme->set_system_text_color(lv_color_hex(0x6B6153));
    light_theme->set_border_color(lv_color_hex(0xD8CFC0));
    light_theme->set_low_battery_color(lv_color_hex(0xC62828));
    light_theme->set_accent_color(lv_color_hex(0x1565C0));
    light_theme->set_surface_color(lv_color_hex(0xFFFDF8));
    light_theme->set_muted_text_color(lv_color_hex(0x7B7468));

    auto warm_theme = std::make_unique<LvglTheme>("warm");
    warm_theme->set_background_color(lv_color_hex(0xFFF3E0));
    warm_theme->set_text_color(lv_color_hex(0x3E2723));
    warm_theme->set_chat_background_color(lv_color_hex(0xFFE8CC));
    warm_theme->set_user_bubble_color(lv_color_hex(0xFFD59A));
    warm_theme->set_assistant_bubble_color(lv_color_hex(0xFFFBF3));
    warm_theme->set_system_bubble_color(lv_color_hex(0xFFF3E0));
    warm_theme->set_system_text_color(lv_color_hex(0x8D6E63));
    warm_theme->set_border_color(lv_color_hex(0xE8C9A0));
    warm_theme->set_low_battery_color(lv_color_hex(0xC62828));
    warm_theme->set_accent_color(lv_color_hex(0xEF6C00));
    warm_theme->set_surface_color(lv_color_hex(0xFFFBF3));
    warm_theme->set_muted_text_color(lv_color_hex(0x9C786C));

    auto dark_theme = std::make_unique<LvglTheme>("dark");
    dark_theme->set_background_color(lv_color_hex(0x0E141B));
    dark_theme->set_text_color(lv_color_hex(0xE8F1FA));
    dark_theme->set_chat_background_color(lv_color_hex(0x131C25));
    dark_theme->set_user_bubble_color(lv_color_hex(0x1F3A2C));
    dark_theme->set_assistant_bubble_color(lv_color_hex(0x1A2633));
    dark_theme->set_system_bubble_color(lv_color_hex(0x0E141B));
    dark_theme->set_system_text_color(lv_color_hex(0x9FB3C6));
    dark_theme->set_border_color(lv_color_hex(0x2A3A49));
    dark_theme->set_low_battery_color(lv_color_hex(0xFF5A52));
    dark_theme->set_accent_color(lv_color_hex(0x4FC3F7));
    dark_theme->set_surface_color(lv_color_hex(0x15202B));
    dark_theme->set_muted_text_color(lv_color_hex(0x7A8B99));

    auto& theme_manager = LvglThemeManager::GetInstance();
    theme_manager.RegisterTheme("light", std::move(light_theme));
    theme_manager.RegisterTheme("warm", std::move(warm_theme));
    theme_manager.RegisterTheme("dark", std::move(dark_theme));
}

}  // namespace

bool LoadResourceFonts() {
    static bool loaded = false;
    if (loaded) {
        auto& themes = LvglThemeManager::GetInstance();
        const auto ready = [](LvglTheme* theme) {
            return theme != nullptr && theme->text_font() != nullptr &&
                   theme->icon_font() != nullptr && theme->large_icon_font() != nullptr;
        };
        auto* light = themes.GetTheme("light");
        if ((light == nullptr || ready(light)) &&
            ready(themes.GetTheme("warm")) && ready(themes.GetTheme("dark"))) {
            return true;
        }
    }

    std::vector<std::string> paths;
    if (!Resource::List(ResourcePackage::Respak, "/font", paths) || paths.empty()) {
        return false;
    }
    std::sort(paths.begin(), paths.end());

    std::string text_path;
    std::string icon_path;
    std::string large_icon_path;
    for (const auto& path : paths) {
        const size_t slash = path.find_last_of('/');
        const std::string filename = path.substr(slash == std::string::npos ? 0 : slash + 1);
        if (text_path.empty() && filename == RESOURCE_TEXT_FONT_FILE) {
            text_path = path;
        } else if (filename == "font_awesome_20_4.bin") {
            icon_path = path;
        } else if (filename == "font_awesome_30_4.bin") {
            large_icon_path = path;
        }
    }

    auto& themes = LvglThemeManager::GetInstance();
    auto* light = themes.GetTheme("light");
    auto* warm = themes.GetTheme("warm");
    auto* dark = themes.GetTheme("dark");
    const auto load = [&](const std::string& path, const char* role, auto setter) {
        ResourceData asset;
        if (path.empty() ||
            !Resource::Get(ResourcePackage::Respak, path, asset)) {
            ESP_LOGE(kTag, "Required %s font is missing from respak", role);
            return false;
        }
        auto font = std::make_shared<LvglCBinFont>(
            const_cast<uint8_t*>(asset.address));
        if (font->font() == nullptr) {
            ESP_LOGE(kTag, "Failed to load %s font file %s", role, path.c_str());
            return false;
        }
        if (light != nullptr) setter(light, font);
        if (warm != nullptr) setter(warm, font);
        if (dark != nullptr) setter(dark, font);
        ESP_LOGI(kTag, "Loaded %s font from %s", role, path.c_str());
        return true;
    };

    const bool text_loaded = load(text_path, "text", [](LvglTheme* theme,
                                  const std::shared_ptr<LvglFont>& font) {
        theme->set_text_font(font);
    });
    const bool icon_loaded = load(icon_path, "icon", [](LvglTheme* theme,
                                  const std::shared_ptr<LvglFont>& font) {
        theme->set_icon_font(font);
    });
    const bool large_icon_loaded = load(large_icon_path, "large icon", [](LvglTheme* theme,
                                        const std::shared_ptr<LvglFont>& font) {
        theme->set_large_icon_font(font);
    });
    if (text_loaded && icon_loaded && large_icon_loaded) {
        loaded = true;
        return true;
    }
    return false;
}

bool LoadEmojiResources(bool lock_display) {
    // Initial resource loading precedes lvgl_port_init(), but eager PNG decoding
    // needs LVGL's allocators and decoders initialized already.
    if (!lv_is_initialized()) {
        lv_init();
    }
    std::unique_ptr<DisplayLockGuard> display_lock;
    if (lock_display) {
        auto* display = Board::GetInstance().GetDisplay();
        if (display == nullptr) {
            return false;
        }
        display_lock = std::make_unique<DisplayLockGuard>(display);
        if (!display_lock->locked()) {
            return false;
        }
    }
    auto repository = std::make_shared<EmojiRepository>();
    if (!repository->LoadFromResources()) {
        return false;
    }

    const auto install = [&repository]() {
        auto& themes = LvglThemeManager::GetInstance();
        if (auto* light = themes.GetTheme("light")) {
            light->set_emoji_repository(repository);
        }
        if (auto* warm = themes.GetTheme("warm")) {
            warm->set_emoji_repository(repository);
        }
        if (auto* dark = themes.GetTheme("dark")) {
            dark->set_emoji_repository(repository);
        }
    };
    install();
    // All themes now refer to the new repository, so the old repository's
    // unreferenced pixels have been freed. Retry only its memory-limited frames;
    // active playback snapshots retain their own old frames safely.
    repository->PredecodeRemainingFrames();
    return true;
}

LvglTheme* InitializeAndGetLcdTheme() {
    RegisterLcdThemes();

    // LCD 会在 Application::Initialize() 之前创建基础 UI，因此字体必须在
    // 返回主题前完成加载，不能推迟到统一资源加载阶段。
    if (!LoadResourceFonts()) {
        ESP_LOGE(kTag, "respak 中缺少必要 UI 字体，且未启用内置回退字体");
        std::abort();
    }
    if (!LoadEmojiResources(false)) {
        ESP_LOGW(kTag, "emoji 资源表不可用");
    }

    const ThemeMode mode = LoadThemeMode();
    time_t now = time(nullptr);
    struct tm local = {};
    localtime_r(&now, &local);
    const char* theme_name = ResolveThemeName(mode, local.tm_hour, now > 1700000000);
    auto* theme = LvglThemeManager::GetInstance().GetTheme(theme_name);
    if (theme == nullptr) {
        theme = LvglThemeManager::GetInstance().GetTheme("dark");
    }
    ESP_LOGI(kTag, "Active theme: %s (mode=%s)", theme != nullptr ? theme->name().c_str() : "none",
             ThemeModeKey(mode));
    return theme;
}
