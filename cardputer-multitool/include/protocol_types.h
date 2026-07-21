#pragma once

#include <cstdint>

namespace VoiceProtocol {
constexpr char Magic[4] = {'V', 'T', 'N', 'T'};
constexpr uint8_t Version = 1;
constexpr uint32_t MaxPayload = 2048;

enum class MessageType : uint8_t {
    Hello = 0x01,
    HelloAck = 0x02,
    AudioBegin = 0x10,
    AudioChunk = 0x11,
    AudioEnd = 0x12,
    Transcript = 0x20,
    Status = 0x21,
    Error = 0x22,
    Ping = 0x30,
    Pong = 0x31,
};

#pragma pack(push, 1)
struct AudioFormat {
    uint32_t sampleRate;
    uint16_t channels;
    uint16_t bitsPerSample;
};
#pragma pack(pop)
}  // namespace VoiceProtocol

