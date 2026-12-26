#include "wired_tools.h"

#include <M5Unified.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <driver/gpio.h>
#include <driver/twai.h>

namespace {
constexpr uint32_t PwmFrequencies[] = {50, 100, 1000, 10000, 25000};
constexpr uint16_t CanRates[] = {100, 125, 250, 500, 1000};

volatile uint32_t gTwoWireEdges = 0;
volatile uint32_t gTwoWireShift = 0;
volatile uint8_t gTwoWireBits = 0;
portMUX_TYPE gTwoWireMux = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR sampleTwoWireData() {
    portENTER_CRITICAL_ISR(&gTwoWireMux);
    gTwoWireShift = (gTwoWireShift << 1) |
                    static_cast<uint32_t>(gpio_get_level(static_cast<gpio_num_t>(BoardPins::GroveSdaRx)));
    if (gTwoWireBits < 32) gTwoWireBits = static_cast<uint8_t>(gTwoWireBits + 1);
    gTwoWireEdges = gTwoWireEdges + 1;
    portEXIT_CRITICAL_ISR(&gTwoWireMux);
}
}  // namespace

void PwmTool::enter() {
    pin_ = BoardPins::GroveSdaRx;
    kind_ = Kind::Pwm;
    duty_ = 50;
    servoAngle_ = 90;
    frequencyIndex_ = 2;
    running_ = false;
    if (!pins_.acquire(pin_, PinOwner::Pwm)) {
        std::strcpy(host_.statusBuffer(), "PWM pin unavailable");
        host_.draw(true);
        return;
    }
    pins_.setInput(pin_, PinOwner::Pwm);
    std::strcpy(host_.statusBuffer(), "ENTER starts output; load safely");
    host_.draw(true);
}

void PwmTool::leave() {
    stop();
    pins_.releaseAll(PinOwner::Pwm);
}

void PwmTool::tick(const BitPirateInput& input) {
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (input.enter) {
        if (running_) stop(); else apply();
    } else if (key == 'P') {
        stop();
        pins_.release(pin_, PinOwner::Pwm);
        pin_ = pin_ == BoardPins::GroveSdaRx ? BoardPins::GroveSclTx : BoardPins::GroveSdaRx;
        pins_.acquire(pin_, PinOwner::Pwm);
        pins_.setInput(pin_, PinOwner::Pwm);
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "Selected G%u", pin_);
    } else if (key == 'M') {
        stop();
        kind_ = kind_ == Kind::Pwm ? Kind::Servo : Kind::Pwm;
        std::strcpy(host_.statusBuffer(), kind_ == Kind::Pwm ? "PWM mode" : "Servo mode (50Hz)");
    } else if (key == 'F' && kind_ == Kind::Pwm) {
        frequencyIndex_ = static_cast<uint8_t>(
            (frequencyIndex_ + 1) % (sizeof(PwmFrequencies) / sizeof(PwmFrequencies[0])));
        if (running_) apply();
    } else if (input.left || input.down || input.right || input.up) {
        const int delta = (input.right || input.up) ? 5 : -5;
        if (kind_ == Kind::Pwm) duty_ = static_cast<uint8_t>(std::clamp<int>(duty_ + delta, 0, 100));
        else servoAngle_ = static_cast<uint8_t>(std::clamp<int>(servoAngle_ + delta, 0, 180));
        if (running_) apply();
    } else {
        return;
    }
    host_.draw(true);
}

void PwmTool::apply() {
    ledcDetach(pin_);
    if (kind_ == Kind::Pwm) {
        if (!ledcAttach(pin_, PwmFrequencies[frequencyIndex_], 8)) {
            std::strcpy(host_.statusBuffer(), "PWM timer allocation failed");
            running_ = false;
            return;
        }
        ledcWrite(pin_, static_cast<uint32_t>(duty_) * 255 / 100);
    } else {
        if (!ledcAttach(pin_, 50, 16)) {
            std::strcpy(host_.statusBuffer(), "Servo timer allocation failed");
            running_ = false;
            return;
        }
        const uint32_t pulseUs = 500 + static_cast<uint32_t>(servoAngle_) * 2000 / 180;
        ledcWrite(pin_, pulseUs * 65535 / 20000);
    }
    running_ = true;
    std::strcpy(host_.statusBuffer(), kind_ == Kind::Pwm ? "PWM output active" : "Servo pulse active");
}

void PwmTool::stop() {
    if (running_) ledcDetach(pin_);
    running_ = false;
    if (pins_.isAvailable(pin_, PinOwner::Pwm)) pins_.setInput(pin_, PinOwner::Pwm);
}

