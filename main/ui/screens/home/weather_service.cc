#include "weather_service.h"

#include <cJSON.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <utility>

namespace {
constexpr char kTag[] = "Weather";
// 区县级 IP 定位：百度企服接口，能精确到丹阳市这样的县级市。
constexpr char kQifuLocationUrl[] =
    "https://qifu-api.baidubce.com/ip/local/geo/v1/district";
// 兜底 IP 定位：ip-api 免费接口，HTTP 不占 TLS 内存。
constexpr char kLocationUrl[] =
    "http://ip-api.com/json/"
    "?fields=status,message,country,regionName,city,lat,lon&lang=zh-CN";
// 定位失败时的回退：丹阳市中心。
constexpr double kFallbackLatitude = 31.9833;
constexpr double kFallbackLongitude = 119.5833;
constexpr char kFallbackCity[] = "丹阳";
// 公网 IP 经常被运营商归到南京等出口城市，离常驻城市太远时判定为不可信。
constexpr double kMaxLocationDriftKm = 60.0;

int RoundToInt(double value) {
    return static_cast<int>(value >= 0 ? value + 0.5 : value - 0.5);
}

bool ReadJsonNumber(const cJSON* object, const char* key, double* value) {
    if (object == nullptr) return false;
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(object, key);
    if (!cJSON_IsNumber(item)) return false;
    *value = item->valuedouble;
    return true;
}

esp_http_client_config_t MakeHttpConfig(const char* url, int timeout_ms, bool use_tls) {
    esp_http_client_config_t config = {};
    config.url = url;
    config.timeout_ms = timeout_ms;
    config.keep_alive_enable = false;
    // 强制 IPv4：部分网络 DNS 会先返回 AAAA，而设备没有 IPv6 出口，
    // 直接连 IPv6 会一直失败。
    config.addr_type = HTTP_ADDR_TYPE_INET;
    if (use_tls) {
        config.crt_bundle_attach = esp_crt_bundle_attach;
    }
    return config;
}

bool ReadAll(esp_http_client_handle_t client, char* buffer, int capacity, int* filled) {
    *filled = 0;
    while (*filled < capacity - 1) {
        const int read = esp_http_client_read(client, buffer + *filled,
                                              capacity - 1 - *filled);
        if (read <= 0) break;
        *filled += read;
    }
    buffer[*filled] = '\0';
    return *filled > 0;
}

bool ReadNumberOrString(const cJSON* object, const char* key, double* value) {
    if (object == nullptr) return false;
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(object, key);
    if (cJSON_IsNumber(item)) {
        *value = item->valuedouble;
        return true;
    }
    if (cJSON_IsString(item) && item->valuestring != nullptr && item->valuestring[0] != '\0') {
        *value = atof(item->valuestring);
        return true;
    }
    return false;
}

double DistanceKm(double lat1, double lon1, double lat2, double lon2) {
    constexpr double kEarthRadiusKm = 6371.0;
    const double dlat = (lat2 - lat1) * M_PI / 180.0;
    const double dlon = (lon2 - lon1) * M_PI / 180.0;
    const double a = sin(dlat / 2) * sin(dlat / 2) +
                     cos(lat1 * M_PI / 180.0) * cos(lat2 * M_PI / 180.0) *
                         sin(dlon / 2) * sin(dlon / 2);
    return 2 * kEarthRadiusKm * atan2(sqrt(a), sqrt(1 - a));
}

std::string NormalizeCityName(std::string name) {
    static const char* kSuffixes[] = {"市", "县", "区"};
    for (const char* suffix : kSuffixes) {
        const size_t len = strlen(suffix);
        if (name.size() > len && name.compare(name.size() - len, len, suffix) == 0) {
            name.resize(name.size() - len);
            break;
        }
    }
    return name;
}

// 百度企服：返回省/市/区县和经纬度，能识别“丹阳市”这种县级市。
bool FetchLocationQifu(std::string* city, double* latitude, double* longitude) {
    esp_http_client_config_t config = MakeHttpConfig(kQifuLocationUrl, 5000, true);
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) return false;
    esp_http_client_set_header(client, "User-Agent", "xiaoling-weather/1.0");
    esp_http_client_set_header(client, "Referer", "https://qifu.baidu.com/");

