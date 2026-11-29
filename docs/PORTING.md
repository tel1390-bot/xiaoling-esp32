# 移植适配说明（XIAOZHI AI BASEBOARD V1）

本文记录本项目从上游小聆 / 小智 AI ESP32 固件移植到 `XIAOZHI AI BASEBOARD V1 + ESP32-S3-DevKitC-1 N16R8` 的技术细节，供二次开发和排障参考。

## 1. 适配范围

- 目标板型：`xiaozhi-ai-baseboard-v1`
- 主控：ESP32-S3-DevKitC-1，N16R8（16 MB Flash + 8 MB Octal PSRAM）
- 屏幕：ST7789 1.54" IPS，240×240，SPI
- 麦克风：INMP441，I2S
- 功放：MAX98357A，I2S
- 按键：DevKit 板载 BOOT（GPIO0）
- 灯：DevKit 板载 WS2812（GPIO48）

底板不含主控、摄像头、SD 卡、触摸屏、电池管理。

## 2. 引脚反推

引脚来源：

1. PCB Gerber 铜层走线。
2. 飞针测试网表 `FlyingProbeTesting.json` 的 `NET_NAME`。
3. 与仓库内 `bread-compact-wifi-lcd` 接线交叉核对。

最终引脚：

```text
LCD:  MOSI=47  SCLK=21  CS=41  DC=40  RST=45  BLK=42
MIC:  WS=4    SCK=5    SD=6
AMP:  DIN=7   BCLK=15  LRC=16
BOOT: GPIO0
LED:  GPIO48
```

### 丝印陷阱

底板 LCD 排针第 5 脚丝印为 `IO48`，实际铜层连接 **GPIO45**；`IO48` 在 DevKit 排针上另有焊盘。若按丝印接 GPIO48 作 RST，屏幕不会复位。

GPIO45 是 ESP32-S3 的启动 strapping 引脚（VDD_SPI 电压选择）。DevKitC-1 已有默认下拉，固件只在启动后驱动屏幕 RST，不影响下载模式。

## 3. 显示

- 驱动：`esp_lcd` + ST7789。
- 分辨率：240×240。
- 接口：SPI，40 MHz。
- 初始化：
  - `esp_lcd_panel_reset`
  - `esp_lcd_panel_init`
  - `esp_lcd_panel_invert_color(panel, true)`
  - `esp_lcd_panel_swap_xy`
  - `esp_lcd_panel_mirror`
- 背光：GPIO42，PWM 调光。
- 无触摸，`LcdDisplay` 不注册触摸设备。

若屏幕方向不对：

- 上下颠倒：同时改 `DISPLAY_MIRROR_X` 和 `DISPLAY_MIRROR_Y`。
- 左右/上下镜像：单独调整对应项。
- 偏色：调整 `DISPLAY_INVERT_COLOR`。

## 4. 音频

- 采样率：输入/输出均 16 kHz。
- 单声道。
- I2S 模式：`AUDIO_I2S_METHOD_SIMPLEX`（输入、输出各一组 I2S）。
- INMP441：
  - L/R 接地选左声道。
  - WS=4、SCK=5、SD=6。
- MAX98357A：
  - SD 接 3V3 使能，GAIN 接地。
  - DIN=7、BCLK=15、LRC=16。

### 语音链路调整

- v2.2.2 起 Opus 编码复杂度降到 3，降低 CPU 占用和上行丢包。
- 增加轻量 RMS AGC，避免说话距离变化导致电平过低。
- 配网阶段关闭 AFE 人声 AGC，减少内部 RAM 峰值。

## 5. 分区

使用 `partitions/v2/16m.csv`：

```text
nvs          0x9000    0x4000
otadata      0xd000    0x2000
phy_init     0xf000    0x1000
ota_0        0x20000   0x470000
ota_1        0x670000  0x470000
tone         0x900000  1M
emoji        0xa00000  1M
wake_word    0xb00000  1M
respak       0xc00000  0x37E000
miniapp_src  0xf7e000  0x82000
```

v2.2.5 应用固件 4,461,248 字节，`ota_0` 剩余约 191 KB。

首次烧录或修改分区表必须整片烧录；仅刷应用分区时保留 NVS 中的 Wi-Fi 配网信息。

## 6. 首页 UI 架构

```text
HomePresenter
  └── HomeView
        ├── 状态栏 / 字幕 / 表情层
        └── DashboardView（待机时创建）
              ├── clock_page_     时间天气页
              ├── calendar_page_  月历页
              └── WeatherService  后台天气任务
```

### 6.1 时间天气页

- `time_label_`：220×48，x=6，y=28，字体 `clock_font_44`，默认 `--:--`。
- `temp_label_`：52×36，x=88，y=112，字体 `temp_font_32`。
- `temp_degree_`：x=142，y=124。
- `date_label_`：y=3，h=20。
- `city_label_`：y=90。
- `high_low_label_`：y=150。
- `update_label_`：y=178。
- 天气图标区：64×64，x=16，y=92，按 WMO code 绘制云/雨/雪/太阳/闪电/雾动画。

### 6.2 月历页

- 42 个日期标签，7 列 × 6 行。
- `today_marker_` 26×20，圆角 6，背景 `theme_->text_color()`，文字 `theme_->surface_color()`。
- marker 创建在日期标签之前，保证在文字下层。
- 每次 `UpdateCalendar()` 根据本地日期移动 marker。

### 6.3 字体

- `clock_font_44.c`：44 px，4 bpp，字符 `0123456789:-°`，**未压缩**。
- `temp_font_32.c`：32 px，4 bpp，字符 `0123456789-°`，**未压缩**。

生成命令示例：