void PwmTool::drawBody() {
    auto& d = M5.Display;
    d.setCursor(8, 31); d.printf("G%u  %s  %s", pin_, kind_ == Kind::Pwm ? "PWM" : "SERVO", running_ ? "ON" : "OFF");
    d.setCursor(8, 48); d.printf("Frequency: %lu Hz", PwmFrequencies[frequencyIndex_]);
    d.setCursor(8, 64); d.printf("Duty: %u%%  Angle: %u", duty_, servoAngle_);
    d.setCursor(8, 82); d.print("ENTER on/off | P pin | M kind");
    d.setCursor(8, 95); d.print("F freq | Fn+Arrows adjust");
}

void OneWireTool::enter() {
    if (!pins_.acquire(BoardPins::GroveSdaRx, PinOwner::OneWire)) {
        std::strcpy(host_.statusBuffer(), "1-Wire pin unavailable");
        host_.draw(true);
        return;
    }
    pins_.setInput(BoardPins::GroveSdaRx, PinOwner::OneWire, true);
    bus_.emplace(BoardPins::GroveSdaRx);
    count_ = total_ = 0;
    scanActive_ = false;
    temperaturePending_ = false;
    temperatureC_ = NAN;
    std::strcpy(host_.statusBuffer(), "Use a 4.7k pull-up to 3.3V");
    host_.draw(true);
}

void OneWireTool::leave() {
    temperaturePending_ = false;
    scanActive_ = false;
    bus_.reset();
    pins_.releaseAll(PinOwner::OneWire);
}

void OneWireTool::tick(const BitPirateInput& input) {
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (input.enter && !scanActive_) startScan();
    else if (key == 'T' && !scanActive_ && !temperaturePending_) startTemperatureRead();
}

void OneWireTool::poll() {
    if (scanActive_) {
        pollScan();
    } else if (temperaturePending_ && static_cast<int32_t>(millis() - temperatureReadyAt_) >= 0) {
        finishTemperatureRead();
    }
}

void OneWireTool::startScan() {
    if (!bus_) return;
    count_ = total_ = 0;
    bus_->reset_search();
    scanActive_ = true;
    std::strcpy(host_.statusBuffer(), "1-Wire scan running...");
    host_.draw(true);
}

void OneWireTool::pollScan() {
    uint8_t address[8];
    if (!bus_ || !bus_->search(address)) {
        scanActive_ = false;
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                      "1-Wire scan: %u valid ROM(s)", total_);
        host_.draw(true);
        return;
    }
    if (OneWire::crc8(address, 7) == address[7]) {
        ++total_;
        if (count_ < 4) std::memcpy(addresses_[count_++], address, 8);
        host_.draw(false);
    }
}

void OneWireTool::startTemperatureRead() {
    uint8_t index = 0xFF;
    for (uint8_t i = 0; i < count_; ++i) {
        const uint8_t family = addresses_[i][0];
        if (family == 0x10 || family == 0x22 || family == 0x28) {
            index = i;
            break;
        }
    }
    if (index == 0xFF || !bus_) {
        std::strcpy(host_.statusBuffer(), "Scan first; no DS18x20 found");
        host_.draw(true);
        return;
    }
    if (index != 0) std::swap(addresses_[0], addresses_[index]);
    bus_->reset();
    bus_->select(addresses_[0]);
    bus_->write(0x44, 1);
    temperaturePending_ = true;
    temperatureReadyAt_ = millis() + 750;
    std::strcpy(host_.statusBuffer(), "Temperature conversion running...");
    host_.draw(true);
}

void OneWireTool::finishTemperatureRead() {
    temperaturePending_ = false;
    uint8_t data[9];
    if (!bus_) {
        std::strcpy(host_.statusBuffer(), "1-Wire bus unavailable");
        host_.draw(true);
        return;
    }
    bus_->reset();
    bus_->select(addresses_[0]);
    bus_->write(0xBE);
    for (uint8_t i = 0; i < 9; ++i) data[i] = bus_->read();
    if (OneWire::crc8(data, 8) != data[8]) {
        std::strcpy(host_.statusBuffer(), "Temperature CRC error");
        host_.draw(true);
        return;
    }
    int16_t raw = static_cast<int16_t>((data[1] << 8) | data[0]);
    if (addresses_[0][0] == 0x10) {
        raw <<= 3;
        if (data[7] == 0x10) raw = static_cast<int16_t>((raw & 0xFFF0) + 12 - data[6]);
    } else {
        const uint8_t resolution = data[4] & 0x60;
        if (resolution == 0x00) raw &= ~7;
        else if (resolution == 0x20) raw &= ~3;
        else if (resolution == 0x40) raw &= ~1;
    }
    temperatureC_ = raw / 16.0f;
    std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                  "Temperature: %.2f C", temperatureC_);
    host_.draw(true);
}

