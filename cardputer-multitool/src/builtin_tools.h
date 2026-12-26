#pragma once

#include <FS.h>

#include "bit_pirate_common.h"
#include "bit_pirate_parsers.h"
#include "bit_pirate_tool_host.h"

class InfraredTool {
public:
    InfraredTool(PinManager& pins, BitPirateToolHost& host) : pins_(pins), host_(host) {}
    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    void drawBody();

private:
    static constexpr uint8_t MaxIrFiles = 10;
    static constexpr uint8_t MaxIrSignals = 12;

    void sendManual();
    void sendLoadedSignal();
    bool scanSdIrFiles();
    bool loadCurrentSdFile();

    PinManager& pins_;
    BitPirateToolHost& host_;
    uint8_t protocol_ = 0;
    uint64_t code_ = 0x20DF10EFULL;
    uint8_t bits_ = 32;

    bool sdMode_ = false;
    char irFilePaths_[MaxIrFiles][36]{};
    uint8_t irFileCount_ = 0;
    uint8_t irFileIndex_ = 0;
    BitPirateParsers::IrSignalEntry signals_[MaxIrSignals]{};
    uint8_t signalCount_ = 0;
    uint8_t signalIndex_ = 0;
};

class AudioLedTool {
public:
    AudioLedTool(PinManager& pins, BitPirateToolHost& host) : pins_(pins), host_(host) {}
    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    void poll();
    void drawBody();

private:
    void sampleMicrophone();
    void setLed(uint8_t index);

    PinManager& pins_;
    BitPirateToolHost& host_;
    uint16_t microphoneLevel_ = 0;
    uint8_t ledIndex_ = 0;
    bool sampling_ = false;
    uint8_t queueIndex_ = 0;
    uint8_t queuedBuffers_ = 0;
    int16_t pcm_[3][320]{};
};

class StorageTool {
public:
    StorageTool(PinManager& pins, BitPirateToolHost& host) : pins_(pins), host_(host) {}
    void enter();
    void leave();
    void tick(const BitPirateInput& input);
    void poll();
    void drawBody();

private:
    void inspect();

    PinManager& pins_;
    BitPirateToolHost& host_;
    char entries_[5][25]{};
    uint8_t entryCount_ = 0;
    bool mounted_ = false;
    bool listing_ = false;
    File root_;
    uint64_t totalBytes_ = 0;
    uint64_t usedBytes_ = 0;
};

class PinInfoTool {
public:
    explicit PinInfoTool(BitPirateToolHost& host) : host_(host) {}
    void enter();
    void leave() {}
    void drawBody();

private:
    BitPirateToolHost& host_;
};
