#include "bit_pirate.h"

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

int hexValue(char key) {
    key = static_cast<char>(std::toupper(static_cast<unsigned char>(key)));
    if (key >= '0' && key <= '9') return key - '0';
    if (key >= 'A' && key <= 'F') return key - 'A' + 10;
    return -1;
}
}

void BitPirateTools::enterInfrared() {
    cleanupMode();
    mode_ = Mode::Infrared;
    if (!pins_.acquire(BoardPins::InfraredTx, PinOwner::Infrared)) {
        std::strcpy(status_, "Built-in IR TX unavailable");
        return;
    }
    pins_.setOutput(BoardPins::InfraredTx, PinOwner::Infrared, false);
    gIrSender.begin();
    irProtocol_ = 0;
    irBits_ = IrBits[irProtocol_];
    irCode_ = 0x20DF10EFULL;
    std::strcpy(status_, "Default code is LG power (NEC)");
    draw(true);
}

void BitPirateTools::tickInfrared(const BitPirateInput& input) {
    if (input.tab) {
        irProtocol_ = static_cast<uint8_t>((irProtocol_ + 1) % (sizeof(IrBits) / sizeof(IrBits[0])));
        irBits_ = IrBits[irProtocol_];
        if (irBits_ < 64) irCode_ &= (1ULL << irBits_) - 1ULL;
        std::strcpy(status_, "Protocol changed; verify code and bit order");
        draw(true);
        return;
    }
    const char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (upper == 'X') {
        irCode_ = 0;
        std::strcpy(status_, "IR code cleared");
        draw(true);
        return;
    }
    const int nibble = hexValue(input.key);
    if (nibble >= 0) {
        irCode_ = (irCode_ << 4) | static_cast<uint8_t>(nibble);
        if (irBits_ < 64) irCode_ &= (1ULL << irBits_) - 1ULL;
        draw(true);
    }
    if (input.enter) sendInfrared();
}

void BitPirateTools::sendInfrared() {
    switch (irProtocol_) {
        case 0: gIrSender.sendNEC(irCode_, irBits_, 0); break;
        case 1: gIrSender.sendSony(irCode_, irBits_, 2); break;
        case 2: gIrSender.sendSAMSUNG(irCode_, irBits_, 0); break;
        case 3: gIrSender.sendRC5(irCode_, irBits_, 0); break;
        case 4: gIrSender.sendRC6(irCode_, irBits_, 0); break;
        default: return;
    }
    std::snprintf(status_, sizeof(status_), "IR sent: %08llX", static_cast<unsigned long long>(irCode_));
    draw(true);
}

void BitPirateTools::enterAudioLed() {
    cleanupMode();
    mode_ = Mode::AudioLed;
    if (!pins_.acquire(BoardPins::RgbLed, PinOwner::Diagnostics)) {
        std::strcpy(status_, "RGB diagnostic pin unavailable");
        return;
    }
    microphoneLevel_ = 0;
    diagnosticLedIndex_ = 0;
    setDiagnosticLed(0);
    std::strcpy(status_, "Built-in diagnostics ready");
    draw(true);
}

void BitPirateTools::tickAudioLed(const BitPirateInput& input) {
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (key == 'T') {
        M5.Mic.end();
        M5.Speaker.begin();
        M5.Speaker.tone(880.0f, 250);
        std::strcpy(status_, "Played 880Hz test tone");
        draw(true);
    } else if (key == 'M') {
        if (!microphoneSampling_) sampleMicrophone();
    } else if (key == 'L') {
        diagnosticLedIndex_ = static_cast<uint8_t>((diagnosticLedIndex_ + 1) % 5);
        setDiagnosticLed(diagnosticLedIndex_);
        std::strcpy(status_, "RGB LED color changed");
        draw(true);
    }
}

