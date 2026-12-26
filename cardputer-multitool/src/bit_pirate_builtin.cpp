#include "builtin_tools.h"

#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <esp32-hal-rgb-led.h>

namespace {
IRsend gIrSender(BoardPins::InfraredTx);
constexpr uint8_t IrBits[] = {32, 12, 32, 12, 20};
constexpr const char* IrNames[] = {"NEC", "SONY", "SAMSUNG", "RC5", "RC6"};
constexpr const char* LedColors[] = {"OFF", "RED", "GREEN", "BLUE", "WHITE"};

int hexValue(char key) {
    key = static_cast<char>(std::toupper(static_cast<unsigned char>(key)));
    if (key >= '0' && key <= '9') return key - '0';
    if (key >= 'A' && key <= 'F') return key - 'A' + 10;
    return -1;
}
}  // namespace

void InfraredTool::enter() {
    if (!pins_.acquire(BoardPins::InfraredTx, PinOwner::Infrared)) {
        std::strcpy(host_.statusBuffer(), "Built-in IR TX unavailable");
        host_.draw(true);
        return;
    }
    pins_.setOutput(BoardPins::InfraredTx, PinOwner::Infrared, false);
    gIrSender.begin();
    protocol_ = 0;
    bits_ = IrBits[protocol_];
    code_ = 0x20DF10EFULL;
    std::strcpy(host_.statusBuffer(), "Default code is LG power (NEC)");
    host_.draw(true);
}

void InfraredTool::leave() {
    pins_.releaseAll(PinOwner::Infrared);
}

void InfraredTool::tick(const BitPirateInput& input) {
    if (input.tab) {
        protocol_ = static_cast<uint8_t>((protocol_ + 1) % (sizeof(IrBits) / sizeof(IrBits[0])));
        bits_ = IrBits[protocol_];
        if (bits_ < 64) code_ &= (1ULL << bits_) - 1ULL;
        std::strcpy(host_.statusBuffer(), "Protocol changed; verify code and bit order");
        host_.draw(true);
        return;
    }
    const char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (upper == 'X') {
        code_ = 0;
        std::strcpy(host_.statusBuffer(), "IR code cleared");
        host_.draw(true);
        return;
    }
    const int nibble = hexValue(input.key);
    if (nibble >= 0) {
        code_ = (code_ << 4) | static_cast<uint8_t>(nibble);
        if (bits_ < 64) code_ &= (1ULL << bits_) - 1ULL;
        host_.draw(true);
    }
    if (input.enter) send();
}

void InfraredTool::send() {
    switch (protocol_) {
        case 0: gIrSender.sendNEC(code_, bits_, 0); break;
        case 1: gIrSender.sendSony(code_, bits_, 2); break;
        case 2: gIrSender.sendSAMSUNG(code_, bits_, 0); break;
        case 3: gIrSender.sendRC5(code_, bits_, 0); break;
        case 4: gIrSender.sendRC6(code_, bits_, 0); break;
        default: return;
    }
    std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                  "IR sent: %08llX", static_cast<unsigned long long>(code_));
    host_.draw(true);
}

void InfraredTool::drawBody() {
    auto& d = M5.Display;
    d.setCursor(8, 31); d.printf("Built-in IR TX G44  %s", IrNames[protocol_]);
    d.setCursor(8, 50); d.printf("Code: %08llX", static_cast<unsigned long long>(code_));
    d.setCursor(8, 66); d.printf("Bits: %u", bits_);
    d.setCursor(8, 83); d.print("HEX keys append | X clear");
    d.setCursor(8, 96); d.print("TAB protocol | ENTER send");
}

void AudioLedTool::enter() {
    if (!pins_.acquire(BoardPins::RgbLed, PinOwner::Diagnostics)) {
        std::strcpy(host_.statusBuffer(), "RGB diagnostic pin unavailable");
        host_.draw(true);
        return;
    }
    microphoneLevel_ = 0;
    ledIndex_ = 0;
    sampling_ = false;
    setLed(0);
    std::strcpy(host_.statusBuffer(), "Built-in diagnostics ready");
    host_.draw(true);
}

void AudioLedTool::leave() {
    M5.Mic.end();
    M5.Speaker.end();
    sampling_ = false;
    rgbLedWrite(BoardPins::RgbLed, 0, 0, 0);
    pins_.releaseAll(PinOwner::Diagnostics);
}

void AudioLedTool::tick(const BitPirateInput& input) {
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (key == 'T') {
        M5.Mic.end();
        sampling_ = false;
        M5.Speaker.begin();
        M5.Speaker.tone(880.0f, 250);
        std::strcpy(host_.statusBuffer(), "Played 880Hz test tone");
        host_.draw(true);
    } else if (key == 'M') {
        if (!sampling_) sampleMicrophone();
    } else if (key == 'L') {
        ledIndex_ = static_cast<uint8_t>((ledIndex_ + 1) % 5);
        setLed(ledIndex_);
        std::strcpy(host_.statusBuffer(), "RGB LED color changed");
        host_.draw(true);
    }
}

void AudioLedTool::poll() {
    if (sampling_) sampleMicrophone();
}

