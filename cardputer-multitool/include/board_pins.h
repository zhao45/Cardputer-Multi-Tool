#pragma once

#include <cstdint>

namespace BoardPins {
constexpr uint8_t GroveSdaRx = 1;
constexpr uint8_t GroveSclTx = 2;
constexpr uint8_t SdCs = 12;
constexpr uint8_t SdMosi = 14;
constexpr uint8_t RgbLed = 21;
constexpr uint8_t SdMiso = 39;
constexpr uint8_t SdClock = 40;
constexpr uint8_t InfraredTx = 44;

// M5Stack Cardputer Original system pins. Only GPIO 1 and 2 are exposed as
// general-purpose Bit Pirate pins. SD, IR and RGB pins are used only by their
// dedicated built-in tools and never offered as generic GPIO.
constexpr uint8_t Protected[] = {
    0, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18,
    19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33,
    34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48
};
}  // namespace BoardPins