void BitPirateTools::sampleMicrophone() {
    constexpr size_t Samples = 320;
    if (!microphoneSampling_) {
        M5.Speaker.end();
        if (!M5.Mic.begin()) {
            std::strcpy(status_, "Microphone init failed");
            draw(true);
            return;
        }
        microphoneQueueIndex_ = 0;
        microphoneQueuedBuffers_ = 0;
        microphoneSampling_ = true;
        std::strcpy(status_, "Sampling microphone...");
        draw(true);
        return;
    }

    if (!M5.Mic.record(microphonePcm_[microphoneQueueIndex_], Samples, 16000)) {
        return;
    }
    microphoneQueueIndex_ = static_cast<uint8_t>((microphoneQueueIndex_ + 1) % 3);
    if (microphoneQueuedBuffers_ < 2) {
        ++microphoneQueuedBuffers_;
        return;
    }

    int16_t* completed = microphonePcm_[microphoneQueueIndex_];
    M5.Mic.end();
    microphoneSampling_ = false;
    int32_t peak = 0;
    for (size_t i = 0; i < Samples; ++i) {
        const int32_t sample = completed[i];
        peak = std::max<int32_t>(peak, sample < 0 ? -sample : sample);
    }
    microphoneLevel_ = static_cast<uint16_t>(std::min<int32_t>(100, peak * 100 / 32767));
    std::snprintf(status_, sizeof(status_), "Microphone peak: %u%%", microphoneLevel_);
    draw(true);
}

void BitPirateTools::setDiagnosticLed(uint8_t index) {
    static constexpr uint8_t Colors[][3] = {
        {0, 0, 0}, {32, 0, 0}, {0, 32, 0}, {0, 0, 32}, {24, 24, 24},
    };
    index = std::min<uint8_t>(index, 4);
    rgbLedWrite(BoardPins::RgbLed, Colors[index][0], Colors[index][1], Colors[index][2]);
}

void BitPirateTools::enterStorage() {
    cleanupMode();
    mode_ = Mode::Storage;
    const uint8_t pins[] = {BoardPins::SdCs, BoardPins::SdMosi, BoardPins::SdMiso, BoardPins::SdClock};
    for (uint8_t pin : pins) {
        if (!pins_.acquire(pin, PinOwner::Storage)) {
            pins_.releaseAll(PinOwner::Storage);
            std::strcpy(status_, "microSD pins unavailable");
            return;
        }
    }
    storageMounted_ = false;
    storageListing_ = false;
    storageEntryCount_ = 0;
    storageTotalBytes_ = storageUsedBytes_ = 0;
    std::strcpy(status_, "ENTER mounts microSD read-only");
    draw(true);
}

void BitPirateTools::tickStorage(const BitPirateInput& input) {
    if (input.enter && !storageListing_) inspectStorage();
}

void BitPirateTools::inspectStorage() {
    if (storageMounted_) {
        if (storageRoot_) storageRoot_.close();
        SD.end();
        SPI.end();
        storageMounted_ = false;
    }
    SPI.begin(BoardPins::SdClock, BoardPins::SdMiso, BoardPins::SdMosi, BoardPins::SdCs);
    if (!SD.begin(BoardPins::SdCs, SPI, 20000000)) {
        std::strcpy(status_, "microSD mount failed");
        draw(true);
        return;
    }
    storageMounted_ = true;
    storageTotalBytes_ = SD.totalBytes();
    storageUsedBytes_ = SD.usedBytes();
    storageEntryCount_ = 0;
    storageRoot_ = SD.open("/");
    if (!storageRoot_ || !storageRoot_.isDirectory()) {
        std::strcpy(status_, "microSD root directory unavailable");
        draw(true);
        return;
    }
    storageListing_ = true;
    std::strcpy(status_, "microSD mounted; listing root...");
    draw(true);
}

void BitPirateTools::pollStorage() {
    File entry = storageRoot_.openNextFile();
    if (entry && storageEntryCount_ < 5) {
        std::snprintf(storageEntry_[storageEntryCount_], sizeof(storageEntry_[storageEntryCount_]),
                      "%c %.21s", entry.isDirectory() ? 'D' : 'F', entry.name());
        ++storageEntryCount_;
        entry.close();
        draw(false);
        return;
    }
    if (entry) entry.close();
    storageRoot_.close();
    storageListing_ = false;
    std::snprintf(status_, sizeof(status_), "microSD mounted; %u root entries shown", storageEntryCount_);
    draw(true);
}
