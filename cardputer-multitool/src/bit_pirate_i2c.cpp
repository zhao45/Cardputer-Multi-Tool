#include "bit_pirate.h"

#include <M5Unified.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <driver/gpio.h>

void BitPirateTools::enterI2c() {
    cleanupMode();
    mode_ = Mode::I2c;
    if (!pins_.acquire(BoardPins::GroveSdaRx, PinOwner::I2c) ||
        !pins_.acquire(BoardPins::GroveSclTx, PinOwner::I2c)) {
        pins_.releaseAll(PinOwner::I2c);
        std::strcpy(status_, "I2C pins unavailable");
        return;
    }
    i2cFrequency_ = config_.i2cFrequency >= 250000 ? 400000 : 100000;
    restartI2c();
    foundCount_ = foundTotal_ = i2cReadCount_ = 0;
    i2cReadLength_ = 8;
    i2cField_ = I2cField::Address;
    std::strcpy(status_, "S scan; TAB selects edit field");
    draw(true);
}

void BitPirateTools::tickI2c(const BitPirateInput& input) {
    if (input.tab) {
        i2cField_ = static_cast<I2cField>((static_cast<uint8_t>(i2cField_) + 1) % 3);
        draw(true);
        return;
    }
    if (input.left || input.down) {
        adjustI2cField(-1);
        draw(true);
        return;
    }
    if (input.right || input.up) {
        adjustI2cField(1);
        draw(true);
        return;
    }
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (key == 'S' && !scanActive_) startI2cScan();
    else if (key == 'R' && !scanActive_) readI2cRegister();
    else if (key == 'W' && !scanActive_) writeI2cRegister();
    else if (key == 'F' && !scanActive_) {
        i2cFrequency_ = i2cFrequency_ == 100000 ? 400000 : 100000;
        restartI2c();
        std::snprintf(status_, sizeof(status_), "I2C speed: %lu kHz", i2cFrequency_ / 1000);
        draw(true);
    } else if (key == 'L' && !scanActive_) {
        i2cReadLength_ = i2cReadLength_ == 8 ? 1 : static_cast<uint8_t>(i2cReadLength_ * 2);
        std::snprintf(status_, sizeof(status_), "Register read length: %u", i2cReadLength_);
        draw(true);
    }
}

void BitPirateTools::restartI2c() {
    Wire.end();
    Wire.begin(BoardPins::GroveSdaRx, BoardPins::GroveSclTx, i2cFrequency_);
}

void BitPirateTools::adjustI2cField(int delta) {
    if (i2cField_ == I2cField::Address) {
        int value = static_cast<int>(i2cAddress_) + delta;
        if (value < 0x08) value = 0x77;
        if (value > 0x77) value = 0x08;
        i2cAddress_ = static_cast<uint8_t>(value);
    } else if (i2cField_ == I2cField::Register) {
        i2cRegister_ = static_cast<uint8_t>(i2cRegister_ + delta);
    } else {
        i2cValue_ = static_cast<uint8_t>(i2cValue_ + delta);
    }
}

void BitPirateTools::startI2cScan() {
    foundCount_ = foundTotal_ = 0;
    scanAddress_ = 0x08;
    scanActive_ = true;
    i2cScanStartedAt_ = millis();
    std::strcpy(status_, "Scanning 0x08-0x77...");
    draw(true);
}

void BitPirateTools::scanNextAddress() {
    Wire.beginTransmission(scanAddress_);
    const uint8_t result = Wire.endTransmission();
    if (result == 0) {
        ++foundTotal_;
        if (foundCount_ < sizeof(found_)) found_[foundCount_++] = scanAddress_;
    }
    if (++scanAddress_ > 0x77) {
        scanActive_ = false;
        std::snprintf(status_, sizeof(status_), "Scan: %u device(s) in %lums",
                      foundTotal_, millis() - i2cScanStartedAt_);
        draw(true);
    }
}

void BitPirateTools::readI2cRegister() {
    i2cReadCount_ = 0;
    Wire.beginTransmission(i2cAddress_);
    Wire.write(i2cRegister_);
    const uint8_t tx = Wire.endTransmission(false);
    if (tx != 0) {
        std::snprintf(status_, sizeof(status_), "I2C address %02X NACK (%u)", i2cAddress_, tx);
        draw(true);
        return;
    }
    const uint8_t received = Wire.requestFrom(i2cAddress_, i2cReadLength_, true);
    while (Wire.available() && i2cReadCount_ < sizeof(i2cRead_)) i2cRead_[i2cReadCount_++] = Wire.read();
    std::snprintf(status_, sizeof(status_), "Read %u byte(s) from %02X:%02X", received, i2cAddress_, i2cRegister_);
    draw(true);
}

void BitPirateTools::writeI2cRegister() {
    Wire.beginTransmission(i2cAddress_);
    Wire.write(i2cRegister_);
    Wire.write(i2cValue_);
    const uint8_t result = Wire.endTransmission();
    if (result == 0) {
        std::snprintf(status_, sizeof(status_), "Wrote %02X to %02X:%02X",
                      i2cValue_, i2cAddress_, i2cRegister_);
    } else {
        std::snprintf(status_, sizeof(status_), "I2C write NACK/error %u", result);
    }
    draw(true);
}


void BitPirateTools::drawI2c() {
    auto& d = M5.Display;
    const char* field = i2cField_ == I2cField::Address ? "ADDR" : (i2cField_ == I2cField::Register ? "REG" : "VALUE");
    d.setCursor(8, 31); d.printf("G1 SDA G2 SCL %lukHz", i2cFrequency_ / 1000);
    d.setCursor(8, 46); d.printf("A:%02X R:%02X V:%02X [%s]", i2cAddress_, i2cRegister_, i2cValue_, field);
    d.setCursor(8, 61); d.printf("Read:");
    for (uint8_t i = 0; i < i2cReadCount_ && i < 6; ++i) d.printf(" %02X", i2cRead_[i]);
    d.setCursor(8, 76); d.print("Scan:");
    for (uint8_t i = 0; i < foundCount_ && i < 6; ++i) d.printf(" %02X", found_[i]);
    d.setCursor(8, 92); d.printf("S scan R read%u W write F speed L len", i2cReadLength_);
}
