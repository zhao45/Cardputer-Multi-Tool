#pragma once

#include <Arduino.h>
#include <protocol_types.h>

struct VoicePacket {
    VoiceProtocol::MessageType type = VoiceProtocol::MessageType::Error;
    uint32_t requestId = 0;
    uint32_t length = 0;
    uint8_t payload[VoiceProtocol::MaxPayload]{};
};

class PacketDecoder {
public:
    bool feed(uint8_t value, VoicePacket& packet);
    void reset();

private:
    static constexpr size_t HeaderSize = 14;
    static constexpr size_t FrameCapacity = HeaderSize + VoiceProtocol::MaxPayload + 4;
    uint8_t buffer_[FrameCapacity]{};
    size_t size_ = 0;
    size_t expected_ = 0;
};

class UsbSerialTransport {
public:
    explicit UsbSerialTransport(Stream& stream) : stream_(stream) {}

    bool send(VoiceProtocol::MessageType type, uint32_t requestId,
              const uint8_t* payload = nullptr, uint32_t length = 0);
    bool poll(VoicePacket& packet);

private:
    Stream& stream_;
    PacketDecoder decoder_;
};

uint32_t voiceCrc32(const uint8_t* data, size_t length, uint32_t seed = 0xFFFFFFFFu);

