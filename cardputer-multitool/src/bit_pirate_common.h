#pragma once

#include <Arduino.h>
#include <app_config.h>
#include <board_pins.h>

struct BitPirateInput {
    char key = 0;
    bool enter = false;
    bool tab = false;
    bool backspace = false;
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
};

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
