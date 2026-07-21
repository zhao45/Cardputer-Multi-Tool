#include "protocol.h"

#include <cstring>

namespace {
void writeLe32(uint8_t* output, uint32_t value) {
    output[0] = static_cast<uint8_t>(value);
    output[1] = static_cast<uint8_t>(value >> 8);
    output[2] = static_cast<uint8_t>(value >> 16);
    output[3] = static_cast<uint8_t>(value >> 24);
}

uint32_t readLe32(const uint8_t* input) {
    return static_cast<uint32_t>(input[0]) |
           (static_cast<uint32_t>(input[1]) << 8) |
           (static_cast<uint32_t>(input[2]) << 16) |
           (static_cast<uint32_t>(input[3]) << 24);
}
}  // namespace

uint32_t voiceCrc32(const uint8_t* data, size_t length, uint32_t seed) {
    uint32_t crc = seed;
    for (size_t index = 0; index < length; ++index) {
        crc ^= data[index];
        for (uint8_t bit = 0; bit < 8; ++bit) {
            const uint32_t mask = 0u - (crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return crc;
}

void PacketDecoder::reset() {
    size_ = 0;
    expected_ = 0;
}

bool PacketDecoder::feed(uint8_t value, VoicePacket& packet) {
    if (size_ == 0 && value != static_cast<uint8_t>(VoiceProtocol::Magic[0])) {
        return false;
    }

    if (size_ >= FrameCapacity) {
        reset();
        return false;
    }
    buffer_[size_++] = value;

    if (size_ <= sizeof(VoiceProtocol::Magic)) {
        const size_t position = size_ - 1;
        if (buffer_[position] != static_cast<uint8_t>(VoiceProtocol::Magic[position])) {
            const bool startsNewFrame = value == static_cast<uint8_t>(VoiceProtocol::Magic[0]);
            reset();
            if (startsNewFrame) {
                buffer_[0] = value;
                size_ = 1;
            }
        }
        return false;
    }

    if (size_ == HeaderSize) {
        const uint32_t payloadLength = readLe32(buffer_ + 6);
        if (buffer_[4] != VoiceProtocol::Version || payloadLength > VoiceProtocol::MaxPayload) {
            reset();
            return false;
        }
        expected_ = HeaderSize + payloadLength + 4;
    }

    if (expected_ == 0 || size_ < expected_) {
        return false;
    }

    const uint32_t payloadLength = readLe32(buffer_ + 6);
    const uint32_t actualCrc = readLe32(buffer_ + HeaderSize + payloadLength);
    const uint32_t calculatedCrc = voiceCrc32(buffer_ + 4, 10 + payloadLength) ^ 0xFFFFFFFFu;
    if (actualCrc != calculatedCrc) {
        reset();
        return false;
    }

    packet.type = static_cast<VoiceProtocol::MessageType>(buffer_[5]);
    packet.requestId = readLe32(buffer_ + 10);
    packet.length = payloadLength;
    if (payloadLength > 0) {
        std::memcpy(packet.payload, buffer_ + HeaderSize, payloadLength);
    }
    reset();
    return true;
}

bool UsbSerialTransport::send(VoiceProtocol::MessageType type, uint32_t requestId,
                              const uint8_t* payload, uint32_t length) {
    if (length > VoiceProtocol::MaxPayload || (length > 0 && payload == nullptr)) {
        return false;
    }

    uint8_t header[14] = {'V', 'T', 'N', 'T', VoiceProtocol::Version,
                          static_cast<uint8_t>(type)};
    writeLe32(header + 6, length);
    writeLe32(header + 10, requestId);

    uint32_t crc = voiceCrc32(header + 4, 10);
    if (length > 0) {
        crc = voiceCrc32(payload, length, crc);
    }
    crc ^= 0xFFFFFFFFu;
    uint8_t crcBytes[4];
    writeLe32(crcBytes, crc);

    stream_.write(header, sizeof(header));
    if (length > 0) {
        stream_.write(payload, length);
    }
    stream_.write(crcBytes, sizeof(crcBytes));
    return true;
}

bool UsbSerialTransport::poll(VoicePacket& packet) {
    while (stream_.available() > 0) {
        const int value = stream_.read();
        if (value >= 0 && decoder_.feed(static_cast<uint8_t>(value), packet)) {
            return true;
        }
    }
    return false;
}
