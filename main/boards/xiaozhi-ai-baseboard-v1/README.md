# 小智 AI 方形底板 V1（XiaoZhi AI Baseboard V1）

本板型适配 **XIAOZHI AI BASEBOARD V1**（PCB 丝印，65.4 × 78.6 mm，2 层 FR-4）
+ **ESP32-S3-DevKitC-1（N16R8，44 pin / 2×22 排针）** 的组合硬件。

底板本身不含主控：DevKitC-1 通过板上的 H6/H7、H8/H9 两组 2×22 排母插接，
底板再把 DevKit 的引脚分配给 ST7789 1.54" 屏、INMP441 麦克风和 MAX98357A 功放。

## 硬件组成

| 部件 | 型号 / 规格 | 说明 |
| --- | --- | --- |
| 主控 | ESP32-S3-DevKitC-1，N16R8（16 MB Flash + 8 MB Octal PSRAM） | 插在底板 2×22 排母上，需要 44 pin 版本 |
| 显示 | ST7789 1.54" IPS，240×240，SPI，8 pin | 接 H2 |
| 麦克风 | INMP441（I2S，2×3 排针） | 接 H4 / H5 |
| 功放 | MAX98357A（I2S，7 pin） | 接 H1，驱动板外扬声器 |
| 按键 | DevKitC-1 板载 BOOT 键（GPIO0） | 底板上没有独立按键 |
| 指示灯 | DevKitC-1 板载 WS2812 RGB 灯（GPIO48） | 底板上没有独立 LED |

底板不提供电池管理、摄像头、SD 卡、触摸或音量按键，本板型也不会向小应用声明这些能力。

## 引脚分配

引脚取自 PCB 的 Gerber 铜层与飞针测试网表（`FlyingProbeTesting.json` 中每个焊盘的
`NET_NAME`），并与仓库内 `bread-compact-wifi-lcd` 的接线核对一致。

| 功能 | 信号 | ESP32-S3 GPIO | 底板排针 |
| --- | --- | --- | --- |
| 屏幕 | SPI MOSI (SDA) | GPIO47 | H2 |
| 屏幕 | SPI SCLK (SCL) | GPIO21 | H2 |
| 屏幕 | CS | GPIO41 | H2 |
| 屏幕 | DC | GPIO40 | H2 |
| 屏幕 | RST | GPIO45 | H2 |
| 屏幕 | BLK 背光 | GPIO42 | H2 |
| 麦克风 | I2S WS | GPIO4 | H4 |
| 麦克风 | I2S SCK | GPIO5 | H4 |
| 麦克风 | I2S SD (DIN) | GPIO6 | H5 |
| 功放 | I2S DIN (DOUT) | GPIO7 | H1 |
| 功放 | I2S BCLK | GPIO15 | H1 |
| 功放 | I2S LRC (WS) | GPIO16 | H1 |
| 按键 | BOOT | GPIO0 | DevKit 板载 |
| 指示灯 | WS2812 | GPIO48 | DevKit 板载 |

供电：底板 5V / 3V3 / GND 由 DevKit 的 5V、3V3、GND 引脚引入，屏幕、麦克风、功放
都由底板 3V3 供电（MAX98357A 的 SD 接 3V3 使能、GAIN 接地）。

## 与丝印不一致的地方

底板 LCD 排针第 5 个焊盘的丝印写的是 `IO48`，但飞针网表和铜层实际连接的是
**GPIO45**，同时 `IO48` 在 DevKit 排针上另有对应焊盘。本板型按实际铜层使用
GPIO45 作为屏幕 RST。GPIO45 是 ESP32-S3 的启动 strapping 引脚（VDD_SPI 电压选择），
DevKitC-1 上已有默认下拉，实际使用中屏幕 RST 只在启动后由固件驱动。

## 编译与烧录

ESP-IDF 版本要求见仓库 [AGENTS.md](../../../AGENTS.md)（ESP-IDF 5.4.4，Python 3.10+）。
在仓库根目录执行：

```sh
# 推荐：自动设置 target、Flash/PSRAM 配置并打包
python scripts/release.py xiaozhi-ai-baseboard-v1

# 或手动
idf.py -DBOARD_TYPE=xiaozhi-ai-baseboard-v1 set-target esp32s3
idf.py menuconfig          # Xiaoling Device -> Board Type -> XiaoZhi AI Baseboard V1
idf.py build
idf.py -p <串口> flash monitor
```

