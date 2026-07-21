#pragma once

#include <Arduino.h>
#include <Wire.h>

#include <app_config.h>
#include <board_pins.h>

enum class PinOwner : uint8_t {
    Free,
    Gpio,
    I2c,
    Uart,
};

class PinManager {
public:
    PinManager();
    bool acquire(uint8_t pin, PinOwner owner);
    void release(uint8_t pin, PinOwner owner);
    void releaseAll(PinOwner owner);
    bool isAvailable(uint8_t pin) const;
    const char* description(uint8_t pin) const;
    bool setInput(uint8_t pin, PinOwner owner, bool pullUp = false);
    bool setOutput(uint8_t pin, PinOwner owner, bool high = false);
    bool write(uint8_t pin, PinOwner owner, bool high);
    bool read(uint8_t pin, PinOwner owner, bool& high) const;

private:
    PinOwner owners_[49]{};
};

class BitPirateTools {
public:
    explicit BitPirateTools(const AppConfig& config) : config_(config) {}

    void enter();
    void leave();
    void tick(char key, bool enterPressed);
    // Returns true when the caller should leave Bit Pirate entirely.
    bool back();
    void draw(bool force = false);

private:
    enum class Mode { Menu, Gpio, I2c, Uart };
    enum class GpioMode { Input, PullUp, Output };

    void enterGpio();
    void enterI2c();
    void enterUart();
    void cleanupMode();
    void tickGpio(char key);
    void tickI2c(bool enterPressed);
    void tickUart(char key, bool enterPressed);
    void startI2cScan();
    void scanNextAddress();
    void appendSerial(char value);
    const char* gpioModeLabel() const;

    const AppConfig& config_;
    PinManager pins_;
    Mode mode_ = Mode::Menu;
    GpioMode gpioMode_ = GpioMode::Input;
    uint8_t gpioPin_ = BoardPins::GroveSdaRx;
    bool gpioValue_ = false;
    bool scanActive_ = false;
    uint8_t scanAddress_ = 0x08;
    uint8_t found_[8]{};
    uint8_t foundCount_ = 0;
    char serialInput_[49]{};
    size_t serialInputLength_ = 0;
    char serialOutput_[129]{};
    size_t serialOutputLength_ = 0;
    uint32_t lastDrawAt_ = 0;
    char status_[64] = "Pins are safe";
};
