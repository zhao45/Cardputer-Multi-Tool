#include "bit_pirate.h"

#include <M5Unified.h>
#include <OneWire.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <driver/gpio.h>
#include <driver/twai.h>

namespace {
constexpr uint32_t BaudRates[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400};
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
}

void BitPirateTools::enterPwm() {
    cleanupMode();
    mode_ = Mode::Pwm;
    pwmPin_ = BoardPins::GroveSdaRx;
    pwmKind_ = PwmKind::Pwm;
    pwmDuty_ = 50;
    servoAngle_ = 90;
    pwmFrequencyIndex_ = 2;
    pwmRunning_ = false;
    if (!pins_.acquire(pwmPin_, PinOwner::Pwm)) {
        std::strcpy(status_, "PWM pin unavailable");
        return;
    }
    pins_.setInput(pwmPin_, PinOwner::Pwm);
    std::strcpy(status_, "ENTER starts output; load safely");
    draw(true);
}

void BitPirateTools::tickPwm(const BitPirateInput& input) {
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (input.enter) {
        if (pwmRunning_) stopPwm(); else applyPwm();
    } else if (key == 'P') {
        stopPwm();
        pins_.release(pwmPin_, PinOwner::Pwm);
        pwmPin_ = pwmPin_ == BoardPins::GroveSdaRx ? BoardPins::GroveSclTx : BoardPins::GroveSdaRx;
        pins_.acquire(pwmPin_, PinOwner::Pwm);
        pins_.setInput(pwmPin_, PinOwner::Pwm);
        std::snprintf(status_, sizeof(status_), "Selected G%u", pwmPin_);
    } else if (key == 'M') {
        stopPwm();
        pwmKind_ = pwmKind_ == PwmKind::Pwm ? PwmKind::Servo : PwmKind::Pwm;
        std::strcpy(status_, pwmKind_ == PwmKind::Pwm ? "PWM mode" : "Servo mode (50Hz)");
    } else if (key == 'F' && pwmKind_ == PwmKind::Pwm) {
        pwmFrequencyIndex_ = static_cast<uint8_t>((pwmFrequencyIndex_ + 1) % (sizeof(PwmFrequencies) / sizeof(PwmFrequencies[0])));
        if (pwmRunning_) applyPwm();
    } else if (input.left || input.down || input.right || input.up) {
        const int delta = (input.right || input.up) ? 5 : -5;
        if (pwmKind_ == PwmKind::Pwm) pwmDuty_ = static_cast<uint8_t>(std::clamp<int>(pwmDuty_ + delta, 0, 100));
        else servoAngle_ = static_cast<uint8_t>(std::clamp<int>(servoAngle_ + delta, 0, 180));
        if (pwmRunning_) applyPwm();
    }
    draw(true);
}

void BitPirateTools::applyPwm() {
    ledcDetach(pwmPin_);
    if (pwmKind_ == PwmKind::Pwm) {
        if (!ledcAttach(pwmPin_, PwmFrequencies[pwmFrequencyIndex_], 8)) {
            std::strcpy(status_, "PWM timer allocation failed");
            pwmRunning_ = false;
            return;
        }
        ledcWrite(pwmPin_, static_cast<uint32_t>(pwmDuty_) * 255 / 100);
    } else {
        if (!ledcAttach(pwmPin_, 50, 16)) {
            std::strcpy(status_, "Servo timer allocation failed");
            pwmRunning_ = false;
            return;
        }
        const uint32_t pulseUs = 500 + static_cast<uint32_t>(servoAngle_) * 2000 / 180;
        ledcWrite(pwmPin_, pulseUs * 65535 / 20000);
    }
    pwmRunning_ = true;
    std::strcpy(status_, pwmKind_ == PwmKind::Pwm ? "PWM output active" : "Servo pulse active");
}

