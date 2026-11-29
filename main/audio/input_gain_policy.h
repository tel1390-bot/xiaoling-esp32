#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// 带参考声道的 S3 codec 通常已提供较高模拟增益；其它板型保留原有 x5。
inline constexpr int32_t SelectMicrophonePcmGain(bool esp32s3, bool has_reference) {
    return esp32s3 && has_reference ? 2 : 5;
}

// 只放大麦克风，参考声道不参与；双 MIC 且无参考声道时两路一致处理。
inline size_t AmplifyMicrophonePcm(std::vector<int16_t>& pcm, size_t channels,
                                   bool has_reference, int32_t gain) {
    if (channels == 0 || (has_reference && channels == 1)) return 0;
    const size_t microphones = channels - (has_reference ? 1 : 0);
    size_t clipped = 0;
    for (size_t base = 0; base < pcm.size(); base += channels) {
        for (size_t mic = 0; mic < microphones && base + mic < pcm.size(); ++mic) {
            const int32_t amplified = static_cast<int32_t>(pcm[base + mic]) * gain;
            if (amplified < INT16_MIN || amplified > INT16_MAX) ++clipped;
            pcm[base + mic] = static_cast<int16_t>(std::clamp(amplified,
                static_cast<int32_t>(INT16_MIN), static_cast<int32_t>(INT16_MAX)));
        }
    }
    return clipped;
}

// AFE/AEC 输出已拆分给唤醒旁路；仅对上行单声道 PCM 追加编码前增益。
// AGC 关闭时保持原 3 倍补偿；若以后启用 NS 后人声 AGC，需要降为 1 倍，
// 否则 AGC 输出会再次削波。
inline constexpr int32_t kUplinkPcmGain = 3;

// 轻量软件 AGC：不创建任务、不占 12KB 栈，只根据每帧 RMS 在 1.0~2.0 倍
// 之间平滑调整。安静说话最多补 6 dB，正常/大声说话不额外放大，避免把
// 底噪和削波一起推高。这替代了 v2.2.0 里会挤爆配网内存的 esp_agc。
inline size_t AmplifyUplinkPcm(std::vector<int16_t>& pcm) {
    if (pcm.empty()) return 0;

    double energy = 0;
    for (int16_t sample : pcm) {
        const double value = sample;
        energy += value * value;
    }
    const float rms = static_cast<float>(std::sqrt(energy / pcm.size()));

    static float smoothed_gain = 1.0f;
    float target_gain = 1.0f;
    // RMS 低于约 -30 dBFS 视作环境底噪，不提升；1k~4k 之间线性补到最多 2 倍。
    if (rms >= 1000.0f) {
        target_gain = std::clamp(4000.0f / rms, 1.0f, 2.0f);
    }
    smoothed_gain = smoothed_gain * 0.75f + target_gain * 0.25f;

    const float gain = static_cast<float>(kUplinkPcmGain) * smoothed_gain;
    size_t clipped = 0;
    for (int16_t& sample : pcm) {
        const int32_t amplified = static_cast<int32_t>(std::lround(sample * gain));
        if (amplified < INT16_MIN || amplified > INT16_MAX) ++clipped;
        sample = static_cast<int16_t>(
            std::clamp(amplified, static_cast<int32_t>(INT16_MIN),
                       static_cast<int32_t>(INT16_MAX)));
    }
    return clipped;
}
