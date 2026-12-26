#include <cassert>
#include <cstring>

#include "bit_pirate_parsers.h"

int main() {
    using namespace BitPirateParsers;

    // 1. I2C common device hints
    assert(std::strcmp(i2cDeviceHint(0x3C), "SSD1306/SH1106 OLED") == 0);
    assert(std::strcmp(i2cDeviceHint(0x68), "MPU6886/BMI270/RTC") == 0);
    assert(std::strcmp(i2cDeviceHint(0x76), "BME280/BMP280/QMP") == 0);
    assert(i2cDeviceHint(0x11) == nullptr);

    // 2. UART HEX byte parser
    uint8_t bytes[8]{};
    size_t outLen = 0;
    assert(parseHexBytes("AA 55 0d 0a", bytes, sizeof(bytes), outLen));
    assert(outLen == 4);
    assert(bytes[0] == 0xAA && bytes[1] == 0x55 && bytes[2] == 0x0D && bytes[3] == 0x0A);

    assert(parseHexBytes("0x0102FF", bytes, sizeof(bytes), outLen));
    assert(outLen == 3);
    assert(bytes[0] == 0x01 && bytes[1] == 0x02 && bytes[2] == 0xFF);

    assert(!parseHexBytes("", bytes, sizeof(bytes), outLen));
    assert(!parseHexBytes("A 55", bytes, sizeof(bytes), outLen));   // split single nibble
    assert(!parseHexBytes("AA5", bytes, sizeof(bytes), outLen));    // odd nibble count
    assert(!parseHexBytes("AA GG", bytes, sizeof(bytes), outLen));  // non-hex

    // 3. UART auto-baud pulse width matching
    assert(estimateBaudFromPulseUs(9) == 115200);
    assert(estimateBaudFromPulseUs(8) == 115200);
    assert(estimateBaudFromPulseUs(104) == 9600);
    assert(estimateBaudFromPulseUs(52) == 19200);
    assert(estimateBaudFromPulseUs(4) == 230400);
    assert(estimateBaudFromPulseUs(1) == 0);  // noise rejected

    // 4. Flipper Zero .ir file parser (NEC LG Power + Samsung32 + RAW 38kHz)
    const char* sampleIr =
        "Filetype: IR signals file\n"
        "Version: 1\n"
        "#\n"
        "name: Power\n"
        "type: parsed\n"
        "protocol: NEC\n"
        "address: 04 00 00 00\n"
        "command: 08 00 00 00\n"
        "#\n"
        "name: Sam_Power\n"
        "type: parsed\n"
        "protocol: Samsung32\n"
        "address: 07 00 00 00\n"
        "command: 02 00 00 00\n"
        "#\n"
        "name: AC_Cool\n"
        "type: raw\n"
        "frequency: 38000\n"
        "duty_cycle: 0.330000\n"
        "data: 9000 4500 560 1690 560\n";

    IrSignalEntry entries[4]{};
    const size_t count = parseFlipperIrText(sampleIr, entries, 4);
    assert(count == 3);

    // LG Power NEC: addr 0x04 -> MSB 0x20 (~0xDF), cmd 0x08 -> MSB 0x10 (~0xEF) => 0x20DF10EF
    assert(std::strcmp(entries[0].name, "Power") == 0);
    assert(entries[0].protocol == IrProtoKind::Nec);
    assert(entries[0].bits == 32);
    assert(entries[0].code == 0x20DF10EFULL);

    // Samsung32: addr 0x07 -> MSB 0xE0, cmd 0x02 -> MSB 0x40 (~0xBF) => 0xE0E040BF
    assert(std::strcmp(entries[1].name, "Sam_Power") == 0);
    assert(entries[1].protocol == IrProtoKind::Samsung);
    assert(entries[1].code == 0xE0E040BFULL);

    // Raw 38kHz
    assert(std::strcmp(entries[2].name, "AC_Cool") == 0);
    assert(entries[2].protocol == IrProtoKind::Raw);
    assert(entries[2].rawKhz == 38);
    assert(entries[2].rawCount == 5);
    assert(entries[2].rawTimings[0] == 9000);
    assert(entries[2].rawTimings[3] == 1690);
}