void OneWireTool::drawBody() {
    auto& d = M5.Display;
    d.setCursor(8, 31); d.printf("1-Wire data: G1  found:%u", total_);
    int y = 47;
    for (uint8_t i = 0; i < count_ && i < 3; ++i) {
        d.setCursor(8, y); d.printf("%02X:", addresses_[i][0]);
        for (uint8_t b = 1; b < 5; ++b) d.printf("%02X", addresses_[i][b]);
        y += 14;
    }
    d.setCursor(8, 89);
    if (std::isnan(temperatureC_)) d.print("Temp: --");
    else d.printf("Temp: %.2f C", temperatureC_);
    d.setCursor(128, 89); d.print("ENTER scan | T temp");
}

void TwoWireTool::enter() {
    if (!pins_.acquire(BoardPins::GroveSdaRx, PinOwner::TwoWire) ||
        !pins_.acquire(BoardPins::GroveSclTx, PinOwner::TwoWire)) {
        pins_.releaseAll(PinOwner::TwoWire);
        std::strcpy(host_.statusBuffer(), "2-Wire pins unavailable");
        host_.draw(true);
        return;
    }
    pins_.setInput(BoardPins::GroveSdaRx, PinOwner::TwoWire);
    pins_.setInput(BoardPins::GroveSclTx, PinOwner::TwoWire);
    fallingEdge_ = false;
    edges_ = shift_ = 0;
    bits_ = 0;
    portENTER_CRITICAL(&gTwoWireMux);
    gTwoWireEdges = 0;
    gTwoWireShift = 0;
    gTwoWireBits = 0;
    portEXIT_CRITICAL(&gTwoWireMux);
    attachMonitor();
    std::strcpy(host_.statusBuffer(), "Passive monitor; target supplies pull-ups");
    host_.draw(true);
}

void TwoWireTool::leave() {
    detachInterrupt(BoardPins::GroveSclTx);
    running_ = false;
    pins_.releaseAll(PinOwner::TwoWire);
}

void TwoWireTool::attachMonitor() {
    detachInterrupt(BoardPins::GroveSclTx);
    attachInterrupt(BoardPins::GroveSclTx, sampleTwoWireData,
                    fallingEdge_ ? FALLING : RISING);
    running_ = true;
}

void TwoWireTool::tick(const BitPirateInput& input) {
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    bool changed = false;
    if (input.enter) {
        if (running_) {
            detachInterrupt(BoardPins::GroveSclTx);
            running_ = false;
            std::strcpy(host_.statusBuffer(), "2-Wire monitor paused");
        } else {
            attachMonitor();
            std::strcpy(host_.statusBuffer(), "2-Wire monitor running");
        }
        changed = true;
    } else if (input.tab) {
        const bool wasRunning = running_;
        if (wasRunning) detachInterrupt(BoardPins::GroveSclTx);
        fallingEdge_ = !fallingEdge_;
        if (wasRunning) attachMonitor();
        std::strcpy(host_.statusBuffer(),
                    fallingEdge_ ? "Sampling falling clock edges" : "Sampling rising clock edges");
        changed = true;
    } else if (key == 'C') {
        portENTER_CRITICAL(&gTwoWireMux);
        gTwoWireEdges = 0;
        gTwoWireShift = 0;
        gTwoWireBits = 0;
        portEXIT_CRITICAL(&gTwoWireMux);
        edges_ = shift_ = 0;
        bits_ = 0;
        std::strcpy(host_.statusBuffer(), "2-Wire capture cleared");
        changed = true;
    }
    if (changed) host_.draw(true);
}

void TwoWireTool::poll() {
    if (!running_) return;
    uint32_t edges;
    uint32_t shift;
    uint8_t bits;
    portENTER_CRITICAL(&gTwoWireMux);
    edges = gTwoWireEdges;
    shift = gTwoWireShift;
    bits = gTwoWireBits;
    portEXIT_CRITICAL(&gTwoWireMux);
    const bool changed = edges != edges_;
    edges_ = edges;
    shift_ = shift;
    bits_ = bits;
    if (changed) host_.draw(false);
}

void TwoWireTool::drawBody() {
    auto& d = M5.Display;
    d.setCursor(8, 31); d.printf("2-Wire DATA:G1 CLOCK:G2 %s", running_ ? "RUN" : "PAUSE");
    d.setCursor(8, 49); d.printf("Sample edge: %s", fallingEdge_ ? "FALLING" : "RISING");
    d.setCursor(8, 66); d.printf("Clock edges: %lu", edges_);
    d.setCursor(8, 81); d.printf("Last %u bits: %08lX", bits_, shift_);
    d.setCursor(8, 96); d.print("ENTER run | TAB edge | C clear");
}

void CanTool::enter() {
    rateIndex_ = 3;
    runMode_ = RunMode::ListenOnly;
    running_ = false;
    rxCount_ = lastId_ = 0;
    lastLength_ = 0;
    std::strcpy(host_.statusBuffer(), "External 3.3V CAN transceiver required");
    host_.draw(true);
}

