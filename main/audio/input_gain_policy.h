#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// 上行轻量 AGC 参数。板型可在 config.h 中覆盖，由 AudioService 装入
// AudioInputTuning 后转换成这里的实际配置。
struct UplinkGainConfig {
    // AFE 输出后的固定倍率（1 = 不额外放大）。
    int32_t fixed_gain = 3;
    // 目标 RMS（16-bit 满刻度 32768 为 0 dBFS）。
    float target_rms = 4000.0f;
    // 固定倍率之上允许再补的最大倍率。
    float max_gain = 2.0f;
    // 低于该 RMS 视为底噪，不再提升。
    float min_rms = 1000.0f;
};

// 带参考声道的 S3 codec 通常已提供较高模拟增益；其它板型保留原有 x5。
// 具体板型可用 Board::GetAudioInputTuning() 覆盖本策略。
inline constexpr int32_t SelectMicrophonePcmGain(bool esp32s3, bool has_reference) {
    return esp32s3 && has_reference ? 2 : 5;
}

// 只放大麦克风，参考声道不参与；双 MIC 且无参考声道时两路一致处理。
inline size_t AmplifyMicrophonePcm(std::vector<int16_t>& pcm, size_t channels,
                                   bool has_reference, int32_t gain) {
    if (channels == 0 || (has_reference && channels == 1) || gain == 1) return 0;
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

// 唤醒支路增益：唤醒模型对输入电平敏感，模型推理对整帧缩放不敏感；这里用
// 整帧峰值限幅而不是逐点削波，避免把削波失真或爆音喂给唤醒模型。
inline size_t AmplifyWakePcm(std::vector<int16_t>& pcm, int32_t gain) {
    if (pcm.empty() || gain <= 1) return 0;
    int32_t peak = 0;
    for (const int16_t sample : pcm) {
        const int32_t magnitude = sample < 0 ? -static_cast<int32_t>(sample) : sample;
        if (magnitude > peak) peak = magnitude;
    }
    float effective = static_cast<float>(gain);
    if (peak > 0) {
        const float limit = 30000.0f / static_cast<float>(peak);
        if (effective > limit) effective = std::max(1.0f, limit);
    }
    size_t clipped = 0;
    for (int16_t& sample : pcm) {
        const int32_t amplified = static_cast<int32_t>(std::lround(sample * effective));
        if (amplified < INT16_MIN || amplified > INT16_MAX) ++clipped;
        sample = static_cast<int16_t>(std::clamp(
            amplified, static_cast<int32_t>(INT16_MIN), static_cast<int32_t>(INT16_MAX)));
    }
    return clipped;
}

// 上行增益：固定倍率 + 帧级 RMS 自适应补偿，并做峰值限幅。
// 正常说话不应被推到硬削波，否则云端 ASR 会把削波失真当成音节识别错。
// smoothed_gain 由调用方持有，避免实时编码与测试回放两个任务共享静态状态。
inline size_t AmplifyUplinkPcm(std::vector<int16_t>& pcm, const UplinkGainConfig& config,
                               float& smoothed_gain) {
    if (pcm.empty()) return 0;

    double energy = 0.0;
    int32_t peak = 0;
    for (const int16_t sample : pcm) {
        const double value = sample;
        energy += value * value;
        const int32_t magnitude = sample < 0 ? -static_cast<int32_t>(sample) : sample;
        if (magnitude > peak) peak = magnitude;
    }
    const float rms = static_cast<float>(std::sqrt(energy / pcm.size()));

    float target_gain = 1.0f;
    if (rms >= config.min_rms) {
        target_gain = std::clamp(config.target_rms / rms, 1.0f,
                                 std::max(1.0f, config.max_gain));
    }
    // 收增益要快（防削波），放增益要慢（避免停顿底噪被一下推高）。
    if (target_gain < smoothed_gain) {
        smoothed_gain = smoothed_gain * 0.4f + target_gain * 0.6f;
    } else {
        smoothed_gain = smoothed_gain * 0.9f + target_gain * 0.1f;
    }

    float gain = static_cast<float>(std::max<int32_t>(1, config.fixed_gain)) *
                 smoothed_gain;
    // 峰值限幅：留约 1.4 dB 余量，宁可整帧略降也不逐点削波。
    if (peak > 0) {
        const float limit = 28000.0f / static_cast<float>(peak);
        if (gain > limit) gain = std::max(1.0f, limit);
    }

    size_t clipped = 0;
    for (int16_t& sample : pcm) {
        const int32_t amplified = static_cast<int32_t>(std::lround(sample * gain));
        if (amplified < INT16_MIN || amplified > INT16_MAX) ++clipped;
        sample = static_cast<int16_t>(std::clamp(
            amplified, static_cast<int32_t>(INT16_MIN), static_cast<int32_t>(INT16_MAX)));
    }
    return clipped;
}