void BitPirateTools::stopPwm() {
    if (pwmRunning_) ledcDetach(pwmPin_);
    pwmRunning_ = false;
    if (pins_.isAvailable(pwmPin_, PinOwner::Pwm)) pins_.setInput(pwmPin_, PinOwner::Pwm);
}

void BitPirateTools::enterOneWire() {
    cleanupMode();
    mode_ = Mode::OneWire;
    if (!pins_.acquire(BoardPins::GroveSdaRx, PinOwner::OneWire)) {
        std::strcpy(status_, "1-Wire pin unavailable");
        return;
    }
    pins_.setInput(BoardPins::GroveSdaRx, PinOwner::OneWire, true);
    oneWireBus_.emplace(BoardPins::GroveSdaRx);
    oneWireCount_ = oneWireTotal_ = 0;
    temperaturePending_ = false;
    temperatureC_ = NAN;
    std::strcpy(status_, "Use a 4.7k pull-up to 3.3V");
    draw(true);
}

void BitPirateTools::tickOneWire(const BitPirateInput& input) {
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (input.enter && !oneWireScanActive_) scanOneWire();
    else if (key == 'T' && !oneWireScanActive_ && !temperaturePending_) startTemperatureRead();
}

void BitPirateTools::scanOneWire() {
    oneWireCount_ = oneWireTotal_ = 0;
    oneWireBus_->reset_search();
    oneWireScanActive_ = true;
    std::strcpy(status_, "1-Wire scan running...");
    draw(true);
}

void BitPirateTools::pollOneWireScan() {
    uint8_t address[8];
    if (!oneWireBus_ || !oneWireBus_->search(address)) {
        oneWireScanActive_ = false;
        std::snprintf(status_, sizeof(status_), "1-Wire scan: %u valid ROM(s)", oneWireTotal_);
        draw(true);
        return;
    }
    if (OneWire::crc8(address, 7) == address[7]) {
        ++oneWireTotal_;
        if (oneWireCount_ < 4) std::memcpy(oneWireAddresses_[oneWireCount_++], address, 8);
        draw(false);
    }
}

void BitPirateTools::startTemperatureRead() {
    uint8_t index = 0xFF;
    for (uint8_t i = 0; i < oneWireCount_; ++i) {
        const uint8_t family = oneWireAddresses_[i][0];
        if (family == 0x10 || family == 0x22 || family == 0x28) {
            index = i;
            break;
        }
    }
    if (index == 0xFF) {
        std::strcpy(status_, "Scan first; no DS18x20 found");
        draw(true);
        return;
    }
    if (index != 0) std::swap(oneWireAddresses_[0], oneWireAddresses_[index]);
    oneWireBus_->reset();
    oneWireBus_->select(oneWireAddresses_[0]);
    oneWireBus_->write(0x44, 1);
    temperaturePending_ = true;
    temperatureReadyAt_ = millis() + 750;
    std::strcpy(status_, "Temperature conversion running...");
    draw(true);
}

void BitPirateTools::finishTemperatureRead() {
    temperaturePending_ = false;
    uint8_t data[9];
    if (!oneWireBus_) {
        std::strcpy(status_, "1-Wire bus unavailable");
        draw(true);
        return;
    }
    oneWireBus_->reset();
    oneWireBus_->select(oneWireAddresses_[0]);
    oneWireBus_->write(0xBE);
    for (uint8_t i = 0; i < 9; ++i) data[i] = oneWireBus_->read();
    if (OneWire::crc8(data, 8) != data[8]) {
        std::strcpy(status_, "Temperature CRC error");
        draw(true);
        return;
    }
    int16_t raw = static_cast<int16_t>((data[1] << 8) | data[0]);
    if (oneWireAddresses_[0][0] == 0x10) {
        // DS18S20 stores a 9-bit value. Use COUNT_REMAIN when available to
        // extend it to the same 1/16 C representation as DS18B20/DS1822.
        raw <<= 3;
        if (data[7] == 0x10) raw = static_cast<int16_t>((raw & 0xFFF0) + 12 - data[6]);
    } else {
        // Mask undefined low bits when DS18B20/DS1822 uses reduced resolution.
        const uint8_t resolution = data[4] & 0x60;
        if (resolution == 0x00) raw &= ~7;
        else if (resolution == 0x20) raw &= ~3;
        else if (resolution == 0x40) raw &= ~1;
    }
    temperatureC_ = raw / 16.0f;
    std::snprintf(status_, sizeof(status_), "Temperature: %.2f C", temperatureC_);
    draw(true);
}

