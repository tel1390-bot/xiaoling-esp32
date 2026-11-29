#pragma once

#include <stdint.h>
#include <string>

// 首页天气卡片的轻量数据。由 WeatherService 在联网后更新。
struct WeatherNow {
    bool valid = false;
    int temperature = 0;      // 摄氏度，四舍五入
    int temperature_max = 0;
    int temperature_min = 0;
    int code = -1;            // WMO weather code
    bool is_day = true;
    int humidity = -1;
    int64_t fetched_at = 0;   // 本地 epoch 秒
    std::string city = "丹阳";  // 由 IP 定位得到的城市名，失败时回退丹阳
    std::string error;        // 获取失败原因，成功时为空
};

enum class WeatherKind {
    kUnknown,
    kClear,
    kPartly,
    kCloudy,
    kFog,
    kRain,
    kSnow,
    kThunder,
};

inline WeatherKind WeatherKindFromCode(int code) {
    if (code < 0) return WeatherKind::kUnknown;
    if (code == 0) return WeatherKind::kClear;
    if (code <= 2) return WeatherKind::kPartly;
    if (code == 3) return WeatherKind::kCloudy;
    if (code == 45 || code == 48) return WeatherKind::kFog;
    if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return WeatherKind::kRain;
    if ((code >= 71 && code <= 77) || (code >= 85 && code <= 86)) return WeatherKind::kSnow;
    if (code >= 95) return WeatherKind::kThunder;
    return WeatherKind::kCloudy;
}

inline const char* WeatherTextFromCode(int code) {
    switch (code) {
        case 0: return "晴";
        case 1: return "少云";
        case 2: return "多云";
        case 3: return "阴";
        case 45:
        case 48: return "雾";
        case 51:
        case 53: return "毛毛雨";
        case 55: return "细雨";
        case 56:
        case 57: return "冻雨";
        case 61: return "小雨";
        case 63: return "中雨";
        case 65: return "大雨";
        case 66:
        case 67: return "冻雨";
        case 71: return "小雪";
        case 73: return "中雪";
        case 75: return "大雪";
        case 77: return "雪粒";
        case 80: return "阵雨";
        case 81: return "强阵雨";
        case 82: return "暴雨";
        case 85: return "阵雪";
        case 86: return "强阵雪";
        case 95: return "雷阵雨";
        case 96:
        case 99: return "雷暴冰雹";
        default: return "未知";
    }
}