void CanTool::leave() {
    stop();
}

void CanTool::tick(const BitPirateInput& input) {
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (input.enter) {
        if (running_) stop(); else start();
    } else if (input.tab && !running_) {
        rateIndex_ = static_cast<uint8_t>((rateIndex_ + 1) % (sizeof(CanRates) / sizeof(CanRates[0])));
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                      "CAN rate: %u kbit/s", CanRates[rateIndex_]);
    } else if (key == 'M' && !running_) {
        runMode_ = runMode_ == RunMode::ListenOnly ? RunMode::Normal : RunMode::ListenOnly;
        std::strcpy(host_.statusBuffer(),
                    runMode_ == RunMode::ListenOnly ? "Listen-only: cannot transmit"
                                                    : "Normal mode: bus transmission enabled");
    } else if (key == 'T') {
        transmitTestFrame();
    } else {
        return;
    }
    host_.draw(true);
}

void CanTool::start() {
    if (!pins_.acquire(BoardPins::GroveSdaRx, PinOwner::Can) ||
        !pins_.acquire(BoardPins::GroveSclTx, PinOwner::Can)) {
        pins_.releaseAll(PinOwner::Can);
        std::strcpy(host_.statusBuffer(), "CAN pins unavailable");
        return;
    }
    const twai_mode_t mode = runMode_ == RunMode::ListenOnly ? TWAI_MODE_LISTEN_ONLY : TWAI_MODE_NORMAL;
    twai_general_config_t general = TWAI_GENERAL_CONFIG_DEFAULT(
        static_cast<gpio_num_t>(BoardPins::GroveSclTx),
        static_cast<gpio_num_t>(BoardPins::GroveSdaRx), mode);
    twai_timing_config_t timing;
    switch (rateIndex_) {
        case 0: timing = TWAI_TIMING_CONFIG_100KBITS(); break;
        case 1: timing = TWAI_TIMING_CONFIG_125KBITS(); break;
        case 2: timing = TWAI_TIMING_CONFIG_250KBITS(); break;
        case 3: timing = TWAI_TIMING_CONFIG_500KBITS(); break;
        default: timing = TWAI_TIMING_CONFIG_1MBITS(); break;
    }
    twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();
    esp_err_t result = twai_driver_install(&general, &timing, &filter);
    const bool installed = result == ESP_OK;
    if (installed) result = twai_start();
    if (result != ESP_OK) {
        if (installed) twai_driver_uninstall();
        pins_.releaseAll(PinOwner::Can);
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                      "CAN start failed: %d", static_cast<int>(result));
        return;
    }
    running_ = true;
    std::strcpy(host_.statusBuffer(),
                runMode_ == RunMode::ListenOnly ? "CAN listening" : "CAN normal mode running");
}

void CanTool::stop() {
    if (running_) {
        twai_stop();
        twai_driver_uninstall();
    }
    running_ = false;
    pins_.releaseAll(PinOwner::Can);
}

void CanTool::poll() {
    if (!running_) return;
    bool changed = false;
    for (uint8_t i = 0; i < 4; ++i) {
        twai_message_t message{};
        if (twai_receive(&message, 0) != ESP_OK) break;
        ++rxCount_;
        lastId_ = message.identifier;
        lastLength_ = std::min<uint8_t>(message.data_length_code, 8);
        std::memcpy(lastData_, message.data, lastLength_);
        changed = true;
    }
    if (changed) host_.draw(false);
}

void CanTool::transmitTestFrame() {
    if (!running_ || runMode_ != RunMode::Normal) {
        std::strcpy(host_.statusBuffer(), "Start CAN in NORMAL mode first");
        return;
    }
    twai_message_t message{};
    message.identifier = 0x123;
    message.data_length_code = 8;
    for (uint8_t i = 0; i < 8; ++i) message.data[i] = i;
    const esp_err_t result = twai_transmit(&message, 0);
    std::strcpy(host_.statusBuffer(),
                result == ESP_OK ? "Sent test frame 123:00..07" : "CAN transmit failed");
}

void CanTool::drawBody() {
    auto& d = M5.Display;
    d.setCursor(8, 29); d.printf("CAN G2:TX G1:RX %uk", CanRates[rateIndex_]);
    d.setCursor(8, 44); d.printf("%s  %s  RX:%lu",
                                runMode_ == RunMode::ListenOnly ? "LISTEN" : "NORMAL",
                                running_ ? "RUN" : "STOP", rxCount_);
    d.setCursor(8, 59); d.printf("Last %03lX [%u]", lastId_, lastLength_);
    d.setCursor(8, 74); for (uint8_t i = 0; i < lastLength_; ++i) d.printf("%02X ", lastData_[i]);
    d.setCursor(8, 90); d.print("ENTER run | TAB rate | M mode | T test");
}
