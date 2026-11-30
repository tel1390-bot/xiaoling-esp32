# v1.0.2 唤醒支路增益修复（提升唤醒成功率）

## 问题

v1.0.1 修好语音识别后，实机反馈：**唤醒词唤醒成功率很低**（语音识别正常）。

## 根因

唤醒和上行 ASR 共用同一条 AFE 输出：

```
MIC -> AFE(NS/VAD) -> 唤醒支路(MicroWakeWord + 神经VAD)
                   -> 上行 AGC -> Opus -> 云端 ASR
```

v1.0.1 为了解决 ASR 削波问题，把“AFE 前麦克风增益”从 ×5 降到了 ×1。
但唤醒模型（`xiaolingxiaoling.tflite`，判定条件为唤醒模型滑动平均 > 0.85
**且** 神经 VAD 也判定有声）是在旧链路 ×5 电平上训练/调参的；降增益后
唤醒支路信号低了约 14 dB，模型分数和 VAD 概率都够不到阈值，所以唤醒率骤降。

## 改动

- `AudioInputTuning` 新增 `wake_pcm_gain`，只对“AFE 输出 → 唤醒模型”的副本
  单独补偿，不影响上行 ASR。
- 本板 `config.h` 新增 `AUDIO_WAKE_PCM_GAIN 5`：唤醒支路恢复 ×5（与旧链路一致）。
- 唤醒补偿带整帧峰值限幅（不逐点削波，避免失真样本进入模型）。
- 启动日志会打印 `mic_pcm / uplink / wake` 三路实际增益。
- 串口 shell 的 `test gain` 支持第三路唤醒增益：
  `test gain <mic> <uplink> [wake]`（-1 = 板级默认，范围 -1..8）。

## 验证

- ESP-IDF 5.4.4 编译通过；应用镜像 4,463,568 字节（ota_0 448 K 余量）。
- 固件内已确认包含 `wake=%ld`、`wake_pcm_gain`、`test gain [mic] [uplink] [wake]`。

## 烧录（只刷应用，保留 Wi-Fi/NVS）

```bash
python -m esptool --chip esp32s3 -p COM3 -b 460800 \
  --before default_reset --after hard_reset \
  write_flash 0x20000 xiaoling_v2.2.5_ota_wakefix.bin
```

整片烧录（含分区表/资源，需重新配网）：

```bash
python -m esptool --chip esp32s3 -p COM3 -b 460800 \
  --before default_reset --after hard_reset \
  write_flash 0x0 xiaozhi-ai-baseboard-v1-merged-binary-v1.0.2.bin
```

## 附件

| 文件 | 大小 | SHA-256 |
| --- | --- | --- |
| `xiaozhi-ai-baseboard-v1-merged-binary-v1.0.2.bin` | 14.4 MB | `F9061C7C1289E729E2D68F33A224C02E5BC667AB859FB60C41829F64191177E1` |
| `xiaoling_v2.2.5_ota_wakefix.bin` | 4.26 MB | `78D663C6C19ED81E83E8B9F293839DE0140EED40B4FEC8E1C5BE0BDACB1F4BF6` |
| `v2.2.5_xiaozhi-ai-baseboard-v1-wakefix.zip` | 7.61 MB | `15A32E5022D4DF670FA0ED6D43ACDDD53A515BEADC62D95EA09537D90FAD0D07` |

## 实机检查

1. 启动日志应出现：`音频输入增益: mic_pcm=1, uplink=1, wake=5（板级调优生效）`
2. 正常距离（0.5～2 m）说“小聆小聆”，唤醒率应明显回升；同时语音识别不受影响。
3. 若唤醒仍然偏难：串口 `test gain 1 1 8` 可临时把唤醒增益提到 ×8；若误唤醒变多：
   `test gain 1 1 3`。找到合适值后写回 `config.h` 的 `AUDIO_WAKE_PCM_GAIN`。
4. 若 ×8 之后唤醒仍然不稳定，下一步可以调整唤醒模型阈值（当前
   `probability_cutoff=0.85`、`sliding_window_size=15`，在 `wake_word`
   资源分区里的 `xiaolingxiaoling.json`），需要同时更新资源分区；可再开一版处理。
5. 唤醒日志里会打印 `Wake VAD ACCEPT/REJECT ... wake_avg=..., vad_avg=...`，
   可以直接看出是唤醒模型分数不够还是神经 VAD 拒绝。
