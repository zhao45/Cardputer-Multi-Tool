#include <cassert>
#include <cstring>

#include "protocol.h"

int main() {
    Stream wire;
    UsbSerialTransport tx(wire);
    UsbSerialTransport rx(wire);

    // Cross-language CRC vector (matches Python ProtocolTests)
    const uint8_t audioFmt[] = {0x80, 0x3E, 0x00, 0x00, 0x01, 0x00, 0x10, 0x00};
    assert(tx.send(VoiceProtocol::MessageType::AudioBegin, 42, audioFmt, sizeof(audioFmt)));
    assert(wire.buffer.size() == 14 + sizeof(audioFmt) + 4);
    const size_t n = wire.buffer.size();
    assert(wire.buffer[n - 4] == 0xE6);
    assert(wire.buffer[n - 3] == 0x62);
    assert(wire.buffer[n - 2] == 0x14);
    assert(wire.buffer[n - 1] == 0x47);

    VoicePacket decoded{};
    assert(rx.poll(decoded));
    assert(decoded.type == VoiceProtocol::MessageType::AudioBegin);
    assert(decoded.requestId == 42);
    assert(decoded.length == sizeof(audioFmt));
    assert(std::memcmp(decoded.payload, audioFmt, sizeof(audioFmt)) == 0);

    // Noise + corrupted frame is skipped, and subsequent valid frame is decoded
    wire.buffer.push_back('J');
    wire.buffer.push_back('U');
    assert(tx.send(VoiceProtocol::MessageType::Status, 7,
                   reinterpret_cast<const uint8_t*>("bad"), 3));
    wire.buffer.back() ^= 0xFF;  // corrupt CRC
    const char* text = "Voice OK";
    assert(tx.send(VoiceProtocol::MessageType::Transcript, 99,
                   reinterpret_cast<const uint8_t*>(text), 8));

    VoicePacket recovered{};
    assert(rx.poll(recovered));
    assert(recovered.type == VoiceProtocol::MessageType::Transcript);
    assert(recovered.requestId == 99);
    assert(recovered.length == 8);
    assert(std::memcmp(recovered.payload, text, 8) == 0);

    // Oversized payload is rejected cleanly
    assert(!tx.send(VoiceProtocol::MessageType::AudioChunk, 1,
                    decoded.payload, VoiceProtocol::MaxPayload + 1));
}
