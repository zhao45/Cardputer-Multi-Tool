#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>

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

class Stream {
public:
    virtual ~Stream() = default;
    virtual int available() { return static_cast<int>(buffer.size()); }
    virtual int read() {
        if (buffer.empty()) return -1;
        const uint8_t front = buffer.front();
        buffer.pop_front();
        return front;
    }
    virtual size_t write(const uint8_t* data, size_t size) {
        for (size_t i = 0; i < size; ++i) {
            buffer.push_back(data[i]);
        }
        return size;
    }

    std::deque<uint8_t> buffer;
};
