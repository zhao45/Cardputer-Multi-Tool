#pragma once

#include "bit_pirate_common.h"
#include "bit_pirate_tool_host.h"

class WifiScanTool {
public:
    explicit WifiScanTool(BitPirateToolHost& host) : host_(host) {}
    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    void poll();
    void drawBody();

private:
    void startScan();

    BitPirateToolHost& host_;
    char ssid_[5][21]{};
    int8_t rssi_[5]{};
    uint8_t channel_[5]{};
    bool open_[5]{};
    uint8_t count_ = 0;
    bool scanning_ = false;
};

class BleScanTool {
public:
    explicit BleScanTool(BitPirateToolHost& host) : host_(host) {}
    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    void poll();
    void drawBody();

private:
    void startScan();

    BitPirateToolHost& host_;
    char name_[5][19]{};
    char address_[5][18]{};
    int8_t rssi_[5]{};
    uint8_t count_ = 0;
    bool initialized_ = false;
    bool scanning_ = false;
};
