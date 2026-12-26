#include "bit_pirate_parsers.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

namespace BitPirateParsers {
namespace {

uint8_t reverseByte(uint8_t b) {
    b = static_cast<uint8_t>(((b & 0xF0u) >> 4) | ((b & 0x0Fu) << 4));
    b = static_cast<uint8_t>(((b & 0xCCu) >> 2) | ((b & 0x33u) << 2));
    b = static_cast<uint8_t>(((b & 0xAAu) >> 1) | ((b & 0x55u) << 1));
    return b;
}

int hexNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool equalsIgnoreCase(const char* a, const char* b) {
    while (*a && *b) {
        if (std::tolower(static_cast<unsigned char>(*a)) !=
            std::tolower(static_cast<unsigned char>(*b))) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

void trimSpan(const char*& begin, const char*& end) {
    while (begin < end && std::isspace(static_cast<unsigned char>(*begin))) ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(*(end - 1)))) --end;
}

bool parseFourHexBytes(const char* value, uint8_t out[4]) {
    size_t count = 0;
    if (!parseHexBytes(value, out, 4, count)) return false;
    for (size_t i = count; i < 4; ++i) out[i] = 0;
    return count > 0;
}

struct PendingIrBlock {
    bool hasName = false;
    bool isRaw = false;
    bool isParsed = false;
    char name[22]{};
    char protocol[20]{};
    uint8_t address[4]{};
    uint8_t command[4]{};
    bool hasAddress = false;
    bool hasCommand = false;
    uint32_t frequencyHz = 38000;
    uint16_t rawTimings[IrSignalEntry::MaxRawTimings]{};
    uint16_t rawCount = 0;
};

bool finalizeIrBlock(const PendingIrBlock& block, IrSignalEntry& out) {
    if (!block.hasName) return false;
    out = IrSignalEntry{};
    std::strncpy(out.name, block.name, sizeof(out.name) - 1);

    if (block.isRaw) {
        if (block.rawCount == 0) return false;
        out.protocol = IrProtoKind::Raw;
        const uint32_t khz = (block.frequencyHz + 500u) / 1000u;
        out.rawKhz = static_cast<uint16_t>(std::clamp<uint32_t>(khz == 0 ? 38 : khz, 20, 60));
        out.rawCount = block.rawCount;
        std::memcpy(out.rawTimings, block.rawTimings, block.rawCount * sizeof(uint16_t));
        return true;
    }

    if (!block.isParsed || !block.hasAddress || !block.hasCommand) {
        return false;
    }

    if (equalsIgnoreCase(block.protocol, "NEC")) {
        // Flipper NEC stores LSB-first address[0] and command[0]; IRsend::sendNEC
        // expects MSB-first 32-bit: addr | ~addr | cmd | ~cmd.
        const uint8_t a = reverseByte(block.address[0]);
        const uint8_t c = reverseByte(block.command[0]);
        out.protocol = IrProtoKind::Nec;
        out.bits = 32;
        out.code = (static_cast<uint64_t>(a) << 24) |
                   (static_cast<uint64_t>(static_cast<uint8_t>(~a)) << 16) |
                   (static_cast<uint64_t>(c) << 8) |
                   static_cast<uint64_t>(static_cast<uint8_t>(~c));
        return true;
    }
    if (equalsIgnoreCase(block.protocol, "NECext")) {
        const uint8_t a0 = reverseByte(block.address[0]);
        const uint8_t a1 = reverseByte(block.address[1]);
        const uint8_t c0 = reverseByte(block.command[0]);
        const uint8_t c1 = reverseByte(block.command[1]);
        out.protocol = IrProtoKind::Nec;
        out.bits = 32;
        out.code = (static_cast<uint64_t>(a0) << 24) |
                   (static_cast<uint64_t>(a1) << 16) |
                   (static_cast<uint64_t>(c0) << 8) |
                   static_cast<uint64_t>(c1);
        return true;
    }
    if (equalsIgnoreCase(block.protocol, "Samsung32")) {
        const uint8_t a = reverseByte(block.address[0]);
        const uint8_t c = reverseByte(block.command[0]);
        out.protocol = IrProtoKind::Samsung;
        out.bits = 32;
        out.code = (static_cast<uint64_t>(a) << 24) |
                   (static_cast<uint64_t>(a) << 16) |
                   (static_cast<uint64_t>(c) << 8) |
                   static_cast<uint64_t>(static_cast<uint8_t>(~c));
        return true;
    }
    if (equalsIgnoreCase(block.protocol, "SIRC") ||
        equalsIgnoreCase(block.protocol, "SIRC15") ||
        equalsIgnoreCase(block.protocol, "SIRC20")) {
        const uint8_t bits = equalsIgnoreCase(block.protocol, "SIRC20")
                                 ? 20
                                 : (equalsIgnoreCase(block.protocol, "SIRC15") ? 15 : 12);
        const uint8_t cmd7 = block.command[0] & 0x7Fu;
        const uint16_t addr = static_cast<uint16_t>(block.address[0]) |
                              (static_cast<uint16_t>(block.address[1]) << 8);
        const uint8_t addrBits = static_cast<uint8_t>(bits - 7);
        uint32_t lsb = static_cast<uint32_t>(cmd7) |
                       ((static_cast<uint32_t>(addr) & ((1u << addrBits) - 1u)) << 7);
        uint32_t msb = 0;
        for (uint8_t i = 0; i < bits; ++i) {
            msb = (msb << 1) | ((lsb >> i) & 1u);
        }
        out.protocol = IrProtoKind::Sony;
        out.bits = bits;
        out.code = msb;
        return true;
    }
    if (equalsIgnoreCase(block.protocol, "RC5") || equalsIgnoreCase(block.protocol, "RC5X")) {
        const uint8_t addr = block.address[0] & 0x1Fu;
        const uint8_t cmd = block.command[0] & 0x3Fu;
        out.protocol = IrProtoKind::Rc5;
        out.bits = 12;
        out.code = (static_cast<uint64_t>(addr) << 6) | cmd;
        return true;
    }
    if (equalsIgnoreCase(block.protocol, "RC6")) {
        const uint8_t addr = block.address[0];
        const uint8_t cmd = block.command[0];
        out.protocol = IrProtoKind::Rc6;
        out.bits = 20;
        out.code = (static_cast<uint64_t>(addr) << 8) | cmd;
        return true;
    }
    return false;
}

}  // namespace

const char* i2cDeviceHint(uint8_t address) {
    switch (address) {
        case 0x20:
        case 0x21:
        case 0x22:
        case 0x24:
        case 0x25:
        case 0x26:
        case 0x27:
            return "PCF8574/MCP23017 IO";
        case 0x23:
            return "BH1750/GPIO Exp";
        case 0x29:
            return "VL53L0X/TCS34725";
        case 0x38:
            return "AHT20/FT6336";
        case 0x39:
            return "TSL2561/APDS9960";
        case 0x3C:
        case 0x3D:
            return "SSD1306/SH1106 OLED";
        case 0x40:
            return "INA219/PCA9685";
        case 0x44:
        case 0x45:
            return "SHT3x/SHT4x Env";
        case 0x48:
        case 0x49:
        case 0x4A:
        case 0x4B:
            return "ADS1115/TMP102/ADC";
        case 0x50:
        case 0x52:
        case 0x54:
        case 0x56:
        case 0x57:
            return "AT24Cxx EEPROM";
        case 0x51:
            return "BM8563 RTC/EEPROM";
        case 0x53:
            return "ADXL345/EEPROM";
        case 0x55:
            return "BQ27220/EEPROM";
        case 0x58:
            return "SGP30/AW9523";
        case 0x5A:
            return "MLX90614/MPR121";
        case 0x5C:
            return "AM2320/BH1750";
        case 0x60:
            return "ATECC608/MCP4725";
        case 0x62:
            return "SCD4x CO2";
        case 0x68:
        case 0x69:
            return "MPU6886/BMI270/RTC";
        case 0x70:
            return "TCA9548A I2C Mux";
        case 0x76:
        case 0x77:
            return "BME280/BMP280/QMP";
        default:
            return nullptr;
    }
}

bool parseHexBytes(const char* text, uint8_t* out, size_t maxOut, size_t& outLen) {
    outLen = 0;
    if (text == nullptr || out == nullptr) return false;

    int highNibble = -1;
    for (size_t i = 0; text[i] != '\0'; ++i) {
        const char c = text[i];
        if (std::isspace(static_cast<unsigned char>(c)) || c == ',' || c == ':' || c == '-') {
            if (highNibble >= 0) return false;  // split single nibble is invalid
            continue;
        }
        if (c == '0' && (text[i + 1] == 'x' || text[i + 1] == 'X') && highNibble < 0) {
            ++i;
            continue;
        }
        const int v = hexNibble(c);
        if (v < 0) return false;
        if (highNibble < 0) {
            highNibble = v;
        } else {
            if (outLen >= maxOut) return false;
            out[outLen++] = static_cast<uint8_t>((highNibble << 4) | v);
            highNibble = -1;
        }
    }
    return highNibble < 0 && outLen > 0;
}

uint32_t estimateBaudFromPulseUs(uint32_t minPulseUs) {
    if (minPulseUs < 3 || minPulseUs > 1000) return 0;
    static constexpr uint32_t StandardRates[] = {
        1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400,
    };
    const uint32_t rawEstimate = (1000000u + minPulseUs / 2u) / minPulseUs;
    uint32_t bestBaud = 0;
    uint32_t bestErrorPermille = 140;  // <= 14% tolerance
    for (uint32_t rate : StandardRates) {
        const uint32_t diff = rawEstimate > rate ? (rawEstimate - rate) : (rate - rawEstimate);
        const uint32_t errPermille = static_cast<uint32_t>((diff * 1000ULL) / rate);
        if (errPermille < bestErrorPermille) {
            bestErrorPermille = errPermille;
            bestBaud = rate;
        }
    }
    return bestBaud;
}

size_t parseFlipperIrText(const char* content, IrSignalEntry* signals, size_t maxSignals) {
    if (content == nullptr || signals == nullptr || maxSignals == 0) return 0;

    size_t count = 0;
    PendingIrBlock current{};
    const char* cursor = content;

    while (*cursor != '\0' && count < maxSignals) {
        const char* lineEnd = cursor;
        while (*lineEnd != '\0' && *lineEnd != '\n' && *lineEnd != '\r') ++lineEnd;

        const char* begin = cursor;
        const char* end = lineEnd;
        trimSpan(begin, end);

        if (begin < end) {
            if (*begin == '#') {
                if (finalizeIrBlock(current, signals[count])) {
                    ++count;
                }
                current = PendingIrBlock{};
            } else {
                const char* colon = static_cast<const char*>(std::memchr(begin, ':', end - begin));
                if (colon != nullptr) {
                    const char* kBegin = begin;
                    const char* kEnd = colon;
                    const char* vBegin = colon + 1;
                    const char* vEnd = end;
                    trimSpan(kBegin, kEnd);
                    trimSpan(vBegin, vEnd);

                    char key[20]{};
                    const size_t kLen = std::min<size_t>(kEnd - kBegin, sizeof(key) - 1);
                    std::memcpy(key, kBegin, kLen);

                    if (equalsIgnoreCase(key, "name")) {
                        if (current.hasName && finalizeIrBlock(current, signals[count])) {
                            ++count;
                            current = PendingIrBlock{};
                            if (count >= maxSignals) break;
                        }
                        const size_t vLen = std::min<size_t>(vEnd - vBegin, sizeof(current.name) - 1);
                        std::memcpy(current.name, vBegin, vLen);
                        current.name[vLen] = '\0';
                        current.hasName = vLen > 0;
                    } else if (equalsIgnoreCase(key, "type")) {
                        char val[16]{};
                        const size_t vLen = std::min<size_t>(vEnd - vBegin, sizeof(val) - 1);
                        std::memcpy(val, vBegin, vLen);
                        current.isParsed = equalsIgnoreCase(val, "parsed");
                        current.isRaw = equalsIgnoreCase(val, "raw");
                    } else if (equalsIgnoreCase(key, "protocol")) {
                        const size_t vLen = std::min<size_t>(vEnd - vBegin, sizeof(current.protocol) - 1);
                        std::memcpy(current.protocol, vBegin, vLen);
                        current.protocol[vLen] = '\0';
                    } else if (equalsIgnoreCase(key, "address")) {
                        char val[24]{};
                        const size_t vLen = std::min<size_t>(vEnd - vBegin, sizeof(val) - 1);
                        std::memcpy(val, vBegin, vLen);
                        current.hasAddress = parseFourHexBytes(val, current.address);
                    } else if (equalsIgnoreCase(key, "command")) {
                        char val[24]{};
                        const size_t vLen = std::min<size_t>(vEnd - vBegin, sizeof(val) - 1);
                        std::memcpy(val, vBegin, vLen);
                        current.hasCommand = parseFourHexBytes(val, current.command);
                    } else if (equalsIgnoreCase(key, "frequency")) {
                        char val[16]{};
                        const size_t vLen = std::min<size_t>(vEnd - vBegin, sizeof(val) - 1);
                        std::memcpy(val, vBegin, vLen);
                        current.frequencyHz = static_cast<uint32_t>(std::strtoul(val, nullptr, 10));
                    } else if (equalsIgnoreCase(key, "data")) {
                        const char* p = vBegin;
                        while (p < vEnd && current.rawCount < IrSignalEntry::MaxRawTimings) {
                            while (p < vEnd && std::isspace(static_cast<unsigned char>(*p))) ++p;
                            if (p >= vEnd) break;
                            uint32_t num = 0;
                            bool hasDigit = false;
                            while (p < vEnd && std::isdigit(static_cast<unsigned char>(*p))) {
                                num = num * 10u + static_cast<uint32_t>(*p - '0');
                                hasDigit = true;
                                ++p;
                            }
                            if (!hasDigit) break;
                            current.rawTimings[current.rawCount++] =
                                static_cast<uint16_t>(std::min<uint32_t>(num, 65535u));
                        }
                    }
                }
            }
        }

        cursor = lineEnd;
        while (*cursor == '\r' || *cursor == '\n') ++cursor;
    }

    if (count < maxSignals && finalizeIrBlock(current, signals[count])) {
        ++count;
    }
    return count;
}

}  // namespace BitPirateParsers
