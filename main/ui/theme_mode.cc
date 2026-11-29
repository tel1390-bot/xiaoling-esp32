#include "theme_mode.h"

#include "system/settings.h"

namespace {
constexpr char kDisplayNamespace[] = "display";
constexpr char kThemeModeKey[] = "theme_mode";
}

ThemeMode ThemeModeFromString(const std::string& value) {
    if (value == "light") return ThemeMode::kLight;
    if (value == "warm") return ThemeMode::kWarm;
    if (value == "dark") return ThemeMode::kDark;
    return ThemeMode::kAuto;
}

const char* ThemeModeKey(ThemeMode mode) {
    switch (mode) {
        case ThemeMode::kLight: return "light";
        case ThemeMode::kWarm: return "warm";
        case ThemeMode::kDark: return "dark";
        case ThemeMode::kAuto: break;
    }
    return "auto";
}

const char* ThemeModeLabel(ThemeMode mode) {
    switch (mode) {
        case ThemeMode::kLight: return "晨光";
        case ThemeMode::kWarm: return "暖阳";
        case ThemeMode::kDark: return "夜幕";
        case ThemeMode::kAuto: break;
    }
    return "自动";
}

ThemeMode NextThemeMode(ThemeMode mode) {
    switch (mode) {
        case ThemeMode::kAuto: return ThemeMode::kLight;
        case ThemeMode::kLight: return ThemeMode::kWarm;
        case ThemeMode::kWarm: return ThemeMode::kDark;
        case ThemeMode::kDark: break;
    }
    return ThemeMode::kAuto;
}

const char* ResolveThemeName(ThemeMode mode, int hour, bool time_valid) {
    switch (mode) {
        case ThemeMode::kLight:
            return "light";
        case ThemeMode::kWarm:
            return "warm";
        case ThemeMode::kDark:
            return "dark";
        case ThemeMode::kAuto:
            break;
    }
    // SNTP 校时前本地时间通常是 1970 年 0 点，不能据此选夜幕。
    if (!time_valid) {
        return "light";
    }
    // 6:00-17:59 用晨光，其余时间用夜幕。黄昏段交给暖阳会更柔和，
    // 但自动模式保持两套主配色，避免用户觉得主题在乱跳。
    return (hour >= 6 && hour < 18) ? "light" : "dark";
}

ThemeMode LoadThemeMode() {
    Settings settings(kDisplayNamespace, false);
    return ThemeModeFromString(settings.GetString(kThemeModeKey, "auto"));
}

void SaveThemeMode(ThemeMode mode) {
    Settings settings(kDisplayNamespace, true);
    settings.SetString(kThemeModeKey, ThemeModeKey(mode));
}
