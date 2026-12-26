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
#include <memory>

namespace {
IRsend gIrSender(BoardPins::InfraredTx);
constexpr uint8_t IrBits[] = {32, 12, 32, 12, 20};
constexpr const char* IrNames[] = {"NEC", "SONY", "SAMSUNG", "RC5", "RC6", "RAW"};
constexpr const char* LedColors[] = {"OFF", "RED", "GREEN", "BLUE", "WHITE"};
constexpr size_t MaxIrFileReadBytes = 8192;

int hexValue(char key) {
    key = static_cast<char>(std::toupper(static_cast<unsigned char>(key)));
    if (key >= '0' && key <= '9') return key - '0';
    if (key >= 'A' && key <= 'F') return key - 'A' + 10;
    return -1;
}

bool endsWithIrExtension(const char* name) {
    if (name == nullptr) return false;
    const size_t len = std::strlen(name);
    if (len < 4 || name[0] == '.') return false;
    return name[len - 3] == '.' &&
           std::tolower(static_cast<unsigned char>(name[len - 2])) == 'i' &&
           std::tolower(static_cast<unsigned char>(name[len - 1])) == 'r';
}

const char* baseFileName(const char* path) {
    const char* slash = std::strrchr(path, '/');
    return slash ? (slash + 1) : path;
}

class ScopedSdMount {
public:
    explicit ScopedSdMount(PinManager& pins) : pins_(pins) {
        const uint8_t sdPins[] = {
            BoardPins::SdCs, BoardPins::SdMosi, BoardPins::SdMiso, BoardPins::SdClock,
        };
        for (uint8_t pin : sdPins) {
            if (!pins_.acquire(pin, PinOwner::Storage)) {
                pins_.releaseAll(PinOwner::Storage);
                return;
            }
        }
        acquired_ = true;
        SPI.begin(BoardPins::SdClock, BoardPins::SdMiso, BoardPins::SdMosi, BoardPins::SdCs);
        mounted_ = SD.begin(BoardPins::SdCs, SPI, 20000000);
    }

    ~ScopedSdMount() {
        if (mounted_) SD.end();
        if (acquired_) {
            SPI.end();
            pins_.releaseAll(PinOwner::Storage);
        }
    }

    bool ok() const { return mounted_; }

private:
    PinManager& pins_;
    bool acquired_ = false;
    bool mounted_ = false;
};

void collectIrFilesFromDir(const char* dirPath, char paths[][36], uint8_t maxFiles, uint8_t& count) {
    File dir = SD.open(dirPath);
    if (!dir || !dir.isDirectory()) {
        if (dir) dir.close();
        return;
    }
    while (count < maxFiles) {
        File entry = dir.openNextFile();
        if (!entry) break;
        if (!entry.isDirectory()) {
            const char* rawName = baseFileName(entry.name());
            if (endsWithIrExtension(rawName)) {
                if (std::strcmp(dirPath, "/") == 0) {
                    std::snprintf(paths[count], 36, "/%.34s", rawName);
                } else {
                    std::snprintf(paths[count], 36, "%s/%.29s", dirPath, rawName);
                }
                ++count;
            }
        }
        entry.close();
    }
    dir.close();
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
    sdMode_ = false;
    irFileCount_ = 0;
    signalCount_ = 0;
    std::strcpy(host_.statusBuffer(), "Default: LG power (S loads SD .ir)");
    host_.draw(true);
}

void InfraredTool::leave() {
    pins_.releaseAll(PinOwner::Storage);
    pins_.releaseAll(PinOwner::Infrared);
}

bool InfraredTool::scanSdIrFiles() {
    irFileCount_ = 0;
    irFileIndex_ = 0;
    signalCount_ = 0;
    signalIndex_ = 0;

    {
        ScopedSdMount sd(pins_);
        if (!sd.ok()) {
            std::strcpy(host_.statusBuffer(), "microSD mount failed");
            return false;
        }
        collectIrFilesFromDir("/ir", irFilePaths_, MaxIrFiles, irFileCount_);
        collectIrFilesFromDir("/", irFilePaths_, MaxIrFiles, irFileCount_);
    }

    if (irFileCount_ == 0) {
        std::strcpy(host_.statusBuffer(), "No .ir files in /ir or / on SD");
        return false;
    }
    return loadCurrentSdFile();
}

bool InfraredTool::loadCurrentSdFile() {
    signalCount_ = 0;
    signalIndex_ = 0;
    if (irFileIndex_ >= irFileCount_) return false;

    std::unique_ptr<char[]> buffer(new (std::nothrow) char[MaxIrFileReadBytes + 1]);
    if (!buffer) {
        std::strcpy(host_.statusBuffer(), "Out of memory reading .ir file");
        return false;
    }

    size_t bytesRead = 0;
    {
        ScopedSdMount sd(pins_);
        if (!sd.ok()) {
            std::strcpy(host_.statusBuffer(), "microSD read failed");
            return false;
        }
        File file = SD.open(irFilePaths_[irFileIndex_], FILE_READ);
        if (!file) {
            std::strcpy(host_.statusBuffer(), "Cannot open selected .ir file");
            return false;
        }
        bytesRead = file.readBytes(buffer.get(), MaxIrFileReadBytes);
        file.close();
    }
    buffer[bytesRead] = '\0';

    signalCount_ = static_cast<uint8_t>(
        BitPirateParsers::parseFlipperIrText(buffer.get(), signals_, MaxIrSignals));
    if (signalCount_ == 0) {
        std::strcpy(host_.statusBuffer(), "No supported IR signals in file");
        return false;
    }

    sdMode_ = true;
    std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                  "Loaded %u btn(s) from %s", signalCount_,
                  baseFileName(irFilePaths_[irFileIndex_]));
    return true;
}

