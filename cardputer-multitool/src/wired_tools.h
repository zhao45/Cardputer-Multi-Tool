#pragma once

#include <OneWire.h>
#include <cmath>
#include <optional>

#include "bit_pirate_common.h"
#include "bit_pirate_tool_host.h"

class PwmTool {
public:
    PwmTool(PinManager& pins, BitPirateToolHost& host) : pins_(pins), host_(host) {}
    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    void drawBody();

private:
    enum class Kind : uint8_t { Pwm, Servo };
    void apply();
    void stop();

    PinManager& pins_;
    BitPirateToolHost& host_;
    Kind kind_ = Kind::Pwm;
    uint8_t pin_ = BoardPins::GroveSdaRx;
    uint8_t duty_ = 50;
    uint8_t servoAngle_ = 90;
    uint8_t frequencyIndex_ = 2;
    bool running_ = false;
};

class OneWireTool {
public:
    OneWireTool(PinManager& pins, BitPirateToolHost& host) : pins_(pins), host_(host) {}
    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    void poll();
    void drawBody();

private:
    void startScan();
    void pollScan();
    void startTemperatureRead();
    void finishTemperatureRead();

    PinManager& pins_;
    BitPirateToolHost& host_;
    uint8_t addresses_[4][8]{};
    std::optional<OneWire> bus_;
    uint8_t count_ = 0;
    uint8_t total_ = 0;
    bool scanActive_ = false;
    bool temperaturePending_ = false;
    uint32_t temperatureReadyAt_ = 0;
    float temperatureC_ = NAN;
};

class TwoWireTool {
public:
    TwoWireTool(PinManager& pins, BitPirateToolHost& host) : pins_(pins), host_(host) {}
    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    void poll();
    void drawBody();

private:
    void attachMonitor();

    PinManager& pins_;
    BitPirateToolHost& host_;
    bool running_ = false;
    bool fallingEdge_ = false;
    uint32_t edges_ = 0;
    uint32_t shift_ = 0;
    uint8_t bits_ = 0;
};

class CanTool {
public:
    CanTool(PinManager& pins, BitPirateToolHost& host) : pins_(pins), host_(host) {}
    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    void poll();
    void drawBody();

private:
    enum class RunMode : uint8_t { ListenOnly, Normal };
    void start();
    void stop();
    void transmitTestFrame();

    PinManager& pins_;
    BitPirateToolHost& host_;
    uint8_t rateIndex_ = 3;
    RunMode runMode_ = RunMode::ListenOnly;
    bool running_ = false;
    uint32_t rxCount_ = 0;
    uint32_t lastId_ = 0;
    uint8_t lastData_[8]{};
    uint8_t lastLength_ = 0;
};
