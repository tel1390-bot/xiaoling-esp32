#include "dashboard_view.h"

#include "display/display.h"
#include "ui/themes/lvgl_theme.h"
#include "ui/ui.h"

#include <cstdio>
#include <cstring>
#include <ctime>
#include <cmath>

extern "C" {
extern const lv_font_t clock_font_44;
extern const lv_font_t temp_font_32;
}

namespace {

constexpr int kCardWidth = 232;
constexpr int kCardHeight = 206;
constexpr int kClockDigitWidth = 30;
constexpr int kClockDigitHeight = 56;
constexpr int kClockDigitThickness = 7;

const char* kWeekdaysShort[] = {"周日", "周一", "周二", "周三", "周四", "周五", "周六"};
const char* kWeekHeader[] = {"日", "一", "二", "三", "四", "五", "六"};

int DaysInMonth(int year, int month) {
    static const int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 30;
    if (month == 2) {
        const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
        return leap ? 29 : 28;
    }
    return kDays[month - 1];
}

const char* SegmentMap(int digit, int segment) {
    // 段序：A(top) B(top-right) C(bottom-right) D(bottom) E(bottom-left) F(top-left) G(middle)
    static const char* kMap[10] = {
        "ABCDEF", "BC", "ABGED", "ABGCD", "FGBC",
        "AFGCD", "AFGECD", "ABC", "ABCDEFG", "ABCDFG",
    };
    if (digit < 0 || digit > 9) return "";
    return kMap[digit];
}

}  // namespace

DashboardView::DashboardView(lv_obj_t* parent, LvglTheme* theme, Display* display)
    : display_(display), theme_(theme), parent_(parent) {
    theme_is_light_ = theme_ != nullptr && theme_->name() != "dark";
    Create();
}

DashboardView::~DashboardView() {
    if (tick_timer_ != nullptr) {
        lv_timer_delete(tick_timer_);
        tick_timer_ = nullptr;
    }
    if (anim_timer_ != nullptr) {
        lv_timer_delete(anim_timer_);
        anim_timer_ = nullptr;
    }
    anim_items_.clear();
    if (root_ != nullptr) {
        lv_obj_delete(root_);
        root_ = nullptr;
    }
}