void InfraredTool::tick(const BitPirateInput& input) {
    const char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));

    if (upper == 'S') {
        scanSdIrFiles();
        host_.draw(true);
        return;
    }
    if (upper == 'M') {
        if (sdMode_) {
            sdMode_ = false;
            std::strcpy(host_.statusBuffer(), "Switched to manual HEX mode");
        } else if (signalCount_ > 0) {
            sdMode_ = true;
            std::strcpy(host_.statusBuffer(), "Switched to microSD .ir mode");
        } else {
            std::strcpy(host_.statusBuffer(), "Press S to load .ir from microSD");
        }
        host_.draw(true);
        return;
    }

    if (sdMode_) {
        if (input.up && signalCount_ > 0) {
            signalIndex_ = static_cast<uint8_t>((signalIndex_ + signalCount_ - 1) % signalCount_);
            host_.draw(true);
        } else if (input.down && signalCount_ > 0) {
            signalIndex_ = static_cast<uint8_t>((signalIndex_ + 1) % signalCount_);
            host_.draw(true);
        } else if ((input.left || input.right || input.tab) && irFileCount_ > 1) {
            if (input.left) {
                irFileIndex_ = static_cast<uint8_t>((irFileIndex_ + irFileCount_ - 1) % irFileCount_);
            } else {
                irFileIndex_ = static_cast<uint8_t>((irFileIndex_ + 1) % irFileCount_);
            }
            loadCurrentSdFile();
            host_.draw(true);
        } else if (input.enter && signalCount_ > 0) {
            sendLoadedSignal();
        }
        return;
    }

    if (input.tab) {
        protocol_ = static_cast<uint8_t>((protocol_ + 1) % (sizeof(IrBits) / sizeof(IrBits[0])));
        bits_ = IrBits[protocol_];
        if (bits_ < 64) code_ &= (1ULL << bits_) - 1ULL;
        std::strcpy(host_.statusBuffer(), "Protocol changed; check bit order");
        host_.draw(true);
        return;
    }
    if (upper == 'X') {
        code_ = 0;
        std::strcpy(host_.statusBuffer(), "IR code cleared");
        host_.draw(true);
        return;
    }
    if (input.backspace) {
        code_ >>= 4;
        host_.draw(true);
        return;
    }
    const int nibble = hexValue(input.key);
    if (nibble >= 0) {
        code_ = (code_ << 4) | static_cast<uint8_t>(nibble);
        if (bits_ < 64) code_ &= (1ULL << bits_) - 1ULL;
        host_.draw(true);
        return;
    }
    if (input.enter) sendManual();
}

void InfraredTool::sendManual() {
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

void InfraredTool::sendLoadedSignal() {
    const auto& entry = signals_[signalIndex_];
    switch (entry.protocol) {
        case BitPirateParsers::IrProtoKind::Nec:
            gIrSender.sendNEC(entry.code, entry.bits, 0);
            break;
        case BitPirateParsers::IrProtoKind::Sony:
            gIrSender.sendSony(entry.code, entry.bits, 2);
            break;
        case BitPirateParsers::IrProtoKind::Samsung:
            gIrSender.sendSAMSUNG(entry.code, entry.bits, 0);
            break;
        case BitPirateParsers::IrProtoKind::Rc5:
            gIrSender.sendRC5(entry.code, entry.bits, 0);
            break;
        case BitPirateParsers::IrProtoKind::Rc6:
            gIrSender.sendRC6(entry.code, entry.bits, 0);
            break;
        case BitPirateParsers::IrProtoKind::Raw:
            gIrSender.sendRaw(entry.rawTimings, entry.rawCount, entry.rawKhz);
            break;
    }
    std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                  "Sent [%s]", entry.name);
    host_.draw(true);
}

void InfraredTool::drawBody() {
    auto& d = M5.Display;
    if (sdMode_ && signalCount_ > 0) {
        const auto& entry = signals_[signalIndex_];
        const uint8_t pIdx = std::min<uint8_t>(static_cast<uint8_t>(entry.protocol), 5);
        d.setCursor(8, 30);
        d.printf("IR G44 [%u/%u] %.21s", irFileIndex_ + 1, irFileCount_,
                 baseFileName(irFilePaths_[irFileIndex_]));
        d.setCursor(8, 45);
        d.printf("Btn [%u/%u]: %.22s", signalIndex_ + 1, signalCount_, entry.name);
        d.setCursor(8, 61);
        if (entry.protocol == BitPirateParsers::IrProtoKind::Raw) {
            d.printf("Proto: RAW %ukHz (%u pulses)", entry.rawKhz, entry.rawCount);
        } else {
            d.printf("Proto: %-7s Code: %08llX", IrNames[pIdx],
                     static_cast<unsigned long long>(entry.code));
        }
        d.setCursor(8, 79);
        d.print("Fn+U/D button | Fn+L/R file");
        d.setCursor(8, 94);
        d.print("ENTER send | M manual | S rescan");
        return;
    }

    d.setCursor(8, 30);
    d.printf("IR TX G44 [MANUAL]  %s (%ub)", IrNames[protocol_], bits_);
    d.setCursor(8, 46);
    d.printf("Code: %08llX", static_cast<unsigned long long>(code_));
    d.setCursor(8, 64);
    d.print("0-F hex | BKSP del | X clear");
    d.setCursor(8, 79);
    d.print("TAB protocol | ENTER send");
    d.setCursor(8, 94);
    d.print("S load microSD .ir | M SD view");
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
                      "%c %.21s", entry.isDirectory() ? 'D' : 'F', baseFileName(entry.name()));
        ++entryCount_;
        entry.close();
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
    d.setCursor(8, 99); d.print("ENTER: mount & list root (read-only)");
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
