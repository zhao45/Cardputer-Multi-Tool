#pragma once

#include <M5Cardputer.h>

#include "bit_pirate_common.h"
#include "bit_pirate_tool_host.h"
#include "builtin_tools.h"
#include "gpio_tool.h"
#include "i2c_tool.h"
#include "uart_tool.h"
#include "wired_tools.h"
#include "wireless_tools.h"

// Coordinator for the Cardputer-safe Bit Pirate feature set. Each hardware
// mode lives in its own stateful tool class and leases pins exclusively
// through PinManager so every exit enforces Hi-Z.
class BitPirateTools : public BitPirateToolHost {
public:
    explicit BitPirateTools(const AppConfig& config);

    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    // Returns true when the caller should leave Bit Pirate entirely.
    bool back();
    void draw(bool force = false) override;
    char* statusBuffer() override { return status_; }

private:
    enum class Mode : uint8_t {
        Menu,
        Gpio,
        I2c,
        Uart,
        HdUart,
        Pwm,
        Infrared,
        OneWire,
        TwoWire,
        Wifi,
        Bluetooth,
        AudioLed,
        Storage,
        Can,
        PinInfo,
    };

    void openMenuItem(uint8_t index);
    void cleanupMode();
    void pollMode();
    void releaseAllOwners();
    void drawMenu();

    const AppConfig& config_;
    PinManager pins_;
    GpioTool gpioTool_;
    I2cTool i2cTool_;
    UartTool uartTool_;
    PwmTool pwmTool_;
    OneWireTool oneWireTool_;
    TwoWireTool twoWireTool_;
    CanTool canTool_;
    WifiScanTool wifiTool_;
    BleScanTool bleTool_;
    InfraredTool infraredTool_;
    AudioLedTool audioLedTool_;
    StorageTool storageTool_;
    PinInfoTool pinInfoTool_;

    Mode mode_ = Mode::Menu;
    uint8_t menuIndex_ = 0;
    uint32_t lastDrawAt_ = 0;
    char status_[BitPirateToolHost::StatusBufferSize] = "Pins are safe";
};
