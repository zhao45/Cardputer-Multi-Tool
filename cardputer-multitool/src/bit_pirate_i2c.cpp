#include "i2c_tool.h"

#include <M5Unified.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <driver/gpio.h>

void I2cTool::enter() {


    if (!pins_.acquire(BoardPins::GroveSdaRx, PinOwner::I2c) ||
        !pins_.acquire(BoardPins::GroveSclTx, PinOwner::I2c)) {
        pins_.releaseAll(PinOwner::I2c);
        std::strcpy(host_.statusBuffer(), "I2C pins unavailable");
        return;
    }
    frequency_ = config_.i2cFrequency >= 250000 ? 400000 : 100000;
    restartBus();
    foundCount_ = foundTotal_ = readCount_ = 0;
    readLength_ = 8;
    field_ = Field::Address;
    std::strcpy(host_.statusBuffer(), "S scan; TAB selects edit field");
    host_.draw(true);
}

void I2cTool::tick(const BitPirateInput& input) {
    if (input.tab) {
        field_ = static_cast<Field>((static_cast<uint8_t>(field_) + 1) % 3);
        host_.draw(true);
        return;
    }
    if (input.left || input.down) {
        adjustField(-1);
        host_.draw(true);
        return;
    }
    if (input.right || input.up) {
        adjustField(1);
        host_.draw(true);
        return;
    }
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (key == 'S' && !scanActive_) startScan();
    else if (key == 'R' && !scanActive_) readRegister();
    else if (key == 'W' && !scanActive_) writeRegister();
    else if (key == 'F' && !scanActive_) {
        frequency_ = frequency_ == 100000 ? 400000 : 100000;
        restartBus();
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "I2C speed: %lu kHz", frequency_ / 1000);
        host_.draw(true);
    } else if (key == 'L' && !scanActive_) {
        readLength_ = readLength_ == 8 ? 1 : static_cast<uint8_t>(readLength_ * 2);
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "Register read length: %u", readLength_);
        host_.draw(true);
    }
}

void I2cTool::restartBus() {
    Wire.end();
    Wire.begin(BoardPins::GroveSdaRx, BoardPins::GroveSclTx, frequency_);
}

void I2cTool::adjustField(int delta) {
    if (field_ == Field::Address) {
        int value = static_cast<int>(address_) + delta;
        if (value < 0x08) value = 0x77;
        if (value > 0x77) value = 0x08;
        address_ = static_cast<uint8_t>(value);
    } else if (field_ == Field::Register) {
        register_ = static_cast<uint8_t>(register_ + delta);
    } else {
        value_ = static_cast<uint8_t>(value_ + delta);
    }
}

void I2cTool::startScan() {
    foundCount_ = foundTotal_ = 0;
    scanAddress_ = 0x08;
    scanActive_ = true;
    scanStartedAt_ = millis();
    std::strcpy(host_.statusBuffer(), "Scanning 0x08-0x77...");
    host_.draw(true);
}

void I2cTool::scanNextAddress() {
    Wire.beginTransmission(scanAddress_);
    const uint8_t result = Wire.endTransmission();
    if (result == 0) {
        ++foundTotal_;
        if (foundCount_ < sizeof(found_)) found_[foundCount_++] = scanAddress_;
    }
    if (++scanAddress_ > 0x77) {
        scanActive_ = false;
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "Scan: %u device(s) in %lums",
                      foundTotal_, millis() - scanStartedAt_);
        host_.draw(true);
    }
}

void I2cTool::readRegister() {
    readCount_ = 0;
    Wire.beginTransmission(address_);
    Wire.write(register_);
    const uint8_t tx = Wire.endTransmission(false);
    if (tx != 0) {
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "I2C address %02X NACK (%u)", address_, tx);
        host_.draw(true);
        return;
    }
    const uint8_t received = Wire.requestFrom(address_, readLength_, true);
    while (Wire.available() && readCount_ < sizeof(read_)) read_[readCount_++] = Wire.read();
    std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "Read %u byte(s) from %02X:%02X", received, address_, register_);
    host_.draw(true);
}

void I2cTool::writeRegister() {
    Wire.beginTransmission(address_);
    Wire.write(register_);
    Wire.write(value_);
    const uint8_t result = Wire.endTransmission();
    if (result == 0) {
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "Wrote %02X to %02X:%02X",
                      value_, address_, register_);
    } else {
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "I2C write NACK/error %u", result);
    }
    host_.draw(true);
}


void I2cTool::drawBody() {
    auto& d = M5.Display;
    const char* field = field_ == Field::Address ? "ADDR" : (field_ == Field::Register ? "REG" : "VALUE");
    d.setCursor(8, 31); d.printf("G1 SDA G2 SCL %lukHz", frequency_ / 1000);
    d.setCursor(8, 46); d.printf("A:%02X R:%02X V:%02X [%s]", address_, register_, value_, field);
    d.setCursor(8, 61); d.printf("Read:");
    for (uint8_t i = 0; i < readCount_ && i < 6; ++i) d.printf(" %02X", read_[i]);
    d.setCursor(8, 76); d.print("Scan:");
    for (uint8_t i = 0; i < foundCount_ && i < 6; ++i) d.printf(" %02X", found_[i]);
    d.setCursor(8, 92); d.printf("S scan R read%u W write F speed L len", readLength_);
}

void I2cTool::leave() {
    Wire.end();
    scanActive_ = false;
    pins_.releaseAll(PinOwner::I2c);
}

void I2cTool::poll() {
    if (scanActive_) scanNextAddress();
}
