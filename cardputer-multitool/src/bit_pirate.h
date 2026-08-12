#pragma once

#include <Arduino.h>
#include <FS.h>
#include <OneWire.h>
#include <Wire.h>
#include <optional>

#include <app_config.h>
#include <board_pins.h>

// One edge-triggered Cardputer keyboard event delivered to BitPirateTools.
struct BitPirateInput {
    char key = 0;
    bool enter = false;
    bool tab = false;
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
};

// Exclusive owner of a Cardputer pin while a Bit Pirate mode is active.
enum class PinOwner : uint8_t {
    Free,
    Gpio,
    I2c,
    Uart,
    HdUart,
    Pwm,
    OneWire,
    TwoWire,
    Infrared,
    Storage,
    Diagnostics,
    Can,
};

// Owns every pin transition made by Bit Pirate. Generic tools may only use the
// exposed Grove pins. Dedicated owners can additionally acquire their matching
// built-in Cardputer peripheral pins.
class PinManager {
public:
    PinManager();
    bool acquire(uint8_t pin, PinOwner owner);
    void release(uint8_t pin, PinOwner owner);
    void releaseAll(PinOwner owner);
    bool isAvailable(uint8_t pin, PinOwner owner) const;
    const char* description(uint8_t pin) const;
    bool setInput(uint8_t pin, PinOwner owner, bool pullUp = false, bool pullDown = false);
    bool setOutput(uint8_t pin, PinOwner owner, bool high = false);
    bool write(uint8_t pin, PinOwner owner, bool high);
    bool read(uint8_t pin, PinOwner owner, bool& high) const;

private:
    bool isAllowed(uint8_t pin, PinOwner owner) const;
    PinOwner owners_[49]{};
};

// Deep module for the Cardputer-safe Bit Pirate feature set. App only sends
// input and asks the module to enter/leave; protocol state and cleanup stay
// private so every exit can enforce Hi-Z.
class BitPirateTools {
public:
    explicit BitPirateTools(const AppConfig& config) : config_(config) {}

    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    // Returns true when the caller should leave Bit Pirate entirely.
    bool back();
    void draw(bool force = false);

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
    enum class GpioMode : uint8_t { Input, PullUp, PullDown, Output };
    enum class PwmKind : uint8_t { Pwm, Servo };
    enum class I2cField : uint8_t { Address, Register, Value };
    enum class CanRunMode : uint8_t { ListenOnly, Normal };

    void openMenuItem(uint8_t index);
    void cleanupMode();
    void pollMode();

    void enterGpio();
    void tickGpio(const BitPirateInput& input);
    const char* gpioModeLabel() const;
    void measureGpioPulse();
    void pollGpioPulse();
    void stopGpioPulse();

    void enterI2c();
    void tickI2c(const BitPirateInput& input);
    void startI2cScan();
    void scanNextAddress();
    void adjustI2cField(int delta);
    void restartI2c();
    void readI2cRegister();
    void writeI2cRegister();

    void enterUart(bool halfDuplex);
    void tickUart(const BitPirateInput& input, bool halfDuplex);
    void pollUart();
    void restartUart(bool halfDuplex);
    void sendUartLine(bool halfDuplex);
    void finishHalfDuplexTransmit();
    void appendSerial(char value);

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
    void drawGpio();
    void drawI2c();
    void drawUart(bool halfDuplex);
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
    Mode mode_ = Mode::Menu;
    uint8_t menuIndex_ = 0;

    GpioMode gpioMode_ = GpioMode::Input;
    uint8_t gpioPin_ = BoardPins::GroveSdaRx;
    bool gpioValue_ = false;
    uint16_t gpioAnalog_ = 0;
    uint32_t gpioPulseUs_ = 0;
    bool gpioPulseActive_ = false;
    uint32_t gpioPulseDeadline_ = 0;

    bool scanActive_ = false;
    uint8_t scanAddress_ = 0x08;
    uint8_t found_[16]{};
    uint8_t foundCount_ = 0;
    uint8_t foundTotal_ = 0;
    I2cField i2cField_ = I2cField::Address;
    uint8_t i2cAddress_ = 0x3C;
    uint8_t i2cRegister_ = 0x00;
    uint8_t i2cValue_ = 0x00;
    uint8_t i2cRead_[8]{};
    uint8_t i2cReadCount_ = 0;
    uint8_t i2cReadLength_ = 8;
    uint32_t i2cFrequency_ = 100000;
    uint32_t i2cScanStartedAt_ = 0;

    char serialInput_[49]{};
    size_t serialInputLength_ = 0;
    char serialOutput_[129]{};
    size_t serialOutputLength_ = 0;
    uint8_t uartBaudIndex_ = 7;
    bool halfDuplexTransmitting_ = false;
    uint32_t halfDuplexRxAt_ = 0;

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
    char status_[80] = "Pins are safe";
};