    char buffer[768] = {};
    int filled = 0;
    if (esp_http_client_open(client, 0) == ESP_OK) {
        esp_http_client_fetch_headers(client);
        if (esp_http_client_get_status_code(client) == 200) {
            ReadAll(client, buffer, sizeof(buffer), &filled);
        }
    }
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    if (filled <= 0) return false;

    cJSON* root = cJSON_Parse(buffer);
    if (root == nullptr) return false;
    const cJSON* code = cJSON_GetObjectItemCaseSensitive(root, "code");
    const cJSON* data = cJSON_GetObjectItemCaseSensitive(root, "data");
    bool ok = false;
    if (cJSON_IsString(code) && code->valuestring != nullptr &&
        strcmp(code->valuestring, "Success") == 0 && cJSON_IsObject(data)) {
        const cJSON* district = cJSON_GetObjectItemCaseSensitive(data, "district");
        const cJSON* city_item = cJSON_GetObjectItemCaseSensitive(data, "city");
        double lat = 0;
        double lon = 0;
        if (ReadNumberOrString(data, "lat", &lat) && ReadNumberOrString(data, "lng", &lon)) {
            std::string name;
            if (cJSON_IsString(district) && district->valuestring != nullptr &&
                district->valuestring[0] != '\0') {
                name = district->valuestring;
            } else if (cJSON_IsString(city_item) && city_item->valuestring != nullptr &&
                       city_item->valuestring[0] != '\0') {
                name = city_item->valuestring;
            }
            if (!name.empty()) {
                *city = NormalizeCityName(std::move(name));
                *latitude = lat;
                *longitude = lon;
                ok = true;
            }
        }
    }
    cJSON_Delete(root);
    if (ok) {
        ESP_LOGI(kTag, "百度 IP 定位: %s (%.4f, %.4f)", city->c_str(), *latitude, *longitude);
    }
    return ok;
}

// ip-api 兜底：城市级，公网 IP 可能被归到南京等出口城市。
bool FetchLocationIpApi(std::string* city, double* latitude, double* longitude) {
    esp_http_client_config_t config = MakeHttpConfig(kLocationUrl, 4000, false);
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) return false;

    char buffer[768] = {};
    int filled = 0;
    bool ok = false;
    if (esp_http_client_open(client, 0) == ESP_OK) {
        esp_http_client_fetch_headers(client);
        if (esp_http_client_get_status_code(client) == 200) {
            ReadAll(client, buffer, sizeof(buffer), &filled);
        }
    }
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    if (filled <= 0) {
        ESP_LOGW(kTag, "ip-api 定位无响应");
        return false;
    }

    cJSON* root = cJSON_Parse(buffer);
    if (root == nullptr) {
        ESP_LOGW(kTag, "ip-api 定位 JSON 解析失败");
        return false;
    }
    const cJSON* status = cJSON_GetObjectItemCaseSensitive(root, "status");
    if (cJSON_IsString(status) && status->valuestring != nullptr) {
        const cJSON* city_item = cJSON_GetObjectItemCaseSensitive(root, "city");
        const cJSON* region_item = cJSON_GetObjectItemCaseSensitive(root, "regionName");
        double lat = 0;
        double lon = 0;
        if (strcmp(status->valuestring, "success") == 0 &&
            ReadJsonNumber(root, "lat", &lat) && ReadJsonNumber(root, "lon", &lon)) {
            std::string name;
            if (cJSON_IsString(city_item) && city_item->valuestring != nullptr &&
                city_item->valuestring[0] != '\0') {
                name = city_item->valuestring;
            } else if (cJSON_IsString(region_item) && region_item->valuestring != nullptr) {
                name = region_item->valuestring;
            }
            if (!name.empty()) {
                *city = NormalizeCityName(std::move(name));
                *latitude = lat;
                *longitude = lon;
                ok = true;
            }
        } else {
            const cJSON* message = cJSON_GetObjectItemCaseSensitive(root, "message");
            ESP_LOGW(kTag, "ip-api 定位失败: %s",
                     cJSON_IsString(message) && message->valuestring != nullptr
                         ? message->valuestring
                         : "unknown");
        }
    }
    cJSON_Delete(root);
    if (ok) {
        ESP_LOGI(kTag, "ip-api 定位: %s (%.4f, %.4f)", city->c_str(), *latitude, *longitude);
    }
    return ok;
}

