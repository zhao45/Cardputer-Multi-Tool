#pragma once

#include "bit_pirate_common.h"
#include "bit_pirate_tool_host.h"

class GpioTool {
public:
    GpioTool(PinManager& pins, BitPirateToolHost& host) : pins_(pins), host_(host) {}
    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    void poll();
    void drawBody();

private:
    enum class Mode : uint8_t { Input, PullUp, PullDown, Output };
    const char* modeLabel() const;
    void measurePulse();
    void pollPulse();
    void stopPulse();

    PinManager& pins_;
    BitPirateToolHost& host_;
    Mode gpioMode_ = Mode::Input;
    uint8_t gpioPin_ = BoardPins::GroveSdaRx;
    bool gpioValue_ = false;
    uint16_t gpioAnalog_ = 0;
    uint32_t gpioPulseUs_ = 0;
    bool gpioPulseActive_ = false;
    uint32_t gpioPulseDeadline_ = 0;
};
