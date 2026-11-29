# 小凌 AI ESP32 桌面终端（移植适配版）

> **首版发布：`v1.0.0`（固件内部版本 `2.2.5`）**
>
> 这是一个面向 **XIAOZHI AI BASEBOARD V1 + ESP32-S3-DevKitC-1 N16R8** 的移植适配仓库，不是上游官方仓库，也不是小聆官方发行版。上游版权与 MIT 许可完整保留，来源和改动范围见下文。

本项目把开源的小聆 / 小智 AI ESP32 语音固件，移植到一套具体的桌面终端硬件上，并针对 240×240 小屏重做了首页交互：时间天气、月历、丹阳本地天气、BOOT 单双击操作、蓝牙配网和 OTA 发布链路。

---

## 一、来源与移植说明

### 1.1 上游来源

| 项目 | 地址 | 说明 |
| --- | --- | --- |
| 小智 AI 官方固件 | [78/xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) | 本生态的原始开源项目，MIT License |
| 小聆 AI 固件生态 | 基于 78/xiaozhi-esp32 扩展小聆平台、配网、小应用等能力 | 本仓库的代码基线 |
| 本仓库 | [tel1390-bot/xiaoling-esp32](https://github.com/tel1390-bot/xiaoling-esp32) | 在既有小聆固件代码上做的**硬件移植 + 界面/交互改造** |

原始版权声明：

```text
MIT License
Copyright (c) 2025 Shenzhen Xinzhi Future Technology Co., Ltd.
Copyright (c) 2025 Project Contributors
```

本仓库的所有二次修改同样遵循 MIT License，完整许可证见 [`LICENSE`](LICENSE)，补充归属说明见 [`NOTICE`](NOTICE)。

### 1.2 我们做了什么

这不是简单改几个引脚，而是一次完整的“板级移植 + 产品化改造”：

1. **硬件移植**：从 PCB Gerber 铜层和飞针网表反推引脚，新增 `xiaozhi-ai-baseboard-v1` 板型，完成 ST7789 240×240 屏、INMP441 麦克风、MAX98357A 功放的驱动与初始化。
2. **分区与发布**：按 16 MB Flash 重新组织分区，生成整片合并固件、应用分区 OTA 固件和发布 ZIP。
3. **首页重做**：为 240×240 方屏新增时间天气页和月历页，定制数字字体、今日高亮、天气图标动画。
4. **交互重做**：取消自动轮播，改为 BOOT 单击进对话、双击切日历，语音唤醒保留。
5. **网络与天气**：蓝牙配网阶段内存优化、公网 IP 定位城市、丹阳本地天气、失败重试与错误提示。
6. **稳定性修复**：修复配网 RAM 不足、屏幕表情透明、字体压缩导致开机黑屏、OTA 结束首页空白等问题。
7. **音频优化**：Opus 编码复杂度下调、轻量 RMS AGC、AFE 人声 AGC 调整，提升小屏设备上的语音识别稳定性。

### 1.3 明确边界

- 本仓库**不代表** 78/xiaozhi-esp32、小聆 AI 或任何上游官方团队。
- 上游服务器、激活服务、小聆平台账号相关问题，请优先查上游文档，不是本仓库能解决的。
- 本仓库只针对下面这一套硬件做验证；其他板型代码仍保留，但未逐一实机验证。

---

## 二、硬件

### 2.1 组成

| 部件 | 型号 / 规格 | 说明 |
| --- | --- | --- |
| 主控 | ESP32-S3-DevKitC-1，N16R8（16 MB Flash + 8 MB Octal PSRAM） | 44 pin / 2×22 排针版本 |
| 底板 | XIAOZHI AI BASEBOARD V1 | 65.4 × 78.6 mm，2 层 FR-4，不含主控 |
| 显示 | ST7789 1.54" IPS，240×240，SPI | 8 pin，接 H2 |
| 麦克风 | INMP441，I2S | 接 H4 / H5 |
| 功放 | MAX98357A，I2S | 接 H1，驱动板外扬声器 |
| 按键 | DevKitC-1 板载 BOOT，GPIO0 | 底板上没有独立按键 |
| 指示灯 | DevKitC-1 板载 WS2812，GPIO48 | 底板上没有独立 LED |

底板不提供电池管理、摄像头、SD 卡、触摸屏和独立音量键。

### 2.2 引脚

| 功能 | 信号 | GPIO |
| --- | --- | --- |
| 屏幕 | SPI MOSI / SDA | 47 |
| 屏幕 | SPI SCLK / SCL | 21 |
| 屏幕 | CS | 41 |
| 屏幕 | DC | 40 |
| 屏幕 | RST | 45 |
| 屏幕 | BLK 背光 | 42 |
| 麦克风 | I2S WS | 4 |
| 麦克风 | I2S SCK | 5 |
| 麦克风 | I2S SD / DIN | 6 |
| 功放 | I2S DIN / DOUT | 7 |
| 功放 | I2S BCLK | 15 |
| 功放 | I2S LRC / WS | 16 |
| 按键 | BOOT | 0 |
| 指示灯 | WS2812 | 48 |

更完整的丝印差异、供电和首上电检查见 [`main/boards/xiaozhi-ai-baseboard-v1/README.md`](main/boards/xiaozhi-ai-baseboard-v1/README.md)。

> 注意：底板 LCD 排针第 5 脚丝印写 `IO48`，实际铜层连的是 **GPIO45**，本板型按实物使用 GPIO45 作为屏幕 RST。

---

## 三、功能一览（v1.0.0 / 固件 2.2.5）

- **时间天气页**：44 px 大号数字时钟、日期、星期、丹阳天气、当前温度、最高/最低、天气图标动画、数据更新时间。
- **月历页**：当月日历，今天用深色圆角块 + 反白文字高对比显示。
- **页面交互**：默认停在时间天气页；BOOT 双击在时间页和日历页之间切换；不再自动轮播。
- **对话**：BOOT 单击进入/结束对话；“小凌小凌”语音唤醒保留；对话结束自动回时间天气页。
- **天气定位**：优先区县级 IP 定位；定位偏离常驻城市超过 60 km 时回退丹阳，避免运营商出口 IP 把丹阳显示成南京。
- **主题**：按时间自动切换晨光 / 暖阳 / 夜幕，不提供手动切主题按键。
- **配网**：BluFi 蓝牙配网，配网阶段释放内部 RAM，避免 BLE 初始化失败。
- **OTA**：支持应用分区 OTA、资源分区 OTA、版本检查与整片固件发布。
- **音频**：16 kHz 单声道 I2S，Opus 上行，轻量 RMS AGC。
- **小应用 / MCP / 音乐 / 闹钟**等上游能力保留，但本硬件无触摸、无摄像头、无 SD 卡，相关入口会受限。

---

## 四、版本与更新记录（我们做的改动）

完整逐版本说明见 [`CHANGELOG.md`](CHANGELOG.md)，这里给出主线。

### v2.2.0：首页仪表盘与主题

- 新增 240×240 首页仪表盘：时间、丹阳天气、月历两页。
- 新增 `ThemeMode` 三套主题（晨光 / 暖阳 / 夜幕）。
- 优化语音上行 Opus 参数。

### v2.2.1：修复蓝牙配网失败

- 现象：v2.2.0 烧录后 BluFi 配网失败。
- 原因：配网阶段内部 RAM 被天气任务和 AFE 栈挤占。
- 处理：天气任务从 `Ui::Initialize()` 移到 `NetworkEvent::Connected`；关闭 AFE 人声 AGC；仪表盘改为待机惰性创建。

### v2.2.2：显示与语音修复

- 七段码和温度改正文色，解决浅色主题看不清。
- 表情 PNG 改 RGB565A8，并按主题反色，修复透明/黑底问题。
- 修复开机 system 欢迎语、Banner 把仪表盘盖住。
- Opus 复杂度降到 3，加入轻量 RMS AGC。
- 实机验证：蓝牙配网恢复正常。

### v2.2.3：大时钟、今日高亮、天气定位

- 放弃七段码，新增 44 px 时钟字体和 32 px 温度字体。
- 日历今天增加深色圆角块 + 反白文字。
- 页面节奏改为时间页 10 秒、日历页 3 秒（该轮播已在 v2.2.5 取消）。
- 天气城市改为公网 IP 定位，失败回退丹阳。
- 对话结束自动回时间天气页。

### v2.2.4：修复开机黑屏

- 现象：v2.2.3 烧录后，配网和“检查新版本”正常，进入待机瞬间黑屏。
- 根因：定制数字字体由 `lv_font_conv` 默认生成，带 RLE 压缩；工程未开启 `CONFIG_LV_USE_FONT_COMPRESSED`，首次绘制大时钟时无法解码。
- 处理：
  - 用 `--no-compress` 重新生成 `clock_font_44.c` 和 `temp_font_32.c`，`bitmap_format = 0`。
  - 首页增加 1 秒状态轮询兜底，OTA/配网结束进入 idle 后自动创建/恢复仪表盘。
- 结果：黑屏消失，天气恢复显示。

### v2.2.5：丹阳定位、取消轮播、BOOT 新交互

- 天气城市修复：
  - 开机先用丹阳坐标拉天气，几秒内出温度，不再等定位。
  - 百度企服区县级 IP 定位优先，能识别“丹阳市”；失败回退 ip-api。
  - 定位点离丹阳超过 60 km 判定为运营商出口误差，直接回退丹阳。
  - 天气走明文 HTTP，不依赖 TLS 证书和系统校时；HTTP 失败自动改 HTTPS。
  - 失败时屏幕显示原因（网络连接失败 / HTTP 状态 / 数据解析失败），每 20 秒重试。
- 交互：
  - 取消自动轮播，时间天气页常驻。
  - BOOT 单击进入/结束对话，语音唤醒保留。
  - BOOT 快速双击切换时间页 ↔ 日历页。
  - 对话结束自动回时间页。
- 主题：
  - 只保留按时间自动切换，删除手动切主题入口。
- 结果：实机烧录验证通过，天气显示丹阳，页面与按键符合预期。

---

## 五、编译

### 5.1 环境

- ESP-IDF **v5.4.4**（组件清单要求 >= 5.4.0）
- Python 3.10+
- Windows / Linux / macOS
- 目标芯片：`esp32s3`
- 板型：`xiaozhi-ai-baseboard-v1`
- Flash：16 MB，PSRAM：8 MB Octal

### 5.2 配置与构建

```bash
# 1. 进入 ESP-IDF 环境
# Windows: export.bat
# Linux/macOS: source export.sh

# 2. 设置目标
idf.py set-target esp32s3

# 3. 选择板型
idf.py menuconfig
# Xiaoling Device -> Board Type -> XiaoZhi AI Baseboard V1

# 4. 编译
idf.py app
```

也可以使用仓库脚本：

```bash
python scripts/release.py --list-boards
python scripts/release.py xiaozhi-ai-baseboard-v1
```

产物：

```text
build/xiaoling_v2.2.5.bin
build/xiaozhi-ai-baseboard-v1-merged-binary-v2.2.5.bin
```

### 5.3 合并整片固件

```bash
cd build
python -m esptool --chip esp32s3 merge_bin \
  -o xiaozhi-ai-baseboard-v1-merged-binary.bin \
  --flash_mode dio --flash_freq 80m --flash_size 16MB \
  0x0 bootloader/bootloader.bin \
  0x8000 partition_table/partition-table.bin \
  0xd000 ota_data_initial.bin \
  0x20000 xiaoling_v2.2.5.bin \
  0x900000 split_resources/tone.bin \
  0xa00000 split_resources/emoji.bin \
  0xb00000 split_resources/wake_word.bin \
  0xc00000 split_resources/respak.bin
```

---

## 六、烧录

### 6.1 整片烧录（推荐，首次或换分区表）

```bash
python -m esptool --chip esp32s3 -b 460800 \
  --before default_reset --after hard_reset \
  write_flash 0x0 xiaozhi-ai-baseboard-v1-merged-binary.bin
```

### 6.2 只刷应用分区（保留 Wi-Fi / NVS）

```bash
python -m esptool --chip esp32s3 -b 460800 \
  --before default_reset --after hard_reset \
  write_flash 0x20000 xiaoling_v2.2.5_ota.bin
```

### 6.3 串口监视

```bash
idf.py -p COMx monitor
```

退出：`Ctrl+]`。

> 本板 `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`，用 DevKit 的 USB 数据线接电脑即可看到串口；只有充电线不会出现 COM 口。

---

## 七、分区表（16 MB）

| 分区 | 偏移 | 大小 |
| --- | --- | --- |
| `nvs` | `0x9000` | `0x4000` |
| `otadata` | `0xd000` | `0x2000` |
| `phy_init` | `0xf000` | `0x1000` |
| `ota_0` | `0x20000` | `0x470000` |
| `ota_1` | `0x670000` | `0x470000` |
| `tone` | `0x900000` | 1 MB |
| `emoji` | `0xa00000` | 1 MB |
| `wake_word` | `0xb00000` | 1 MB |
| `respak` | `0xc00000` | `0x37e000` |
| `miniapp_src` | `0xf7e000` | `0x82000` |

分区定义见 [`partitions/v2/16m.csv`](partitions/v2/16m.csv)。

---

## 八、项目结构

| 路径 | 说明 |
| --- | --- |
| `main/` | 应用、音频、显示、连接、OTA、MCP、板级实现 |
| `main/boards/xiaozhi-ai-baseboard-v1/` | 本硬件板型：引脚、屏幕、音频、按键 |
| `main/ui/screens/home/` | 首页仪表盘、天气服务、月历 |
| `main/ui/fonts/` | 44 px 时钟字体、32 px 温度字体（未压缩） |
| `components/` | 本地组件 |
| `partitions/` | 分区表 |
| `scripts/` | 发布、资源打包、转换工具 |
| `docs/` | 架构、协议、配网、MCP、板型文档 |
| `releases/` | 发布产物（不参与固件编译） |

更细的移植说明见 [`docs/PORTING.md`](docs/PORTING.md)。

---

## 九、已知限制

1. 只验证了 `XIAOZHI AI BASEBOARD V1 + ESP32-S3-DevKitC-1 N16R8` 这一套硬件。
2. 无触摸、无摄像头、无 SD 卡、无电池管理，相关上游功能不可用或被裁剪。
3. BOOT 是唯一功能键；双击间隔约 0.4 秒，太慢会被识别为两次单击。
4. 公网 IP 定位只到城市/区县，且受运营商出口、代理、VPN 影响；本版用 60 km 漂移阈值回退丹阳。
5. 天气默认走明文 HTTP 以避免校时/证书问题；对安全要求高的网络可自行改回 HTTPS。
6. 首次开机需要 10～20 秒完成联网、校时和天气拉取；期间显示“获取中”。
7. 发布固件内部版本仍是 `2.2.5`，GitHub Release 标记为 `v1.0.0`，两者对应关系见 Release 说明。

---

## 十、许可与致谢

- 许可证：MIT，见 [`LICENSE`](LICENSE)。
- 上游：78/xiaozhi-esp32 及小聆 AI 固件生态。
- 本仓库二次修改：板级移植、240×240 首页、天气定位、BOOT 交互、稳定性修复。
- 感谢上游所有贡献者。

如果你要二次分发，请保留 `LICENSE` 中的原始版权声明，并在 README 或 NOTICE 中注明上游来源。