bool FetchLocation(std::string* city, double* latitude, double* longitude) {
    if (city == nullptr || latitude == nullptr || longitude == nullptr) return false;

    std::string name;
    double lat = 0;
    double lon = 0;
    bool ok = FetchLocationQifu(&name, &lat, &lon);
    if (!ok) {
        name.clear();
        lat = 0;
        lon = 0;
        ok = FetchLocationIpApi(&name, &lat, &lon);
    }
    if (!ok) return false;

    // 运营商出口 IP 常被登记到南京，距丹阳约 100 公里；偏离过大时宁可用
    // 本地坐标，也不要拿南京的天气糊弄人。
    const double drift = DistanceKm(kFallbackLatitude, kFallbackLongitude, lat, lon);
    if (drift > kMaxLocationDriftKm) {
        ESP_LOGW(kTag, "IP 定位 %s 距常驻城市 %.0fkm，判定不可信，回退丹阳", name.c_str(),
                 drift);
        *city = kFallbackCity;
        *latitude = kFallbackLatitude;
        *longitude = kFallbackLongitude;
        return true;
    }

    *city = std::move(name);
    *latitude = lat;
    *longitude = lon;
    return true;
}

bool FetchWeather(double latitude, double longitude, const std::string& city, WeatherNow* out,
                  bool use_tls = false) {
    if (out == nullptr) return false;

    char url[512] = {};
    snprintf(url, sizeof(url),
             "%s://api.open-meteo.com/v1/forecast"
             "?latitude=%.4f&longitude=%.4f"
             "&current=temperature_2m,weather_code,is_day,relative_humidity_2m"
             "&daily=temperature_2m_max,temperature_2m_min"
             "&timezone=auto&forecast_days=1",
             use_tls ? "https" : "http", latitude, longitude);

    // 天气优先走明文 HTTP：不依赖 TLS 证书和系统校时，开机后能最快出数据；
    // HTTP 被网络拦截时再由调用方用 HTTPS 重试。
    esp_http_client_config_t config = MakeHttpConfig(url, 8000, use_tls);
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        out->error = "客户端初始化失败";
        ESP_LOGW(kTag, "http client init failed");
        return false;
    }
    esp_http_client_set_header(client, "User-Agent", "xiaoling-weather/1.0");
    esp_http_client_set_header(client, "Accept", "application/json");

    bool ok = false;
    char buffer[2048] = {};
    int filled = 0;

    const esp_err_t open_result = esp_http_client_open(client, 0);
    if (open_result != ESP_OK) {
        out->error = "网络连接失败";
        ESP_LOGW(kTag, "open weather api failed: %s", esp_err_to_name(open_result));
        esp_http_client_cleanup(client);
        return false;
    }
    esp_http_client_fetch_headers(client);
    const int status = esp_http_client_get_status_code(client);
    if (status == 200) {
        ReadAll(client, buffer, sizeof(buffer), &filled);
    } else {
        char error[32] = {};
        snprintf(error, sizeof(error), "HTTP %d", status);
        out->error = error;
        ESP_LOGW(kTag, "weather api status=%d", status);
    }
    esp_http_client_close(client);
    esp_http_client_cleanup(client);

    if (filled <= 0) {
        if (out->error.empty()) out->error = "无响应";
        return false;
    }

    cJSON* root = cJSON_Parse(buffer);
    if (root == nullptr) {
        out->error = "数据解析失败";
        ESP_LOGW(kTag, "weather json parse failed");
        return false;
    }

    const cJSON* current = cJSON_GetObjectItemCaseSensitive(root, "current");
    const cJSON* daily = cJSON_GetObjectItemCaseSensitive(root, "daily");
    double temperature = 0;
    double code = 0;
    double is_day = 1;
    double humidity = -1;
    double tmax = 0;
    double tmin = 0;

    if (ReadJsonNumber(current, "temperature_2m", &temperature) &&
        ReadJsonNumber(current, "weather_code", &code)) {
        ReadJsonNumber(current, "is_day", &is_day);
        ReadJsonNumber(current, "relative_humidity_2m", &humidity);

        const cJSON* max_array = cJSON_GetObjectItemCaseSensitive(daily, "temperature_2m_max");
        const cJSON* min_array = cJSON_GetObjectItemCaseSensitive(daily, "temperature_2m_min");
        const cJSON* max_item = cJSON_IsArray(max_array) ? cJSON_GetArrayItem(max_array, 0) : nullptr;
        const cJSON* min_item = cJSON_IsArray(min_array) ? cJSON_GetArrayItem(min_array, 0) : nullptr;
        if (cJSON_IsNumber(max_item)) tmax = max_item->valuedouble;
        else tmax = temperature;
        if (cJSON_IsNumber(min_item)) tmin = min_item->valuedouble;
        else tmin = temperature;

        out->valid = true;
        out->city = city;
        out->error.clear();
        out->temperature = RoundToInt(temperature);
        out->temperature_max = RoundToInt(tmax);
        out->temperature_min = RoundToInt(tmin);
        out->code = static_cast<int>(code);
        out->is_day = is_day >= 0.5;
        out->humidity = humidity >= 0 ? RoundToInt(humidity) : -1;
        out->fetched_at = static_cast<int64_t>(time(nullptr));
        ok = true;
        ESP_LOGI(kTag, "%s %dC code=%d %s %d~%dC hum=%d%%", city.c_str(), out->temperature,
                 out->code, out->is_day ? "day" : "night", out->temperature_min,
                 out->temperature_max, out->humidity);
    } else {
        out->error = "天气字段缺失";
        ESP_LOGW(kTag, "weather json missing current fields");
    }

    cJSON_Delete(root);
    return ok;
}

