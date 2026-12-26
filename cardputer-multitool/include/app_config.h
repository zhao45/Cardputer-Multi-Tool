#pragma once

#include <cstdint>

struct AppConfig {
    uint8_t brightness = 128;
    uint32_t voiceSampleRate = 16000;
    uint16_t voiceChunkSamples = 320;
    uint8_t voiceMaxSeconds = 15;
    uint8_t voiceTimeoutSeconds = 20;
    uint32_t uartBaud = 115200;
    uint32_t i2cFrequency = 100000;
    bool macroPreferSd = true;
    char macroProfile[24] = "codex";
};