void AudioLedTool::sampleMicrophone() {
    constexpr size_t Samples = 320;
    if (!sampling_) {
        M5.Speaker.end();
        if (!M5.Mic.begin()) {
            std::strcpy(host_.statusBuffer(), "Microphone init failed");
            host_.draw(true);
            return;
        }
        queueIndex_ = 0;
        queuedBuffers_ = 0;
        sampling_ = true;
        std::strcpy(host_.statusBuffer(), "Sampling microphone...");
        host_.draw(true);
        return;
    }

    if (!M5.Mic.record(pcm_[queueIndex_], Samples, 16000)) {
        return;
    }
    queueIndex_ = static_cast<uint8_t>((queueIndex_ + 1) % 3);
    if (queuedBuffers_ < 2) {
        ++queuedBuffers_;
        return;
    }

    int16_t* completed = pcm_[queueIndex_];
    M5.Mic.end();
    sampling_ = false;
    int32_t peak = 0;
    for (size_t i = 0; i < Samples; ++i) {
        const int32_t sample = completed[i];
        peak = std::max<int32_t>(peak, sample < 0 ? -sample : sample);
    }
    microphoneLevel_ = static_cast<uint16_t>(std::min<int32_t>(100, peak * 100 / 32767));
    std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                  "Microphone peak: %u%%", microphoneLevel_);
    host_.draw(true);
}

void AudioLedTool::setLed(uint8_t index) {
    static constexpr uint8_t Colors[][3] = {
        {0, 0, 0}, {32, 0, 0}, {0, 32, 0}, {0, 0, 32}, {24, 24, 24},
    };
    index = std::min<uint8_t>(index, 4);
    rgbLedWrite(BoardPins::RgbLed, Colors[index][0], Colors[index][1], Colors[index][2]);
}

void AudioLedTool::drawBody() {
    auto& d = M5.Display;
    d.setCursor(8, 31); d.print("Built-in I2S mic / speaker");
    d.setCursor(8, 49); d.printf("Mic peak: %u%%", microphoneLevel_);
    d.setCursor(8, 65); d.printf("RGB LED: %s", LedColors[ledIndex_]);
    d.setCursor(8, 83); d.print("T speaker tone | M mic sample");
    d.setCursor(8, 96); d.print("L cycle RGB LED");
}

void StorageTool::enter() {
    const uint8_t pins[] = {BoardPins::SdCs, BoardPins::SdMosi, BoardPins::SdMiso, BoardPins::SdClock};
    for (uint8_t pin : pins) {
        if (!pins_.acquire(pin, PinOwner::Storage)) {
            pins_.releaseAll(PinOwner::Storage);
            std::strcpy(host_.statusBuffer(), "microSD pins unavailable");
            host_.draw(true);
            return;
        }
    }
    mounted_ = false;
    listing_ = false;
    entryCount_ = 0;
    totalBytes_ = usedBytes_ = 0;
    std::strcpy(host_.statusBuffer(), "ENTER mounts microSD read-only");
    host_.draw(true);
}

void StorageTool::leave() {
    if (root_) root_.close();
    listing_ = false;
    if (mounted_) {
        SD.end();
        SPI.end();
        mounted_ = false;
    }
    pins_.releaseAll(PinOwner::Storage);
}

void StorageTool::tick(const BitPirateInput& input) {
    if (input.enter && !listing_) inspect();
}

void StorageTool::inspect() {
    if (mounted_) {
        if (root_) root_.close();
        SD.end();
        SPI.end();
        mounted_ = false;
    }
    SPI.begin(BoardPins::SdClock, BoardPins::SdMiso, BoardPins::SdMosi, BoardPins::SdCs);
    if (!SD.begin(BoardPins::SdCs, SPI, 20000000)) {
        std::strcpy(host_.statusBuffer(), "microSD mount failed");
        host_.draw(true);
        return;
    }
    mounted_ = true;
    totalBytes_ = SD.totalBytes();
    usedBytes_ = SD.usedBytes();
    entryCount_ = 0;
    root_ = SD.open("/");
    if (!root_ || !root_.isDirectory()) {
        std::strcpy(host_.statusBuffer(), "microSD root directory unavailable");
        host_.draw(true);
        return;
    }
    listing_ = true;
    std::strcpy(host_.statusBuffer(), "microSD mounted; listing root...");
    host_.draw(true);
}

void StorageTool::poll() {
    if (!listing_) return;
    File entry = root_.openNextFile();
    if (entry && entryCount_ < 5) {
        std::snprintf(entries_[entryCount_], sizeof(entries_[entryCount_]),
                      "%c %.21s", entry.isDirectory() ? 'D' : 'F', entry.name());
        ++entryCount_;
        entry.close();
        host_.draw(false);
        return;
    }
    if (entry) entry.close();
    root_.close();
    listing_ = false;
    std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                  "microSD mounted; %u root entries shown", entryCount_);
    host_.draw(true);
}

void StorageTool::drawBody() {
    auto& d = M5.Display;
    d.setCursor(8, 29); d.printf("microSD: %s  %llu/%lluMB", mounted_ ? "mounted" : "not mounted",
                                usedBytes_ / 1048576ULL, totalBytes_ / 1048576ULL);
    int y = 40;
    for (uint8_t i = 0; i < entryCount_ && i < 5; ++i) {
        d.setCursor(8, y); d.printf("%.35s", entries_[i]);
        y += 12;
    }
    d.setCursor(8, 99); d.print("ENTER: mount and list root (read-only)");
}

void PinInfoTool::enter() {
    std::strcpy(host_.statusBuffer(), "Built-in pins stay protected");
    host_.draw(true);
}

void PinInfoTool::drawBody() {
    auto& d = M5.Display;
    d.setCursor(8, 29); d.print("G1 GPIO1: SDA / RX / DATA");
    d.setCursor(8, 44); d.print("G2 GPIO2: SCL / TX / CLOCK");
    d.setCursor(8, 59); d.print("IR TX: G44   RGB: G21");
    d.setCursor(8, 74); d.print("microSD: G12/G14/G39/G40");
    d.setCursor(8, 89); d.print("Logic: 3.3V only; always share GND");
}
