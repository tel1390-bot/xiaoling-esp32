#pragma once

#include "weather_types.h"

#include <functional>
#include <mutex>

// 通过 IP 定位城市，再用 Open-Meteo 按经纬度获取实时天气（免密钥）。
// 独立任务每 30 分钟刷新一次；定位失败时回退丹阳；天气失败时 60 秒重试。
class WeatherService {
public:
    static WeatherService& GetInstance();

    // 观察者会在后台任务中被调用，UI 侧请自行切回 UI 任务。
    void SetObserver(std::function<void(const WeatherNow&)> observer);
    void Start();

private:
    WeatherService() = default;

    static void TaskEntry(void* arg);
    void Run();

    std::mutex mutex_;
    std::function<void(const WeatherNow&)> observer_;
    bool started_ = false;
};
