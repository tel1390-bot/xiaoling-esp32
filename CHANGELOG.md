# 更新日志

本仓库为小聆 / 小智 AI ESP32 固件的硬件移植适配版本。版本号沿用固件内部版本，GitHub 首版发布标记为 `v1.0.0`。

对应关系：

| GitHub Release | 固件内部版本 | 说明 |
| --- | --- | --- |
| `v1.0.0` | `2.2.5` | 首个移植适配正式版，历史提交压缩为单次发布 |

---

## v1.0.0 / 固件 2.2.5 — 2026-11-29

首个对外发布的移植适配版本。包含此前全部板级移植、首页、天气、交互和稳定性改动。

### 天气与定位

- 天气服务改为“先出数据，再定位”：
  - 开机先用丹阳坐标请求天气，3～8 秒内显示温度，不再等待 IP 定位。
  - 百度企服区县级接口优先，可识别“丹阳市”；失败回退 ip-api。
  - 公网 IP 定位点距丹阳超过 60 km 时判定为运营商出口误差，回退丹阳。
  - 天气请求走明文 HTTP，避免 TLS 证书与系统校时依赖；HTTP 失败自动 HTTPS 重试。
  - 失败原因显示在屏幕（网络连接失败 / HTTP 状态 / 解析失败 / 字段缺失），每 20 秒重试。
- UI 城市名去掉“市/县/区”后缀，显示“丹阳”而不是“丹阳市”。

### 页面与按键

- 取消时间天气页 / 日历页自动轮播，时间天气页常驻。
- BOOT 单击：进入 / 结束对话；语音唤醒保留。
- BOOT 快速双击：时间天气页 ↔ 日历页切换。
- 对话结束回到待机：自动回时间天气页。
- 主题只保留按时间自动切换（晨光 / 暖阳 / 夜幕），删除手动切主题入口。

### 稳定性

- 修复 v2.2.3 定制字体 RLE 压缩导致的开机黑屏。
- 首页增加 1 秒状态轮询，OTA / 配网结束进入 idle 后自动恢复仪表盘。

### 发布物

- `xiaozhi-ai-baseboard-v1-merged-binary.bin`：整片固件，15,101,952 字节。
- `xiaoling_v2.2.5_ota.bin`：应用分区固件，4,461,248 字节。
- `v2.2.5_xiaozhi-ai-baseboard-v1.zip`：打包文件。

---

## v2.2.4 — 2026-11-29

### 修复开机黑屏

- 现象：烧录 v2.2.3 后，蓝牙配网、“检查新版本”正常，进入待机瞬间黑屏。
- 根因：`lv_font_conv` 默认生成 RLE 压缩字体，而工程 `CONFIG_LV_USE_FONT_COMPRESSED` 未启用；首页首次绘制 44 px 时钟时无法解码。
- 修复：
  - `clock_font_44.c`、`temp_font_32.c` 改用 `--no-compress` 重新生成，`bitmap_format = 0`。
  - `HomeView` 增加 `state_timer_`，每 1000 ms 兜底调用 `UpdateDashboardVisibilityLocked()`。
  - `DestroyUi()` 删除该 timer。
- 结果：黑屏消失，天气恢复显示。

---

## v2.2.3 — 2026-11-29

### 首页

- 放弃七段码，新增 `time_label_`（220×48）和 `temp_label_`（52×36）。
- 定制 44 px 时钟字体、32 px 温度字体，字符集 `0123456789:-°`。
- 删除 `transform_scale`，避免缩放裁剪。

### 日历

- 新增 `today_marker_` 26×20 深色圆角块，创建在日期文字下层。
- 今日文字反白，三种主题均保持高对比。

### 页面节奏（已在 v2.2.5 取消）

- 时间天气页 10 秒，日历页 3 秒。
- `ShowPage()` 每次切换重置 `page_elapsed_s_`。

### 天气

- `WeatherNow` 增加 `city`。
- 新增 `FetchLocation()`，使用 `ip-api.com` 按公网 IP 定位；失败回退丹阳 `31.9833, 119.5833`。
- Open-Meteo 请求改为动态经纬度，`timezone=auto`。
- 天气任务首轮延迟 8 秒，成功 30 分钟刷新，失败 60 秒重试。

### 待机返回

- `HomeView::SetEmotion()` 在待机表情时调用 `ShowPage(0)`。
- `DashboardView::SetVisible(true)` 也调用 `ShowPage(0)`。
- 解决进入对话后必须手动按 BOOT 才能回时间页的问题。

---

## v2.2.2 — 2026-11-29

- 七段码与温度数字改用正文色，修复浅色主题下发灰。
- 表情 PNG 改为 RGB565A8，并按主题反色，修复透明背景/黑块。
- 修复开机 system 欢迎语和 Banner 遮挡仪表盘。
- Opus 编码复杂度降到 3，降低上行 CPU 和丢包。
- 新增轻量 RMS AGC，改善麦克风距离变化时的识别率。
- 实机验证：蓝牙配网保持正常。

---

## v2.2.1 — 2026-11-29

- 修复 v2.2.0 烧录后 BluFi 蓝牙配网失败。
- 根因：配网阶段内部 RAM 被天气任务和 AFE 栈占用。
- 处理：
  - 天气任务从 `Ui::Initialize()` 移到 `Application` 的 `NetworkEvent::Connected` 分支。
  - 关闭 AFE 人声 AGC。
  - 仪表盘改为待机惰性创建，避免开机即占用大量 PSRAM/内部 RAM。
- 结果：配网恢复正常。

---

## v2.2.0 — 2026-11-29

- 新增 240×240 首页仪表盘：
  - 时间、日期、星期。
  - 丹阳天气、温度、最高/最低、天气图标动画。
  - 月历页。
- 新增 `ThemeMode` 三套主题：晨光、暖阳、夜幕。
- 优化语音上行 Opus 参数。
- 新增首页/主题基础组件：`DashboardView`、`HomePresenter` 扩展。

---

## 初始板级移植 — 2026-11-28

对应 Release `xiaozhi-ai-baseboard-v1`。

- 新增 `main/boards/xiaozhi-ai-baseboard-v1/` 板型。
- 从 PCB Gerber 铜层与飞针网表反推引脚。
- 适配 ST7789 1.54" 240×240 SPI 屏：
  - MOSI 47、SCLK 21、CS 41、DC 40、RST 45、BLK 42。
  - SPI 40 MHz、反色、无触摸。
- 适配 INMP441：
  - WS 4、SCK 5、SD 6。
- 适配 MAX98357A：
  - DIN 7、BCLK 15、LRC 16。
  - 16 kHz 输入/输出，`AUDIO_I2S_METHOD_SIMPLEX`。
- 使用 DevKit 板载 BOOT（GPIO0）和 WS2812（GPIO48）。
- 采用 `partitions/v2/16m.csv`：
  - `ota_0` / `ota_1` 各 `0x470000`。
  - 资源分区：tone、emoji、wake_word、respak、miniapp_src。
- 生成首版整片固件与 OTA 包。
