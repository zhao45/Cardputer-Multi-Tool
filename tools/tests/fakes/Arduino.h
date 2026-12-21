#pragma once

#include <array>
#include <cstdint>

constexpr int INPUT = 0;
constexpr int INPUT_PULLUP = 1;
constexpr int INPUT_PULLDOWN = 2;
constexpr int OUTPUT = 3;
constexpr int LOW = 0;
constexpr int HIGH = 1;

inline std::array<int, 49> fakePinModes{};
inline std::array<int, 49> fakePinValues{};

inline void pinMode(uint8_t pin, int mode) { fakePinModes.at(pin) = mode; }
inline void digitalWrite(uint8_t pin, int value) { fakePinValues.at(pin) = value; }
inline int digitalRead(uint8_t pin) { return fakePinValues.at(pin); }
