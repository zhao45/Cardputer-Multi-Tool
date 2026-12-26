#pragma once

#include <cstddef>
#include <cstdint>

namespace BitPirateParsers {

enum class IrProtoKind : uint8_t {
    Nec = 0,
    Sony = 1,
    Samsung = 2,
    Rc5 = 3,
    Rc6 = 4,
    Raw = 5,
};

struct IrSignalEntry {
    static constexpr size_t MaxRawTimings = 140;
    char name[22]{};
    IrProtoKind protocol = IrProtoKind::Nec;
    uint64_t code = 0;
    uint8_t bits = 32;
    uint16_t rawKhz = 38;
    uint16_t rawCount = 0;
    uint16_t rawTimings[MaxRawTimings]{};
};

// Returns a short human-readable chip/module hint for common 7-bit I2C addresses,
// or nullptr when no common hint applies.
const char* i2cDeviceHint(uint8_t address);

// Parses a whitespace/0x-tolerant hex string (e.g. "AA 55 0D" or "AA550D")
// into output bytes. Returns false on non-hex characters, odd nibble count,
// empty input, or overflow beyond maxOut.
bool parseHexBytes(const char* text, uint8_t* out, size_t maxOut, size_t& outLen);

// Matches an observed minimum bit pulse width in microseconds to a standard
// UART baud rate within ~13% tolerance, returning 0 if no standard rate matches.
uint32_t estimateBaudFromPulseUs(uint32_t minPulseUs);

// Parses Flipper Zero .ir file text into up to maxSignals entries.
// Returns the number of valid parsed/raw signals extracted.
size_t parseFlipperIrText(const char* content, IrSignalEntry* signals, size_t maxSignals);

}  // namespace BitPirateParsers
