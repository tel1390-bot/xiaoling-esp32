# v1.0.0 首个移植适配版（固件 2.2.5）

这是本仓库清空旧历史后的**第一个正式发布版本**，对应固件内部版本 `2.2.5`。

## 来源

本仓库不是上游官方仓库，而是基于开源小聆 / 小智 AI ESP32 语音固件做的硬件移植与产品化适配：

- 原始项目：[78/xiaozhi-esp32](https://github.com/78/xiaozhi-esp32)
- 代码基线：在 xiaozhi-esp32 基础上扩展小聆平台能力的小聆 ESP32 固件
- 本仓库：[tel1390-bot/xiaoling-esp32](https://github.com/tel1390-bot/xiaoling-esp32)
- 许可证：MIT，原始版权归 Shenzhen Xinzhi Future Technology Co., Ltd. 与 Project Contributors

## 适配硬件

- XIAOZHI AI BASEBOARD V1
- ESP32-S3-DevKitC-1，N16R8（16 MB Flash + 8 MB Octal PSRAM）
- ST7789 1.54" 240×240 SPI 屏
- INMP441 I2S 麦克风
- MAX98357A I2S 功放
- BOOT = GPIO0，WS2812 = GPIO48

引脚与硬件细节见 `main/boards/xiaozhi-ai-baseboard-v1/README.md`。

## 本版功能

### 首页

- 240×240 时间天气页：44 px 大号时钟、日期、星期、丹阳天气、温度、最高/最低、天气图标动画、更新时间。
- 月历页：今天用深色圆角块 + 反白文字，高对比显示。
- 页面常驻，不再自动轮播。
- 主题按时间自动切换晨光 / 暖阳 / 夜幕。

### 交互

- BOOT 单击：进入 / 结束对话。
- BOOT 快速双击：时间天气页 ↔ 日历页切换。
- 语音唤醒“小凌小凌”保留。
- 对话结束自动回时间天气页。

### 天气

- 开机先用丹阳坐标出天气，3～8 秒可见，不再等 IP 定位。
- 百度企服区县级 IP 定位优先，可识别“丹阳市”。
- 定位偏离丹阳超过 60 km 时回退丹阳，避免运营商出口 IP 显示成南京。
- 天气走明文 HTTP，失败自动 HTTPS；失败原因上屏，20 秒重试。

### 稳定性与音频

- 修复字体 RLE 压缩导致的开机黑屏。
- 修复配网阶段内部 RAM 不足导致 BluFi 失败。
- 修复 OTA / 配网结束进入 idle 后首页空白。
- Opus 复杂度降到 3，加入轻量 RMS AGC。

## 烧录

整片（推荐，首次或换分区表）：

```bash
python -m esptool --chip esp32s3 -b 460800 \
  --before default_reset --after hard_reset \
  write_flash 0x0 xiaozhi-ai-baseboard-v1-merged-binary.bin
```

只刷应用（保留 Wi-Fi / NVS）：

```bash
python -m esptool --chip esp32s3 -b 460800 \
  --before default_reset --after hard_reset \
  write_flash 0x20000 xiaoling_v2.2.5_ota.bin
```

## 附件

| 文件 | 用途 | 大小 | SHA-256 |
| --- | --- | --- | --- |
| `xiaozhi-ai-baseboard-v1-merged-binary.bin` | 整片，0x0 烧录 | 15,101,952 | `671564659AB9D486E7B395BD0692D8E3429C7E5A4AC157DC0D6493596C623105` |
| `xiaoling_v2.2.5_ota.bin` | 应用，0x20000 烧录 | 4,461,248 | `2B03ADAE25FB1E51E19DE92322256CF6E46AFE829C203D80DD343211769C84C6` |
| `v2.2.5_xiaozhi-ai-baseboard-v1.zip` | 打包 | 7,976,689 | `10E47DBA8D405EA00CFB8B0BD04F621144904E4CFC8B9D728F7A6B555C6239C4` |

## 已知限制

- 只验证这一套硬件；无触摸、摄像头、SD 卡、电池管理。
- BOOT 是唯一功能键，双击间隔约 0.4 秒。
- 公网 IP 定位受运营商出口、代理、VPN 影响。
- 首次开机需 10～20 秒联网、校时、拉天气。
- 固件内部版本为 2.2.5，Release 标记为 v1.0.0，属正常映射。

## 升级提示

从旧版升级建议整片烧录一次，确保分区表、字体资源和应用版本一致。之后可用 0x20000 应用分区 OTA 保留 Wi-Fi 配置。
