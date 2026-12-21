#pragma once

#include "bit_pirate_common.h"
#include "bit_pirate_tool_host.h"

class UartTool {
public:
    UartTool(PinManager& pins, const AppConfig& config, BitPirateToolHost& host)
        : pins_(pins), config_(config), host_(host) {}
    void enter(bool halfDuplex);
    void leave();
    void tick(const BitPirateInput& input, bool halfDuplex);
    void poll();
    void finishTransmitIfReady();
    void drawBody(bool halfDuplex);

private:
    void restart(bool halfDuplex);
    void sendLine(bool halfDuplex);
    void finishHalfDuplexTransmit();
    void appendSerial(char value);

    PinManager& pins_;
    const AppConfig& config_;
    BitPirateToolHost& host_;
    char serialInput_[49]{};
    size_t serialInputLength_ = 0;
    char serialOutput_[129]{};
    size_t serialOutputLength_ = 0;
    uint8_t baudIndex_ = 7;
    bool halfDuplexTransmitting_ = false;
    uint32_t halfDuplexRxAt_ = 0;
};
