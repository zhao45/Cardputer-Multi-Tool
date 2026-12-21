#pragma once

#include <M5Cardputer.h>
#include <FS.h>
#include <OneWire.h>
#include <optional>

#include "bit_pirate_common.h"
#include "bit_pirate_tool_host.h"
#include "gpio_tool.h"
#include "i2c_tool.h"
#include "uart_tool.h"

// Deep module for the Cardputer-safe Bit Pirate feature set. App only sends
// input and asks the module to enter/leave; protocol state and cleanup stay
// private so every exit can enforce Hi-Z.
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
    enum class PwmKind : uint8_t { Pwm, Servo };
    enum class CanRunMode : uint8_t { ListenOnly, Normal };

    void openMenuItem(uint8_t index);
    void cleanupMode();
    void pollMode();

    void enterPwm();
    void tickPwm(const BitPirateInput& input);
    void applyPwm();
    void stopPwm();

    void enterInfrared();
    void tickInfrared(const BitPirateInput& input);
    void sendInfrared();

    void enterOneWire();
    void tickOneWire(const BitPirateInput& input);
    void scanOneWire();
    void pollOneWireScan();
    void startTemperatureRead();
    void finishTemperatureRead();

    void enterTwoWire();
    void tickTwoWire(const BitPirateInput& input);
    void pollTwoWire();
    void attachTwoWireMonitor();

    void enterWifi();
    void tickWifi(const BitPirateInput& input);
    void startWifiScan();
    void pollWifi();

    void enterBluetooth();
    void tickBluetooth(const BitPirateInput& input);
    void startBleScan();
    void pollBluetooth();

    void enterAudioLed();
    void tickAudioLed(const BitPirateInput& input);
    void sampleMicrophone();
    void setDiagnosticLed(uint8_t index);

    void enterStorage();
    void tickStorage(const BitPirateInput& input);
    void inspectStorage();
    void pollStorage();

    void enterPinInfo();

    void enterCan();
    void tickCan(const BitPirateInput& input);
    void startCan();
    void stopCan();
    void pollCan();
    void transmitCanTestFrame();

    void drawMenu();
    void drawPwm();
    void drawInfrared();
    void drawOneWire();
    void drawTwoWire();
    void drawWifi();
    void drawBluetooth();
    void drawAudioLed();
    void drawStorage();
    void drawCan();
    void drawPinInfo();

    const AppConfig& config_;
    PinManager pins_;
    GpioTool gpioTool_;
    I2cTool i2cTool_;
    UartTool uartTool_;
    Mode mode_ = Mode::Menu;
    uint8_t menuIndex_ = 0;

    PwmKind pwmKind_ = PwmKind::Pwm;
    uint8_t pwmPin_ = BoardPins::GroveSdaRx;
    uint8_t pwmDuty_ = 50;
    uint8_t servoAngle_ = 90;
    uint8_t pwmFrequencyIndex_ = 2;
    bool pwmRunning_ = false;

    uint8_t irProtocol_ = 0;
    uint64_t irCode_ = 0x20DF10EFULL;
    uint8_t irBits_ = 32;

    uint8_t oneWireAddresses_[4][8]{};
    std::optional<OneWire> oneWireBus_;
    uint8_t oneWireCount_ = 0;
    uint8_t oneWireTotal_ = 0;
    bool oneWireScanActive_ = false;
    bool temperaturePending_ = false;
    uint32_t temperatureReadyAt_ = 0;
    float temperatureC_ = NAN;

    bool twoWireRunning_ = false;
    bool twoWireFallingEdge_ = false;
    uint32_t twoWireEdges_ = 0;
    uint32_t twoWireShift_ = 0;
    uint8_t twoWireBits_ = 0;

    char wifiSsid_[5][21]{};
    int8_t wifiRssi_[5]{};
    uint8_t wifiChannel_[5]{};
    bool wifiOpen_[5]{};
    uint8_t wifiCount_ = 0;
    bool wifiScanning_ = false;

    char bleName_[5][19]{};
    char bleAddress_[5][18]{};
    int8_t bleRssi_[5]{};
    uint8_t bleCount_ = 0;
    bool bleInitialized_ = false;
    bool bleScanning_ = false;

    uint16_t microphoneLevel_ = 0;
    uint8_t diagnosticLedIndex_ = 0;
    bool microphoneSampling_ = false;
    uint8_t microphoneQueueIndex_ = 0;
    uint8_t microphoneQueuedBuffers_ = 0;
    int16_t microphonePcm_[3][320]{};

    char storageEntry_[5][25]{};
    uint8_t storageEntryCount_ = 0;
    bool storageMounted_ = false;
    bool storageListing_ = false;
    File storageRoot_;
    uint64_t storageTotalBytes_ = 0;
    uint64_t storageUsedBytes_ = 0;

    uint8_t canRateIndex_ = 3;
    CanRunMode canRunMode_ = CanRunMode::ListenOnly;
    bool canRunning_ = false;
    uint32_t canRxCount_ = 0;
    uint32_t canLastId_ = 0;
    uint8_t canLastData_[8]{};
    uint8_t canLastLength_ = 0;

    uint32_t lastDrawAt_ = 0;
    char status_[BitPirateToolHost::StatusBufferSize] = "Pins are safe";
};
