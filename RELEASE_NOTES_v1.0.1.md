# v1.0.1 音频输入增益修复（固件 2.2.5 + 音频修复）

## 问题

实机反馈：语音识别率不高，经常听错或听不清用户说话。

## 根因

公共音频策略对“无参考声道”的板型使用：进入 AFE 前对麦克风 PCM ×5，
上行 Opus 编码前再 ×3，且帧 RMS ≥ 1000 时还会再补最多 ×2，合计 15～30 倍固定放大。

INMP441 是数字麦克风，94 dB SPL 时约 -26 dBFS；正常 30 cm 距离说话（约 74 dB SPL）
经 `NoAudioCodec::Read` 的 `>>12` 换算后约 -22 dBFS RMS。再放大 15 倍到约 -8 dBFS RMS，
峰值必然进入 int16 硬削波，云端 ASR 收到的是削波失真，识别率随之下降。

## 改动

- `main/boards/common/board.h`：新增 `AudioInputTuning` 与 `Board::GetAudioInputTuning()`
  钩子，允许板型覆盖公共增益策略（默认行为不变）。
- `main/boards/xiaozhi-ai-baseboard-v1/config.h`：本板改为 AFE 前 ×1、上行固定 ×1，
  AGC 目标 -20.7 dBFS、最多补 12 dB、噪声门限 RMS 200。
- `main/audio/input_gain_policy.h`：上行 AGC 增加峰值限幅；平滑状态改由调用方持有，
  避免实时编码与测试回放两个任务共用静态状态。
- `main/audio/audio_service.(h/cc)`：按板级调优计算增益；新增运行时增益覆盖接口；
  启动日志打印实际生效的输入增益。
- `main/shell/cmd/test.cc`：新增 `test gain [mic] [uplink]` 串口命令。
- 板型 README：补充增益标定说明和音频自检方法。

## 验证

- ESP-IDF 5.4.4 编译通过；应用镜像 4,462,960 字节（ota_0 分区 4,544K，占用约 95.9%）。
- 固件内已确认包含 `音频输入增益`、`输入增益覆盖`、`test gain` 等新增字符串。

## 烧录

新板整片（推荐，含分区表与资源）：

```bash
python -m esptool --chip esp32s3 -b 460800 \
  --before default_reset --after hard_reset \
  write_flash 0x0 xiaozhi-ai-baseboard-v1-merged-binary-v1.0.1.bin
```

只更新应用（保留 Wi-Fi / NVS，偏移 0x20000）：

```bash
python -m esptool --chip esp32s3 -b 460800 \
  --before default_reset --after hard_reset \
  write_flash 0x20000 xiaoling_v2.2.5_ota_audiofix.bin
```

## 附件

| 文件 | 大小 | SHA-256 |
| --- | --- | --- |
| `xiaozhi-ai-baseboard-v1-merged-binary-v1.0.1.bin` | 14.4 MB | `82E8144490DA7101B7571F84E7B3F163CAE7EC94AB3E565F4A19469E28C26340` |
| `xiaoling_v2.2.5_ota_audiofix.bin` | 4.26 MB | `E2243FD32A8AFD71B6FF523D2B71703C92BCEDDA9AD73C4AC7A1F98AA2913EE8` |
| `v2.2.5_xiaozhi-ai-baseboard-v1-audiofix.zip` | 7.61 MB | `59674F926423177E0F6BC59F0C7DE4C7E3917BC5BD6DDCB4C61D9558AA2A07B0` |

## 实机检查

1. 串口启动日志应出现：`音频输入增益: mic_pcm=1, uplink=1（板级调优生效）`。
2. 正常距离（20～50 cm）说话，识别率应明显改善；若仍偏轻可尝试 `test gain 1 2`
   （上行更激进），偏大声/环境安静时可用 `test gain 1 1` 恢复默认。
3. `test gain` 可随时查看覆盖值与实际生效值；`test audio start` / `test audio stop`
   会录制 10 秒并做 A/B 回放，同时打印 ADC 电平、覆盖率和削波比例。
4. 如果某个运行时增益组合明显更好，把对应固定倍率写回板型 `config.h` 即可长期生效。

## 回退

整套音频链路的公共策略没有被修改，其它板型行为不变。若需回退本板增益，
在 `main/boards/xiaozhi-ai-baseboard-v1/config.h` 中把
`AUDIO_MIC_PCM_GAIN` / `AUDIO_UPLINK_PCM_GAIN` 改回 `-1`（或不定义）即可恢复公共策略。
