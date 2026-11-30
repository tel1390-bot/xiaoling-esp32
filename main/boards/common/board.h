#ifndef BOARD_H
#define BOARD_H

#include <http.h>
#include <web_socket.h>
#include <mqtt.h>
#include <udp.h>
#include <string>
#include <functional>
#include <network_interface.h>
#include <driver/gpio.h>
#include <cstdint>
#include <memory>

#include "led/led.h"
#include "backlight.h"
#include "camera.h"
#include "image_fetcher.h"
#include "sd_card/sd_card_config.h"

/**
 * Network events for unified callback
 */
enum class NetworkEvent {
    Scanning,              // Network is scanning (WiFi scanning, etc.)
    Connecting,            // Network is connecting (data: SSID/network name)
    Connected,             // Network connected successfully (data: SSID/network name)
    Disconnected,          // Network disconnected
    WifiConfigModeEnter,   // Entered WiFi configuration mode
    WifiConfigModeExit,    // Exited WiFi configuration mode
    // Cellular modem specific events
    ModemDetecting,        // Detecting modem (baud rate, module type)
    ModemErrorNoSim,       // No SIM card detected
    ModemErrorRegDenied,   // Network registration denied
    ModemErrorInitFailed,  // Modem initialization failed
    ModemErrorTimeout      // Operation timeout
};

// Power save level enumeration
enum class PowerSaveLevel {
    LOW_POWER,    // Maximum power saving (lowest power consumption)
    BALANCED,     // Medium power saving (balanced)
    PERFORMANCE,  // No power saving (maximum power consumption / full performance)
};

// Network event callback type (event, data)
// data contains additional info like SSID for Connecting/Connected events
using NetworkEventCallback = std::function<void(NetworkEvent event, const std::string& data)>;

void* create_board();
class AudioCodec;
class Display;
class McpServer;
class LvglImage;

// 板级音频输入调优：不同麦克风的灵敏度、供电和安装位置差异很大，由此让
// 具体板型覆盖公共增益策略，避免把正常说话推到削波而降低云端识别率。
struct AudioInputTuning {
    // 进入 AFE/唤醒前对麦克风 PCM 的固定倍率；-1 表示沿用公共策略。
    int32_t mic_pcm_gain = -1;
    // 唤醒支路（AFE 输出 → MicroWakeWord）的固定倍率；-1 表示不额外放大。
    // 唤醒模型是在特定输入电平上训练的，和上行 ASR 的增益需求不同。
    int32_t wake_pcm_gain = -1;
    // AFE 输出到 Opus 编码前的固定倍率；-1 表示沿用公共策略。
    int32_t uplink_pcm_gain = -1;
    // 上行轻量 AGC 的目标 RMS（16-bit 满刻度 32768）；0 表示公共默认。
    float uplink_agc_target_rms = 0.0f;
    // AGC 允许的最大补偿倍率；0 表示公共默认。
    float uplink_agc_max_gain = 0.0f;
    // AGC 噪声门限 RMS；0 表示公共默认。
    float uplink_agc_min_rms = 0.0f;
};

class Board {
private:
    Board(const Board&) = delete; // 禁用拷贝构造函数
    Board& operator=(const Board&) = delete; // 禁用赋值操作

protected:
    Board();
    std::string GenerateUuid();

    // 软件生成的设备唯一标识
    std::string uuid_;

public:
    static Board& GetInstance() {
        static Board* instance = static_cast<Board*>(create_board());
        return *instance;
    }

    virtual ~Board() = default;
    virtual std::string GetBoardType() = 0;
    virtual std::string GetUuid() { return uuid_; }
    virtual Backlight* GetBacklight() { return nullptr; }
    virtual Led* GetLed();
    virtual AudioCodec* GetAudioCodec() = 0;
    // 板级音频输入调优，默认沿用公共策略。
    virtual AudioInputTuning GetAudioInputTuning() const { return {}; }
    // 未提供配置的版型不启用 SPI SD 卡服务。
    virtual const SdSpiCardConfig* GetSdCardConfig() { return nullptr; }
    // TF 卡与 LCD 共用 SPI 总线的版型应返回 true，让播放器避开显示任务所在核心。
    virtual bool IsSdCardSpiSharedWithDisplay() const { return false; }
    virtual bool GetTemperature(float& esp32temp);
    virtual Display* GetDisplay();
    virtual const char* GetDisplayShape() const;
    virtual Camera* GetCamera();
#if CONFIG_LSPLATFORM
    virtual ImageFetcher* GetImageFetcher();
    virtual std::unique_ptr<LvglImage> GetProvisioningQRCode(std::string& message) {
        (void)message;
        return nullptr;
    }
#endif // CONFIG_LSPLATFORM
    virtual NetworkInterface* GetNetwork() = 0;
    virtual void StartNetwork() = 0;
    virtual void SetNetworkEventCallback(NetworkEventCallback callback) { (void)callback; }
    virtual const char* GetNetworkStateIcon() = 0;
    virtual bool GetBatteryLevel(int &level, bool& charging, bool& discharging);
    virtual std::string GetSystemInfoJson();
    virtual void SetPowerSaveLevel(PowerSaveLevel level) = 0;
    virtual std::string GetBoardJson() = 0;
    virtual std::string GetDeviceStatusJson() = 0;

    // Register MCP tools that are specific to this hardware variant. Common
    // tools are registered by Application before this hook is called.
    virtual void RegisterMcpTools(McpServer& server) { (void)server; }

    // Board input is published by the hardware implementation and interpreted
    // by Application.  These hooks keep the application independent of a
    // concrete WiFi/dual-network board when it needs to request a network
    // action in response to a button event.
    virtual bool EnterNetworkConfigMode() { return false; }
    virtual void SwitchNetworkType() {}

private:
#if CONFIG_LSPLATFORM
    ImageFetcher* image_fetcher_ = nullptr;
#endif // CONFIG_LSPLATFORM
};

#define DECLARE_BOARD(BOARD_CLASS_NAME) \
void* create_board() { \
    return new BOARD_CLASS_NAME(); \
}

#endif // BOARD_H