产物位于 `releases/`（`merged-binary.bin` 可从 0x0 整包烧录）。首次烧录或分区表变化时
需要完整烧录应用、分区表和资源分区，详见 [SDK 配置说明](../../../docs/xiaoling.md)。

## 按键行为（v2.2.5 起）

| 操作 | 行为 |
| --- | --- |
| 单击 BOOT | 进入 / 结束对话，语音唤醒同时保留 |
| 快速双击 BOOT | 时间天气页 ↔ 日历页切换 |
| 开机 `kDeviceStateStarting` 时单击 | 进入 Wi-Fi 配置模式 |

双击间隔约 0.4 秒；两次太慢会被识别成两次单击。主题只按时间自动切换，不再提供手动切主题按键。

## 音频输入增益与识别率调优（v1.0.1 起）

INMP441 是数字麦克风，灵敏度较高（94 dB SPL 时约 -26 dBFS），公共增益策略
（进入 AFE 前 ×5、上行固定 ×3）会把正常距离说的话推入硬削波，云端 ASR 会把
削波失真当音节识别错，表现就是“听不清 / 总听错”。本板型已在 `config.h` 中
按麦克风重新标定：

| 宏 | 值 | 含义 |
| --- | --- | --- |
| `AUDIO_MIC_PCM_GAIN` | 1 | 进入 AFE/唤醒前不放大 |
| `AUDIO_WAKE_PCM_GAIN` | 5 | 只对唤醒支路补偿（MicroWakeWord 模型训练电平） |
| `AUDIO_UPLINK_PCM_GAIN` | 1 | AFE 输出到 Opus 的固定增益 |
| `AUDIO_UPLINK_AGC_TARGET_RMS` | 3000 | 轻量 AGC 目标 ≈ -20.7 dBFS |
| `AUDIO_UPLINK_AGC_MAX` | 4 | 安静/离得远时最多再补 12 dB |
| `AUDIO_UPLINK_AGC_MIN_RMS` | 200 | 低于该 RMS 视为底噪，不再提升 |

唤醒支路与上行 ASR 的增益需求不同：MicroWakeWord 模型（0.85 阈值 + 神经 VAD
双重判定）是在旧链路“AFE 前 ×5”的电平上训练的，因此唤醒副本单独恢复 ×5；
它不会影响上行 ASR。若唤醒仍然偏难、或误唤醒偏多，可以调整
`AUDIO_WAKE_PCM_GAIN`（3~8）。

串口 shell 可运行时对比（不写 NVS，重启恢复板级默认）：

```text
test gain              # 查看覆盖值与实际生效值（mic/uplink/wake）
test gain 1 1 5        # 恢复板级默认
test gain 1 2 5        # 上行更激进，适合安静环境/离得远
test gain 1 1 8        # 唤醒更激进（唤醒仍偏难时）
test gain 1 1 3        # 唤醒更容易误触发时
```

`test audio start` / `test audio stop` 会录制 10 秒 AFE 输出并做 A/B 回放
（原始 PCM → 双提示音 → 上行增益 + 16 kbps Opus），同时打印 ADC 的
peak/DC/RMS、采集覆盖率、削波比例和 AFE 帧电平分位值，可用来判断麦克风采集
是否正常、增益是否合适。

## 首次上电检查

1. 屏幕方向：若显示上下颠倒，把 `config.h` 中 `DISPLAY_MIRROR_X` 和 `DISPLAY_MIRROR_Y`
   同时改为 `true`（240×240 方屏旋转 180°）；若左右/上下镜像，单独调整对应项。
2. 屏幕颜色：若偏色或反色，调整 `DISPLAY_INVERT_COLOR`（1.54" IPS 通常为 `true`）。
3. 音频：麦克风采集方向、扬声器音量由 MAX98357A 的 GAIN 引脚决定（底板已接地）。
4. 配网：开机状态按 BOOT 进入配网，或使用 BLE / 热点配网，详见
   [BluFi 配网](../../../docs/blufi.md)。

## 已知限制

- 底板上没有独立按键，只注册 BOOT 一个功能键；没有音量键、触摸和电池电量。
- 扬声器为单声道 I2S 功放输出，麦克风为单声道 INMP441（L/R 接地选左声道）。
- 该板型 OTA 通道标识为 `xiaozhi-ai-baseboard-v1`，不要用其他板型的固件覆盖。
