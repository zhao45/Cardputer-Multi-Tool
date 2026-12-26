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
    void clearReceiveBuffers();
    void sendLine(bool halfDuplex);
    void finishHalfDuplexTransmit();
    void appendReceivedByte(uint8_t value);
    void startAutoBaud(bool halfDuplex);
    void pollAutoBaud();
    void stopAutoBaud();

    PinManager& pins_;
    const AppConfig& config_;
    BitPirateToolHost& host_;
    char serialInput_[49]{};
    size_t serialInputLength_ = 0;
    char serialOutput_[69]{};
    size_t serialOutputLength_ = 0;
    uint8_t rawRx_[22]{};
    uint8_t rawRxCount_ = 0;
    uint8_t baudIndex_ = 7;
    bool hexMode_ = false;
    bool halfDuplexMode_ = false;
    bool halfDuplexTransmitting_ = false;
    uint32_t halfDuplexRxAt_ = 0;
    bool autoBaudActive_ = false;
    uint32_t autoBaudDeadline_ = 0;
};
