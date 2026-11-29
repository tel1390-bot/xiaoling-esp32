#pragma once

#include <string>

// 首页主题模式：auto 按本地时间在晨光/夜幕之间自动切换，
// light/warm/dark 为固定的三套配色。
enum class ThemeMode {
    kAuto,
    kLight,
    kWarm,
    kDark,
};

ThemeMode ThemeModeFromString(const std::string& value);
const char* ThemeModeKey(ThemeMode mode);
const char* ThemeModeLabel(ThemeMode mode);
ThemeMode NextThemeMode(ThemeMode mode);

// 取该模式在指定小时（0-23）实际使用的主题名（light/warm/dark）。
// time_valid=false 表示 SNTP 尚未校时，自动模式先用晨光，避免开机黑屏。
const char* ResolveThemeName(ThemeMode mode, int hour, bool time_valid = true);

// 读取/保存 NVS 中的用户选择。
ThemeMode LoadThemeMode();
void SaveThemeMode(ThemeMode mode);
