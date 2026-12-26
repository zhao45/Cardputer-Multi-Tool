#pragma once

#include "bit_pirate_common.h"
#include "bit_pirate_tool_host.h"

class I2cTool {
public:
    I2cTool(PinManager& pins, const AppConfig& config, BitPirateToolHost& host)
        : pins_(pins), config_(config), host_(host) {}
    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    void poll();
    void drawBody();

private:
    enum class Field : uint8_t { Address, Register, Value };
    void startScan();
    void scanNextAddress();
    void selectNextFound();
    void adjustField(int delta);
    void restartBus();
    void readRegister();
    void writeRegister();

    PinManager& pins_;
    const AppConfig& config_;
    BitPirateToolHost& host_;
    bool scanActive_ = false;
    uint8_t scanAddress_ = 0x08;
    uint8_t found_[16]{};
    uint8_t foundCount_ = 0;
    uint8_t foundTotal_ = 0;
    uint8_t selectedFoundIndex_ = 0;
    Field field_ = Field::Address;
    uint8_t address_ = 0x3C;
    uint8_t register_ = 0x00;
    uint8_t value_ = 0x00;
    uint8_t read_[8]{};
    uint8_t readCount_ = 0;
    uint8_t readLength_ = 8;
    uint32_t frequency_ = 100000;
    uint32_t scanStartedAt_ = 0;
};