```bash
lv_font_conv --font arialbd.ttf --size 44 --bpp 4 \
  --symbols "0123456789:-°" --no-compress \
  --lv-font-name clock_font_44 -o clock_font_44.c
```

> 关键：本工程 `CONFIG_LV_USE_FONT_COMPRESSED` 未启用，字体必须 `--no-compress`，否则首次绘制会黑屏。v2.2.3 的启动黑屏就是这个原因。

## 7. 页面与按键

### 7.1 页面

- 默认页：时间天气页（page 0）。
- 日历页（page 1）只能由 BOOT 双击进入。
- 无自动轮播。
- `DashboardView::SetVisible(true)` 和待机表情回调都会 `ShowPage(0)`，保证对话结束回时间页。

### 7.2 BOOT

| 操作 | 行为 |
| --- | --- |
| 单击 | `Application::ToggleChatState()`，进入/结束对话 |
| 快速双击 | `Ui::ToggleDashboardPage()`，时间页 ↔ 日历页 |
| 长按 | 未绑定（避免误触） |
| 开机 `kDeviceStateStarting` 时单击 | 进入 Wi-Fi 配置模式 |

双击窗口由 `iot_button` 组件控制，约 0.4 秒；两次按压太慢会被识别为两次单击。

### 7.3 主题

- 仅按时间自动切换：晨光 / 暖阳 / 夜幕。
- `DashboardView::TickCallback` 每 60 秒调用 `Ui::MaybeAutoTheme()`。
- 不再注册任何手动切主题按键。

## 8. 天气服务

### 8.1 流程

```text
联网 Connected
  └── WeatherService::Start() 创建 weather_fetch 任务（8 KB 栈）
        └── 延迟 3 秒
              ├── 1. 用丹阳坐标请求天气（HTTP，失败转 HTTPS）
              ├── 2. 推送 UI（城市=丹阳）
              ├── 3. 尝试 IP 定位
              │     ├── 百度企服区县级接口（HTTPS）
              │     └── 失败回退 ip-api（HTTP）
              ├── 4. 距丹阳 > 60 km 判定不可信，回退丹阳
              ├── 5. 定位有效且城市变化 → 再请求当地天气并推送
              └── 6. 成功 30 分钟后再刷新；失败 20 秒重试
```

### 8.2 接口

百度企服：

```text
https://qifu-api.baidubce.com/ip/local/geo/v1/district
```

返回 `data.prov / city / district / lat / lng`，可识别县级市。

ip-api 兜底：

```text
http://ip-api.com/json/?fields=status,message,country,regionName,city,lat,lon&lang=zh-CN
```

Open-Meteo：

```text
http(s)://api.open-meteo.com/v1/forecast?latitude=..&longitude=..
&current=temperature_2m,weather_code,is_day,relative_humidity_2m
&daily=temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=1
```

### 8.3 为什么先丹阳再定位

运营商出口 IP 常被登记到南京、上海等骨干节点。若先等 IP 定位，一旦接口超时，天气会一直空白。先出丹阳数据可以保证屏幕可用，再用定位结果替换。

### 8.4 60 km 漂移阈值

丹阳到南京约 100 km，到镇江约 30 km，到常州约 45 km。阈值 60 km 可以过滤南京出口误差，同时保留镇江/常州等周边城市的自动识别。

## 9. 配网与内存

v2.2.0 在配网阶段同时创建天气任务和 AFE，导致内部 RAM 不足，BluFi 初始化失败。

v2.2.1 的处理：

1. 天气任务延迟到 `NetworkEvent::Connected` 再创建。
2. 关闭 AFE 人声 AGC。
3. 仪表盘改为待机惰性创建，不在开机阶段分配 LVGL 对象。
4. 字体放 Flash，不占 RAM。

若后续继续增加常驻任务，优先检查内部 RAM 与最大连续块。

## 10. 构建环境

- ESP-IDF 5.4.4
- 目标 `esp32s3`
- Python 3.13（本机验证）
- CMake 3.30.2
- Ninja：本机使用 1.11.1；1.12.1 在 Windows 上偶发 `failed recompaction: File exists` / `opening build log: File exists`

清理构建缓存：

```bash
rm -rf build
idf.py set-target esp32s3
idf.py app
```

## 11. 发布产物

```text
xiaozhi-ai-baseboard-v1-merged-binary.bin   整片，0x0 烧录
xiaoling_v2.2.5_ota.bin                      应用，0x20000 烧录
v2.2.5_xiaozhi-ai-baseboard-v1.zip           打包
```

整片合并使用 `esptool merge_bin`，显式指定各分区偏移，不要依赖 `idf.py merge-bin` 的默认布局。

## 12. 验证清单

- [x] 开机 Logo、配网、Wi-Fi 连接
- [x] 蓝牙 BluFi 配网
- [x] 时间天气页完整显示（44 px 时钟、32 px 温度）
- [x] 月历今日高对比
- [x] 时间页常驻，不自动轮播
- [x] BOOT 单击进入对话
- [x] BOOT 双击切换日历
- [x] 对话结束自动回时间页
- [x] 天气显示丹阳，不显示南京
- [x] 主题按时间自动切换
- [x] 应用分区 OTA 烧录

## 13. 已知风险

1. 公网 IP 定位依赖第三方接口，接口不可用时回退丹阳。
2. HTTP 天气可能被运营商劫持；代码会改走 HTTPS，但证书依赖系统时间。
3. 8 KB 天气任务栈在极端 TLS 握手场景下可能偏紧；若后续加 HTTPS 主路径，建议提高到 12 KB。
4. 双击窗口固定约 0.4 秒，按键抖动或手速过慢会误判。
5. 未做长时间老化、弱网、断网重连和高温测试。