bool FetchWeatherWithFallback(double latitude, double longitude, const std::string& city,
                              WeatherNow* out) {
    if (FetchWeather(latitude, longitude, city, out, false)) return true;
    ESP_LOGW(kTag, "HTTP 天气失败(%s)，改用 HTTPS 重试", out->error.c_str());
    const std::string first_error = out->error;
    if (FetchWeather(latitude, longitude, city, out, true)) return true;
    if (out->error.empty()) out->error = first_error;
    ESP_LOGW(kTag, "HTTPS 天气仍失败(%s)", out->error.c_str());
    return false;
}

}  // namespace

WeatherService& WeatherService::GetInstance() {
    static WeatherService instance;
    return instance;
}

void WeatherService::SetObserver(std::function<void(const WeatherNow&)> observer) {
    std::lock_guard<std::mutex> lock(mutex_);
    observer_ = std::move(observer);
}

void WeatherService::Start() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (started_) return;
    // mbedTLS 不再参与天气请求，8KB 栈足够 HTTP + JSON 解析。
    if (xTaskCreate(TaskEntry, "weather_fetch", 8192, this, 3, nullptr) == pdPASS) {
        started_ = true;
    } else {
        ESP_LOGE(kTag, "weather_fetch 任务创建失败");
    }
}

void WeatherService::TaskEntry(void* arg) {
    static_cast<WeatherService*>(arg)->Run();
}

void WeatherService::Run() {
    // 等网络真正稳定，避免开机瞬间 DNS 还没就绪。
    vTaskDelay(pdMS_TO_TICKS(3000));

    for (;;) {
        // 先用丹阳坐标拉一次：即使 IP 定位被墙/超时，天气也能马上显示。
        WeatherNow weather;
        const bool ok = FetchWeatherWithFallback(kFallbackLatitude, kFallbackLongitude,
                                                 kFallbackCity, &weather);
        if (ok) {
            std::function<void(const WeatherNow&)> observer;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                observer = observer_;
            }
            if (observer) observer(weather);
        }

        // 再尝试按公网 IP 定位；成功且城市变化时替换成当地天气。
        std::string city = kFallbackCity;
        double latitude = kFallbackLatitude;
        double longitude = kFallbackLongitude;
        if (FetchLocation(&city, &latitude, &longitude)) {
            const bool moved = city != kFallbackCity ||
                               (latitude - kFallbackLatitude > 0.05) ||
                               (latitude - kFallbackLatitude < -0.05) ||
                               (longitude - kFallbackLongitude > 0.05) ||
                               (longitude - kFallbackLongitude < -0.05);
            if (moved) {
                WeatherNow local;
                if (FetchWeatherWithFallback(latitude, longitude, city, &local)) {
                    std::function<void(const WeatherNow&)> observer;
                    {
                        std::lock_guard<std::mutex> lock(mutex_);
                        observer = observer_;
                    }
                    if (observer) observer(local);
                }
            }
        } else {
            ESP_LOGW(kTag, "IP 定位失败，继续使用丹阳天气");
        }

        vTaskDelay(pdMS_TO_TICKS(ok ? 30 * 60 * 1000 : 20 * 1000));
    }
}