void DashboardView::Create() {
    if (display_ == nullptr || theme_ == nullptr || parent_ == nullptr) return;
    auto* font = theme_->text_font() != nullptr ? theme_->text_font()->font() : nullptr;

    root_ = lv_obj_create(parent_);
    if (root_ == nullptr) return;

    lv_obj_set_size(root_, kCardWidth, kCardHeight);
    lv_obj_clear_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(root_, 0, 0);
    lv_obj_set_style_radius(root_, 18, 0);
    lv_obj_set_style_border_width(root_, 1, 0);
    lv_obj_set_style_border_color(root_, theme_->border_color(), 0);
    lv_obj_set_style_border_opa(root_, LV_OPA_30, 0);
    lv_obj_set_style_bg_color(root_, theme_->surface_color(), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_set_style_shadow_width(root_, 16, 0);
    lv_obj_set_style_shadow_opa(root_, LV_OPA_30, 0);
    lv_obj_set_style_shadow_color(root_, lv_color_black(), 0);
    lv_obj_set_style_shadow_offset_y(root_, 4, 0);
    lv_obj_align(root_, LV_ALIGN_TOP_MID, 0, 28);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_FLOATING);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);

    clock_page_ = lv_obj_create(root_);
    lv_obj_set_size(clock_page_, kCardWidth, kCardHeight);
    lv_obj_clear_flag(clock_page_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(clock_page_, 0, 0);
    lv_obj_set_style_border_width(clock_page_, 0, 0);
    lv_obj_set_style_bg_opa(clock_page_, LV_OPA_TRANSP, 0);
    lv_obj_set_pos(clock_page_, 0, 0);

    calendar_page_ = lv_obj_create(root_);
    lv_obj_set_size(calendar_page_, kCardWidth, kCardHeight);
    lv_obj_clear_flag(calendar_page_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(calendar_page_, 0, 0);
    lv_obj_set_style_border_width(calendar_page_, 0, 0);
    lv_obj_set_style_bg_opa(calendar_page_, LV_OPA_TRANSP, 0);
    lv_obj_set_pos(calendar_page_, 0, 0);
    lv_obj_add_flag(calendar_page_, LV_OBJ_FLAG_HIDDEN);

    auto make_label = [&](lv_obj_t* parent, const char* text, int x, int y, int w, int h,
                         lv_color_t color, lv_text_align_t align) {
        lv_obj_t* label = lv_label_create(parent);
        lv_obj_set_pos(label, x, y);
        lv_obj_set_size(label, w, h);
        lv_label_set_text(label, text);
        lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
        lv_obj_set_style_text_align(label, align, 0);
        lv_obj_set_style_text_color(label, color, 0);
        if (font != nullptr) lv_obj_set_style_text_font(label, font, 0);
        return label;
    };

    date_label_ = make_label(clock_page_, "", 4, 3, kCardWidth - 8, 20,
                             theme_->text_color(), LV_TEXT_ALIGN_CENTER);

    // 大时钟用专门生成的 44px 数字字体，避免小字体 transform 放大后被
    // 标签自身的裁剪区截断，也避免七段码在 240x240 屏上缺段。
    time_label_ = make_label(clock_page_, "--:--", 6, 28, 220, 48,
                             theme_->text_color(), LV_TEXT_ALIGN_CENTER);
    lv_obj_set_style_text_font(time_label_, &clock_font_44, 0);

    // 天气区域：左侧 64x64 动画图标，右侧城市/温度/高低温。
    weather_icon_ = lv_obj_create(clock_page_);
    lv_obj_set_size(weather_icon_, 64, 64);
    lv_obj_set_pos(weather_icon_, 16, 92);
    lv_obj_clear_flag(weather_icon_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(weather_icon_, 0, 0);
    lv_obj_set_style_border_width(weather_icon_, 0, 0);
    lv_obj_set_style_bg_opa(weather_icon_, LV_OPA_TRANSP, 0);
    icon_base_y_ = 92;
    anim_items_.push_back({weather_icon_, 16, 92, 0, 0});

    city_label_ = make_label(clock_page_, "丹阳 · 获取中", 88, 90, 136, 22,
                             theme_->text_color(), LV_TEXT_ALIGN_LEFT);

    // 温度用 32px 数字字体，和 °C 放在同一行。
    temp_label_ = make_label(clock_page_, "--", 88, 112, 52, 36,
                             theme_->text_color(), LV_TEXT_ALIGN_LEFT);
    lv_obj_set_style_text_font(temp_label_, &temp_font_32, 0);
    temp_sign_ = make_label(clock_page_, "-", 78, 112, 12, 36,
                            theme_->text_color(), LV_TEXT_ALIGN_CENTER);
    lv_obj_add_flag(temp_sign_, LV_OBJ_FLAG_HIDDEN);
    temp_degree_ = make_label(clock_page_, "°C", 142, 124, 40, 22,
                              theme_->text_color(), LV_TEXT_ALIGN_LEFT);

    high_low_label_ = make_label(clock_page_, "高 --  低 --", 88, 150, 136, 22,
                                 theme_->text_color(), LV_TEXT_ALIGN_LEFT);
    update_label_ = make_label(clock_page_, "天气数据获取中", 16, 178, 200, 20,
                               theme_->text_color(), LV_TEXT_ALIGN_LEFT);

    CreateCalendarPage();
    UpdateWeatherLabels();
    BuildWeatherIcon();
    UpdateClock();

    tick_timer_ = lv_timer_create(&DashboardView::TickCallback, 1000, this);
    anim_timer_ = lv_timer_create(&DashboardView::AnimCallback, 40, this);
    lv_timer_pause(tick_timer_);
    lv_timer_pause(anim_timer_);
}

void DashboardView::CreateCalendarPage() {
    auto* font = theme_->text_font() != nullptr ? theme_->text_font()->font() : nullptr;
    auto make_label = [&](int x, int y, int w, int h, const char* text,
                          lv_color_t color, lv_text_align_t align) {
        lv_obj_t* label = lv_label_create(calendar_page_);
        lv_obj_set_pos(label, x, y);
        lv_obj_set_size(label, w, h);
        lv_label_set_text(label, text);
        lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
        lv_obj_set_style_text_align(label, align, 0);
        lv_obj_set_style_text_color(label, color, 0);
        if (font != nullptr) lv_obj_set_style_text_font(label, font, 0);
        return label;
    };

    month_label_ = make_label(4, 4, kCardWidth - 8, 22, "", theme_->text_color(),
                              LV_TEXT_ALIGN_CENTER);
    for (int i = 0; i < 7; ++i) {
        week_labels_[i] = make_label(6 + i * 32, 30, 30, 20, kWeekHeader[i],
                                     theme_->muted_text_color(), LV_TEXT_ALIGN_CENTER);
    }
    // 今天的底衬：深色圆角块，白字反过来，比单纯换文字颜色更醒目。
    today_marker_ = lv_obj_create(calendar_page_);
    lv_obj_set_size(today_marker_, 26, 20);
    lv_obj_set_style_radius(today_marker_, 6, 0);
    lv_obj_set_style_border_width(today_marker_, 0, 0);
    lv_obj_set_style_pad_all(today_marker_, 0, 0);
    lv_obj_set_style_bg_color(today_marker_, theme_->text_color(), 0);
    lv_obj_set_style_bg_opa(today_marker_, LV_OPA_COVER, 0);
    lv_obj_add_flag(today_marker_, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < 42; ++i) {
        day_labels_[i] = make_label(0, 0, 28, 22, "", theme_->text_color(),
                                    LV_TEXT_ALIGN_CENTER);
        lv_obj_add_flag(day_labels_[i], LV_OBJ_FLAG_HIDDEN);
    }
}

void DashboardView::CreateSevenSegmentDigit(lv_obj_t* parent, lv_obj_t** segments,
                                            int width, int height, int thickness,
                                            lv_color_t lit, lv_color_t dim) {
    const int mid = height / 2;
    const int vertical = (height - 3 * thickness) / 2;
    const int coords[7][4] = {
        {thickness, 0, width - 2 * thickness, thickness},                       // A
        {width - thickness, thickness, thickness, vertical},                    // B
        {width - thickness, mid + thickness / 2, thickness,
         height - mid - thickness - thickness / 2},                             // C
        {thickness, height - thickness, width - 2 * thickness, thickness},      // D
        {0, mid + thickness / 2, thickness, height - mid - thickness - thickness / 2},  // E
        {0, thickness, thickness, vertical},                                    // F
        {thickness, mid - thickness / 2, width - 2 * thickness, thickness},     // G
    };

    for (int i = 0; i < 7; ++i) {
        lv_obj_t* segment = lv_obj_create(parent);
        lv_obj_set_size(segment, coords[i][2], coords[i][3]);
        lv_obj_set_pos(segment, coords[i][0], coords[i][1]);
        lv_obj_clear_flag(segment, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_pad_all(segment, 0, 0);
        lv_obj_set_style_border_width(segment, 0, 0);
        lv_obj_set_style_radius(segment, thickness / 2, 0);
        lv_obj_set_style_bg_color(segment, lit, 0);
        lv_obj_set_style_bg_opa(segment, LV_OPA_TRANSP, 0);
        segments[i] = segment;
    }
    (void)dim;
}

void DashboardView::SetDigit(lv_obj_t* const segments[7], int digit) {
    const char* lit = SegmentMap(digit, 0);
    for (int s = 0; s < 7; ++s) {
        const char name = static_cast<char>('A' + s);
        const bool on = strchr(lit, name) != nullptr;
        // 亮段用正文色，暗段用次要文字色。原先亮段用强调色、暗段只给 20%
        // 透明度，在晨光/暖阳的浅底上几乎看不见，远看像只剩几个角。
        lv_obj_set_style_bg_color(segments[s],
                                  on ? theme_->text_color() : theme_->muted_text_color(), 0);
        lv_obj_set_style_bg_opa(segments[s], on ? LV_OPA_COVER : LV_OPA_50, 0);
    }
}

void DashboardView::SetSegmentColor(lv_obj_t* const segments[7], lv_color_t lit,
                                    lv_color_t dim) {
    for (int s = 0; s < 7; ++s) {
        lv_obj_set_style_bg_color(segments[s], lit, 0);
    }
    (void)dim;
}

void DashboardView::UpdateClock() {
    time_t now = time(nullptr);
    struct tm local = {};
    localtime_r(&now, &local);
    const bool time_valid = now > 1700000000;

    char date_text[48] = {};
    if (!time_valid) {
        snprintf(date_text, sizeof(date_text), "正在同步时间");
        if (time_label_ != nullptr) lv_label_set_text(time_label_, "--:--");
    } else {
        snprintf(date_text, sizeof(date_text), "%d月%d日 · %s",
                 local.tm_mon + 1, local.tm_mday, kWeekdaysShort[local.tm_wday]);
        if (last_minute_ != local.tm_hour * 60 + local.tm_min) {
            last_minute_ = local.tm_hour * 60 + local.tm_min;
            char clock_text[16] = {};
            snprintf(clock_text, sizeof(clock_text), "%02d:%02d",
                     local.tm_hour, local.tm_min);
            if (time_label_ != nullptr) lv_label_set_text(time_label_, clock_text);
        }
    }
    if (date_label_ != nullptr) lv_label_set_text(date_label_, date_text);

    if (!time_valid) return;
    if (local.tm_year != last_year_ || local.tm_mon != last_month_ ||
        local.tm_mday != last_day_) {
        last_year_ = local.tm_year;
        last_month_ = local.tm_mon;
        last_day_ = local.tm_mday;
        UpdateCalendar();
    }
}

void DashboardView::UpdateCalendar() {
    time_t now = time(nullptr);
    struct tm local = {};
    localtime_r(&now, &local);
    if (month_label_ == nullptr) return;

    if (now <= 1700000000) {
        lv_label_set_text(month_label_, "等待校时");
        if (today_marker_ != nullptr) lv_obj_add_flag(today_marker_, LV_OBJ_FLAG_HIDDEN);
        for (int i = 0; i < 42; ++i) lv_obj_add_flag(day_labels_[i], LV_OBJ_FLAG_HIDDEN);
        return;
    }

    const int year = local.tm_year + 1900;
    const int month = local.tm_mon + 1;
    char text[32] = {};
    snprintf(text, sizeof(text), "%d年%d月", year, month);
    lv_label_set_text(month_label_, text);

    // 计算当月 1 日是星期几：先取 1 日的 tm，再回推 wday。
    struct tm first = local;
    first.tm_mday = 1;
    first.tm_hour = 12;
    first.tm_min = 0;
    first.tm_sec = 0;
    mktime(&first);
    const int first_wday = first.tm_wday;
    const int days = DaysInMonth(year, month);

    for (int i = 0; i < 42; ++i) {
        const int day = i - first_wday + 1;
        lv_obj_t* label = day_labels_[i];
        if (day < 1 || day > days) {
            lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        char number[16] = {};
        snprintf(number, sizeof(number), "%d", day);
        lv_label_set_text(label, number);
        lv_obj_set_pos(label, 6 + (i % 7) * 32, 52 + (i / 7) * 24);
        lv_obj_remove_flag(label, LV_OBJ_FLAG_HIDDEN);

        const bool today = (day == local.tm_mday);
        // 今天：文字反白压在深色圆角块上，三种主题都保证高对比。
        if (today_marker_ != nullptr) {
            if (today) {
                lv_obj_set_pos(today_marker_, 6 + (i % 7) * 32,
                               52 + (i / 7) * 24);
                lv_obj_remove_flag(today_marker_, LV_OBJ_FLAG_HIDDEN);
            }
        }
        lv_obj_set_style_bg_opa(label, LV_OPA_TRANSP, 0);
        lv_obj_set_style_text_color(
            label, today ? theme_->surface_color() : theme_->text_color(), 0);
    }
}

void DashboardView::UpdateWeatherLabels() {
    char city[96] = {};
    std::string location = weather_.city.empty() ? std::string("定位中") : weather_.city;
    if (!weather_.valid) {
        const char* reason = weather_.error.empty() ? "获取中" : weather_.error.c_str();
        snprintf(city, sizeof(city), "%s · %s", location.c_str(), reason);
    } else {
        snprintf(city, sizeof(city), "%s · %s", location.c_str(),
                 WeatherTextFromCode(weather_.code));
    }
    if (city_label_ != nullptr) lv_label_set_text(city_label_, city);

    if (!weather_.valid) {
        if (temp_label_ != nullptr) lv_label_set_text(temp_label_, "--");
        if (high_low_label_ != nullptr) lv_label_set_text(high_low_label_, "高 --  低 --");
        if (update_label_ != nullptr) {
            lv_label_set_text(update_label_,
                              weather_.error.empty() ? "天气数据获取中" : "天气获取失败，自动重试");
        }
        return;
    }

    char temp_text[16] = {};
    snprintf(temp_text, sizeof(temp_text), "%d", weather_.temperature);
    if (temp_label_ != nullptr) lv_label_set_text(temp_label_, temp_text);
    char high_low[64] = {};
    snprintf(high_low, sizeof(high_low), "高 %d°  低 %d°", weather_.temperature_max,
             weather_.temperature_min);
    if (high_low_label_ != nullptr) lv_label_set_text(high_low_label_, high_low);

    struct tm updated = {};
    time_t stamp = static_cast<time_t>(weather_.fetched_at);
    localtime_r(&stamp, &updated);
    char update[64] = {};
    snprintf(update, sizeof(update), "天气数据 · %02d:%02d 更新", updated.tm_hour,
             updated.tm_min);
    if (update_label_ != nullptr) lv_label_set_text(update_label_, update);
}

void DashboardView::SetWeather(const WeatherNow& weather) {
    weather_ = weather;
    UpdateWeatherLabels();
    BuildWeatherIcon();
}

void DashboardView::ClearWeatherItems() {
    anim_items_.clear();
    if (weather_icon_ != nullptr) {
        lv_obj_clean(weather_icon_);
        anim_items_.push_back({weather_icon_, 16, icon_base_y_, 0, 0});
    }
}

lv_obj_t* DashboardView::MakeRect(lv_obj_t* parent, int x, int y, int w, int h, int radius,
                                  lv_color_t color) {
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_pos(obj, x, y);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_bg_color(obj, color, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    return obj;
}

lv_obj_t* DashboardView::MakeCircle(lv_obj_t* parent, int x, int y, int diameter,
                                    lv_color_t color) {
    return MakeRect(parent, x, y, diameter, diameter, diameter / 2, color);
}

void DashboardView::AddCloud(lv_obj_t* parent, int x, int y, int scale, lv_color_t color) {
    lv_obj_t* box = lv_obj_create(parent);
    lv_obj_set_size(box, 48 * scale / 100, 32 * scale / 100);
    lv_obj_set_pos(box, x, y);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);

    const int s = scale;
    MakeCircle(box, 0, 10 * s / 100, 20 * s / 100, color);
    MakeCircle(box, 12 * s / 100, 2 * s / 100, 26 * s / 100, color);
    MakeCircle(box, 30 * s / 100, 10 * s / 100, 18 * s / 100, color);
    MakeRect(box, 4 * s / 100, 22 * s / 100, 42 * s / 100, 10 * s / 100, 5 * s / 100, color);
    anim_items_.push_back({box, x, y, 1, x});
}

void DashboardView::AddSun(lv_obj_t* parent, int x, int y, int diameter, lv_color_t color) {
    lv_obj_t* box = lv_obj_create(parent);
    const int box_size = diameter + diameter / 2;
    lv_obj_set_size(box, box_size, box_size);
    lv_obj_set_pos(box, x, y);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);

    const int center = box_size / 2;
    MakeCircle(box, center - diameter / 2, center - diameter / 2, diameter, color);
    const int ray_len = diameter / 3;
    const int ray_w = 3;
    for (int i = 0; i < 8; ++i) {
        const float angle = i * 3.1415926f / 4;
        const int cx = center + static_cast<int>(std::cos(angle) * (diameter / 2 + ray_len / 2 + 2));
        const int cy = center + static_cast<int>(std::sin(angle) * (diameter / 2 + ray_len / 2 + 2));
        lv_obj_t* ray = MakeRect(box, cx - ray_w / 2, cy - ray_len / 2, ray_w, ray_len, 1, color);
        // 让光线沿径向旋转，而不是全部竖着。
        const int deg = static_cast<int>(angle * 180 / 3.1415926f) + 90;
        lv_obj_set_style_transform_rotation(ray, deg * 10, 0);
    }
}

void DashboardView::AddRain(lv_obj_t* parent, int count) {
    const lv_color_t color = lv_color_hex(0x5CB8FF);
    for (int i = 0; i < count; ++i) {
        const int x = 12 + (i * 10) % 40;
        const int y = 40 + (i % 3) * 4;
        lv_obj_t* drop = MakeRect(parent, x, y, 3, 9, 2, color);
        anim_items_.push_back({drop, x, y, 2, i * 7});
    }
}

void DashboardView::AddSnow(lv_obj_t* parent, int count) {
    const lv_color_t color = lv_color_hex(0xEAF6FF);
    for (int i = 0; i < count; ++i) {
        const int x = 12 + (i * 11) % 42;
        const int y = 38 + (i % 3) * 5;
        lv_obj_t* flake = MakeCircle(parent, x, y, 5, color);
        anim_items_.push_back({flake, x, y, 3, i * 5});
    }
}

void DashboardView::AddLightning(lv_obj_t* parent, int x, int y) {
    const lv_color_t color = lv_color_hex(0xFFD54F);
    MakeRect(parent, x + 10, y, 4, 9, 1, color);
    MakeRect(parent, x + 6, y + 8, 4, 9, 1, color);
    MakeRect(parent, x + 11, y + 16, 3, 7, 1, color);
}

void DashboardView::AddFog(lv_obj_t* parent) {
    const lv_color_t color = lv_color_hex(0xB9C6D2);
    MakeRect(parent, 8, 22, 46, 4, 2, color);
    MakeRect(parent, 14, 32, 40, 4, 2, color);
    MakeRect(parent, 6, 42, 50, 4, 2, color);
}

void DashboardView::BuildWeatherIcon() {
    if (weather_icon_ == nullptr) return;
    ClearWeatherItems();

    const lv_color_t sun = lv_color_hex(0xFFC24B);
    const lv_color_t cloud = theme_is_light_ ? lv_color_hex(0x7E90A3) : lv_color_hex(0xA7B8C9);
    const WeatherKind kind = weather_.valid ? WeatherKindFromCode(weather_.code)
                                            : WeatherKind::kCloudy;

    switch (kind) {
        case WeatherKind::kClear:
            AddSun(weather_icon_, 4, 4, 30, sun);
            break;
        case WeatherKind::kPartly:
            AddSun(weather_icon_, 0, 0, 24, sun);
            AddCloud(weather_icon_, 18, 26, 90, cloud);
            break;
        case WeatherKind::kCloudy:
            AddCloud(weather_icon_, 8, 14, 120, cloud);
            break;
        case WeatherKind::kFog:
            AddFog(weather_icon_);
            break;
        case WeatherKind::kRain:
            AddCloud(weather_icon_, 8, 8, 120, cloud);
            AddRain(weather_icon_, 5);
            break;
        case WeatherKind::kSnow:
            AddCloud(weather_icon_, 8, 8, 120, cloud);
            AddSnow(weather_icon_, 5);
            break;
        case WeatherKind::kThunder:
            AddCloud(weather_icon_, 8, 6, 120, cloud);
            AddLightning(weather_icon_, 18, 42);
            break;
        case WeatherKind::kUnknown:
        default:
            AddCloud(weather_icon_, 8, 14, 120, cloud);
            break;
    }
}

void DashboardView::SetVisible(bool visible) {
    if (root_ == nullptr || visible_ == visible) return;
    visible_ = visible;
    if (visible) {
        lv_obj_remove_flag(root_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(root_);
        page_elapsed_s_ = 0;
        ShowPage(0);
        UpdateClock();
        UpdateCalendar();
        UpdateWeatherLabels();
        if (tick_timer_ != nullptr) lv_timer_resume(tick_timer_);
        if (anim_timer_ != nullptr) lv_timer_resume(anim_timer_);
    } else {
        lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
        if (tick_timer_ != nullptr) lv_timer_pause(tick_timer_);
        if (anim_timer_ != nullptr) lv_timer_pause(anim_timer_);
    }
}

void DashboardView::ShowPage(int page) {
    page_ = (page == 1) ? 1 : 0;
    page_elapsed_s_ = 0;
    if (clock_page_ != nullptr) {
        if (page_ == 0) lv_obj_remove_flag(clock_page_, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(clock_page_, LV_OBJ_FLAG_HIDDEN);
    }
    if (calendar_page_ != nullptr) {
        if (page_ == 1) lv_obj_remove_flag(calendar_page_, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(calendar_page_, LV_OBJ_FLAG_HIDDEN);
    }
    if (page_ == 1) UpdateCalendar();
}

void DashboardView::TogglePage() {
    ShowPage(page_ == 0 ? 1 : 0);
}

void DashboardView::TickCallback(lv_timer_t* timer) {
    auto* self = static_cast<DashboardView*>(lv_timer_get_user_data(timer));
    if (self == nullptr || !self->visible_) return;
    self->UpdateClock();
    // 不再自动轮播：时间天气页常驻，日历页只由 BOOT 双击进入。
    if (++self->auto_theme_check_s_ >= 60) {
        self->auto_theme_check_s_ = 0;
        Ui::MaybeAutoTheme();
    }
}

void DashboardView::AnimCallback(lv_timer_t* timer) {
    auto* self = static_cast<DashboardView*>(lv_timer_get_user_data(timer));
    if (self == nullptr || !self->visible_ || self->page_ != 0) return;
    self->anim_phase_ += 40;
    const float phase = self->anim_phase_ / 1000.0f;
    for (auto& item : self->anim_items_) {
        if (item.obj == nullptr) continue;
        switch (item.kind) {
            case 0: {
                const int y = item.base_y + static_cast<int>(std::sin(phase * 1.6f) * 2);
                lv_obj_set_pos(item.obj, item.base_x, y);
                break;
            }
            case 1: {
                const int x = item.base_x + static_cast<int>(std::sin(phase * 0.9f + item.offset) * 3);
                lv_obj_set_pos(item.obj, x, item.base_y);
                break;
            }
            case 2: {
                const int y = item.base_y + (self->anim_phase_ / 8 + item.offset * 2) % 18;
                lv_obj_set_pos(item.obj, item.base_x, y);
                break;
            }
            case 3: {
                const int y = item.base_y + (self->anim_phase_ / 14 + item.offset) % 18;
                const int x = item.base_x + static_cast<int>(std::sin(phase * 1.2f + item.offset) * 2);
                lv_obj_set_pos(item.obj, x, y);
                break;
            }
            default:
                break;
        }
    }
}
