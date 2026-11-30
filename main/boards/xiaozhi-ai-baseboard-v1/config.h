#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

/*
 * 小智 AI 方形底板 V1（PCB 丝印：XIAOZHI AI BASEBOARD V1，65.4 x 78.6 mm）
 *
 * 底板上没有主控芯片：ESP32-S3-DevKitC-1（44 pin，2x22 排针，N16R8）
 * 通过 H6/H7 + H8/H9 两组 2x22 排母插在底板上，底板再通过下列排针
 * 连接 ST7789 1.54" 240x240 屏、INMP441 麦克风、MAX98357A 功放。
 *
 * 引脚来自 Gerber / 飞针测试网表（FlyingProbeTesting.json）反推，
 * 与仓库内 bread-compact-wifi-lcd 的接线完全一致。
 */

/* ---------- 音频：INMP441（I2S 麦克风）+ MAX98357A（I2S 功放） ---------- */
#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 16000

/*
 * INMP441 是数字麦克风，94 dB SPL 时约 -26 dBFS，灵敏度远高于模拟 codec，
 * 公共策略里的 x5 前置增益 + x3 上行增益会把正常距离说话推到硬削波，
 * 云端 ASR 会把削波失真当成音节识别错。这里改用：AFE 前 x1，上行 x1，
 * 只保留轻量自适应补偿，正常说话约 -20 dBFS RMS。
 * 可在串口 shell 用 `test gain <mic> <uplink>` 临时调整验证。
 */
#define AUDIO_MIC_PCM_GAIN          1
#define AUDIO_UPLINK_PCM_GAIN       1
#define AUDIO_UPLINK_AGC_TARGET_RMS 3000.0f
#define AUDIO_UPLINK_AGC_MAX        4.0f
#define AUDIO_UPLINK_AGC_MIN_RMS    200.0f

/*
 * 唤醒支路单独补偿：MicroWakeWord 模型（0.85 阈值 + 神经 VAD 双重判定）
 * 是在旧链路“AFE 前 x5”的电平上训练/调参的；AFE 前改成 x1 后唤醒分数
 * 掉了约 14 dB，导致唤醒成功率骤降。这里只给唤醒支路恢复 x5，
 * 不影响上行 ASR 的增益。可串口 `test gain <mic> <uplink> <wake>` 调整。
 */
#define AUDIO_WAKE_PCM_GAIN         5

// 麦克风和功放各用一组 I2S（Simplex），不是共用 BCLK/WS 的 Duplex 接法
#define AUDIO_I2S_METHOD_SIMPLEX

#ifdef AUDIO_I2S_METHOD_SIMPLEX
// INMP441：WS -> IO4，SCK -> IO5，SD -> IO6（L/R 接地选左声道）
#define AUDIO_I2S_MIC_GPIO_WS   GPIO_NUM_4
#define AUDIO_I2S_MIC_GPIO_SCK  GPIO_NUM_5
#define AUDIO_I2S_MIC_GPIO_DIN  GPIO_NUM_6
// MAX98357A：DIN -> IO7，BCLK -> IO15，LRC -> IO16（SD 接 3V3，GAIN 接地）
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_7
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_15
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_16
#else
#define AUDIO_I2S_GPIO_WS   GPIO_NUM_4
#define AUDIO_I2S_GPIO_BCLK GPIO_NUM_5
#define AUDIO_I2S_GPIO_DIN  GPIO_NUM_6
#define AUDIO_I2S_GPIO_DOUT GPIO_NUM_7
#endif

/* ---------- 按键 / 指示灯 ---------- */
// 底板上没有独立按键，使用 DevKitC-1 板载 BOOT 键（GPIO0）
#define BOOT_BUTTON_GPIO        GPIO_NUM_0
#define VOLUME_UP_BUTTON_GPIO   GPIO_NUM_NC
#define VOLUME_DOWN_BUTTON_GPIO GPIO_NUM_NC
#define TOUCH_BUTTON_GPIO       GPIO_NUM_NC
// DevKitC-1 板载 WS2812 RGB 指示灯
#define BUILTIN_LED_GPIO        GPIO_NUM_48

/* ---------- 显示：ST7789 1.54" 240x240（SPI） ---------- */
#define DISPLAY_MOSI_PIN      GPIO_NUM_47
#define DISPLAY_CLK_PIN       GPIO_NUM_21
#define DISPLAY_DC_PIN        GPIO_NUM_40
#define DISPLAY_RST_PIN       GPIO_NUM_45
#define DISPLAY_CS_PIN        GPIO_NUM_41
#define DISPLAY_BACKLIGHT_PIN GPIO_NUM_42

#define DISPLAY_WIDTH   240
#define DISPLAY_HEIGHT  240
#define DISPLAY_MIRROR_X false
#define DISPLAY_MIRROR_Y false
#define DISPLAY_SWAP_XY false
#define DISPLAY_INVERT_COLOR true
#define DISPLAY_RGB_ORDER LCD_RGB_ELEMENT_ORDER_RGB
#define DISPLAY_OFFSET_X 0
#define DISPLAY_OFFSET_Y 0
#define DISPLAY_BACKLIGHT_OUTPUT_INVERT false
#define DISPLAY_SPI_MODE 0
#define DISPLAY_SPI_SCLK_HZ (40 * 1000 * 1000)

#endif // _BOARD_CONFIG_H_