void BitPirateTools::enterTwoWire() {
    cleanupMode();
    mode_ = Mode::TwoWire;
    if (!pins_.acquire(BoardPins::GroveSdaRx, PinOwner::TwoWire) ||
        !pins_.acquire(BoardPins::GroveSclTx, PinOwner::TwoWire)) {
        pins_.releaseAll(PinOwner::TwoWire);
        std::strcpy(status_, "2-Wire pins unavailable");
        return;
    }
    // A monitor must not add pull resistors or drive an unknown target bus.
    pins_.setInput(BoardPins::GroveSdaRx, PinOwner::TwoWire);
    pins_.setInput(BoardPins::GroveSclTx, PinOwner::TwoWire);
    twoWireFallingEdge_ = false;
    twoWireEdges_ = twoWireShift_ = 0;
    twoWireBits_ = 0;
    portENTER_CRITICAL(&gTwoWireMux);
    gTwoWireEdges = 0;
    gTwoWireShift = 0;
    gTwoWireBits = 0;
    portEXIT_CRITICAL(&gTwoWireMux);
    attachTwoWireMonitor();
    std::strcpy(status_, "Passive monitor; target supplies pull-ups");
    draw(true);
}

void BitPirateTools::attachTwoWireMonitor() {
    detachInterrupt(BoardPins::GroveSclTx);
    attachInterrupt(BoardPins::GroveSclTx, sampleTwoWireData,
                    twoWireFallingEdge_ ? FALLING : RISING);
    twoWireRunning_ = true;
}

void BitPirateTools::tickTwoWire(const BitPirateInput& input) {
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    bool changed = false;
    if (input.enter) {
        if (twoWireRunning_) {
            detachInterrupt(BoardPins::GroveSclTx);
            twoWireRunning_ = false;
            std::strcpy(status_, "2-Wire monitor paused");
        } else {
            attachTwoWireMonitor();
            std::strcpy(status_, "2-Wire monitor running");
        }
        changed = true;
    } else if (input.tab) {
        const bool wasRunning = twoWireRunning_;
        if (wasRunning) detachInterrupt(BoardPins::GroveSclTx);
        twoWireFallingEdge_ = !twoWireFallingEdge_;
        if (wasRunning) attachTwoWireMonitor();
        std::strcpy(status_, twoWireFallingEdge_ ? "Sampling falling clock edges" : "Sampling rising clock edges");
        changed = true;
    } else if (key == 'C') {
        portENTER_CRITICAL(&gTwoWireMux);
        gTwoWireEdges = 0;
        gTwoWireShift = 0;
        gTwoWireBits = 0;
        portEXIT_CRITICAL(&gTwoWireMux);
        twoWireEdges_ = twoWireShift_ = 0;
        twoWireBits_ = 0;
        std::strcpy(status_, "2-Wire capture cleared");
        changed = true;
    }
    if (changed) draw(true);
}

void BitPirateTools::pollTwoWire() {
    uint32_t edges;
    uint32_t shift;
    uint8_t bits;
    portENTER_CRITICAL(&gTwoWireMux);
    edges = gTwoWireEdges;
    shift = gTwoWireShift;
    bits = gTwoWireBits;
    portEXIT_CRITICAL(&gTwoWireMux);
    const bool changed = edges != twoWireEdges_;
    twoWireEdges_ = edges;
    twoWireShift_ = shift;
    twoWireBits_ = bits;
    if (changed) draw(false);
}

