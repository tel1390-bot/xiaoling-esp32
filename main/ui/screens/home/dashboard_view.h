#pragma once

#include "weather_types.h"

#include <lvgl.h>

#include <memory>
#include <string>
#include <vector>

class Display;
class LvglTheme;

// 240x240 首页仪表盘：时钟 + 丹阳天气动画 + 月历。
// 仅接管表情区域，不改变状态栏和字幕层。
class DashboardView {
public:
    DashboardView(lv_obj_t* parent, LvglTheme* theme, Display* display);
    ~DashboardView();

    void SetVisible(bool visible);
    bool visible() const { return visible_; }

    void SetWeather(const WeatherNow& weather);
    void ShowPage(int page);
    void TogglePage();

private:
    struct AnimItem {
        lv_obj_t* obj = nullptr;
        int base_x = 0;
        int base_y = 0;
        int kind = 0;  // 1 cloud, 2 rain, 3 snow, 4 sun
        int offset = 0;
    };

    void Create();
    void CreateClockPage();
    void CreateCalendarPage();
    void CreateSevenSegmentDigit(lv_obj_t* parent, lv_obj_t** segments, int width, int height,
                                 int thickness, lv_color_t lit, lv_color_t dim);
    void SetDigit(lv_obj_t* const segments[7], int digit);
    void SetSegmentColor(lv_obj_t* const segments[7], lv_color_t lit, lv_color_t dim);
    void UpdateClock();
    void UpdateCalendar();
    void UpdateWeatherLabels();
    void BuildWeatherIcon();
    void ClearWeatherItems();

    lv_obj_t* MakeRect(lv_obj_t* parent, int x, int y, int w, int h, int radius, lv_color_t color);
    lv_obj_t* MakeCircle(lv_obj_t* parent, int x, int y, int diameter, lv_color_t color);
    void AddCloud(lv_obj_t* parent, int x, int y, int scale, lv_color_t color);
    void AddSun(lv_obj_t* parent, int x, int y, int diameter, lv_color_t color);
    void AddRain(lv_obj_t* parent, int count);
    void AddSnow(lv_obj_t* parent, int count);
    void AddLightning(lv_obj_t* parent, int x, int y);
    void AddFog(lv_obj_t* parent);

    static void TickCallback(lv_timer_t* timer);
    static void AnimCallback(lv_timer_t* timer);

    Display* display_ = nullptr;
    LvglTheme* theme_ = nullptr;
    lv_obj_t* parent_ = nullptr;
    lv_obj_t* root_ = nullptr;

    lv_obj_t* clock_page_ = nullptr;
    lv_obj_t* calendar_page_ = nullptr;

    lv_obj_t* date_label_ = nullptr;
    lv_obj_t* time_label_ = nullptr;
    lv_obj_t* clock_box_ = nullptr;
    lv_obj_t* clock_digits_[4][7] = {};
    lv_obj_t* colon_dots_[2] = {};
    lv_obj_t* temp_label_ = nullptr;
    lv_obj_t* temp_digits_[2][7] = {};
    lv_obj_t* temp_sign_ = nullptr;
    lv_obj_t* temp_degree_ = nullptr;
    lv_obj_t* weather_icon_ = nullptr;
    lv_obj_t* city_label_ = nullptr;
    lv_obj_t* condition_label_ = nullptr;
    lv_obj_t* high_low_label_ = nullptr;
    lv_obj_t* update_label_ = nullptr;

    lv_obj_t* month_label_ = nullptr;
    lv_obj_t* week_labels_[7] = {};
    lv_obj_t* day_labels_[42] = {};
    lv_obj_t* today_marker_ = nullptr;

    lv_timer_t* tick_timer_ = nullptr;
    lv_timer_t* anim_timer_ = nullptr;
    int page_ = 0;
    int page_elapsed_s_ = 0;
    int auto_theme_check_s_ = 0;
    int last_minute_ = -1;
    int last_year_ = -1;
    int last_month_ = -1;
    int last_day_ = -1;
    bool visible_ = false;
    bool theme_is_light_ = false;

    WeatherNow weather_;
    std::vector<AnimItem> anim_items_;
    int anim_phase_ = 0;
    int icon_base_y_ = 0;
};