void BitPirateTools::enterCan() {
    cleanupMode();
    mode_ = Mode::Can;
    canRateIndex_ = 3;
    canRunMode_ = CanRunMode::ListenOnly;
    canRunning_ = false;
    canRxCount_ = canLastId_ = 0;
    canLastLength_ = 0;
    std::strcpy(status_, "External 3.3V CAN transceiver required");
    draw(true);
}

void BitPirateTools::tickCan(const BitPirateInput& input) {
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (input.enter) {
        if (canRunning_) stopCan(); else startCan();
    } else if (input.tab && !canRunning_) {
        canRateIndex_ = static_cast<uint8_t>((canRateIndex_ + 1) % (sizeof(CanRates) / sizeof(CanRates[0])));
        std::snprintf(status_, sizeof(status_), "CAN rate: %u kbit/s", CanRates[canRateIndex_]);
    } else if (key == 'M' && !canRunning_) {
        canRunMode_ = canRunMode_ == CanRunMode::ListenOnly ? CanRunMode::Normal : CanRunMode::ListenOnly;
        std::strcpy(status_, canRunMode_ == CanRunMode::ListenOnly ? "Listen-only: cannot transmit" : "Normal mode: bus transmission enabled");
    } else if (key == 'T') {
        transmitCanTestFrame();
    }
    draw(true);
}

void BitPirateTools::startCan() {
    if (!pins_.acquire(BoardPins::GroveSdaRx, PinOwner::Can) ||
        !pins_.acquire(BoardPins::GroveSclTx, PinOwner::Can)) {
        pins_.releaseAll(PinOwner::Can);
        std::strcpy(status_, "CAN pins unavailable");
        return;
    }
    const twai_mode_t mode = canRunMode_ == CanRunMode::ListenOnly ? TWAI_MODE_LISTEN_ONLY : TWAI_MODE_NORMAL;
    twai_general_config_t general = TWAI_GENERAL_CONFIG_DEFAULT(
        static_cast<gpio_num_t>(BoardPins::GroveSclTx),
        static_cast<gpio_num_t>(BoardPins::GroveSdaRx), mode);
    twai_timing_config_t timing;
    switch (canRateIndex_) {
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
        std::snprintf(status_, sizeof(status_), "CAN start failed: %d", static_cast<int>(result));
        return;
    }
    canRunning_ = true;
    std::strcpy(status_, canRunMode_ == CanRunMode::ListenOnly ? "CAN listening" : "CAN normal mode running");
}

void BitPirateTools::stopCan() {
    if (canRunning_) {
        twai_stop();
        twai_driver_uninstall();
    }
    canRunning_ = false;
    pins_.releaseAll(PinOwner::Can);
}

void BitPirateTools::pollCan() {
    bool changed = false;
    for (uint8_t i = 0; i < 4; ++i) {
        twai_message_t message{};
        if (twai_receive(&message, 0) != ESP_OK) break;
        ++canRxCount_;
        canLastId_ = message.identifier;
        canLastLength_ = std::min<uint8_t>(message.data_length_code, 8);
        std::memcpy(canLastData_, message.data, canLastLength_);
        changed = true;
    }
    if (changed) draw(false);
}

void BitPirateTools::transmitCanTestFrame() {
    if (!canRunning_ || canRunMode_ != CanRunMode::Normal) {
        std::strcpy(status_, "Start CAN in NORMAL mode first");
        return;
    }
    twai_message_t message{};
    message.identifier = 0x123;
    message.data_length_code = 8;
    for (uint8_t i = 0; i < 8; ++i) message.data[i] = i;
    const esp_err_t result = twai_transmit(&message, 0);
    std::strcpy(status_, result == ESP_OK ? "Sent test frame 123:00..07" : "CAN transmit failed");
}
