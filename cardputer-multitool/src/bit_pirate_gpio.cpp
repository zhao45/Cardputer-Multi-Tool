#include "bit_pirate.h"

#include <M5Unified.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <driver/gpio.h>

namespace {
volatile uint8_t gPulsePin = BoardPins::GroveSdaRx;
volatile uint32_t gPulseRiseUs = 0;
volatile uint32_t gPulseWidthUs = 0;
volatile bool gPulseDone = false;
portMUX_TYPE gPulseMux = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR captureGpioPulse() {
    const uint32_t now = micros();
    portENTER_CRITICAL_ISR(&gPulseMux);
    if (gpio_get_level(static_cast<gpio_num_t>(gPulsePin)) != 0) {
        gPulseRiseUs = now;
    } else if (gPulseRiseUs != 0) {
        gPulseWidthUs = now - gPulseRiseUs;
        gPulseDone = true;
    }
    portEXIT_CRITICAL_ISR(&gPulseMux);
}

}

void BitPirateTools::enterGpio() {
    cleanupMode();
    mode_ = Mode::Gpio;
    gpioPin_ = BoardPins::GroveSdaRx;
    gpioMode_ = GpioMode::Input;
    gpioPulseUs_ = 0;
    if (!pins_.acquire(gpioPin_, PinOwner::Gpio)) {
        std::strcpy(status_, "GPIO pin unavailable");
        return;
    }
    pins_.setInput(gpioPin_, PinOwner::Gpio);
    pins_.read(gpioPin_, PinOwner::Gpio, gpioValue_);
    gpioAnalog_ = analogRead(gpioPin_);
    std::strcpy(status_, "GPIO ready; 3.3V logic only");
    draw(true);
}

void BitPirateTools::tickGpio(const BitPirateInput& input) {
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    bool changed = false;
    if (key == 'P') {
        stopGpioPulse();
        pins_.release(gpioPin_, PinOwner::Gpio);
        gpioPin_ = gpioPin_ == BoardPins::GroveSdaRx ? BoardPins::GroveSclTx : BoardPins::GroveSdaRx;
        if (!pins_.acquire(gpioPin_, PinOwner::Gpio)) {
            std::strcpy(status_, "GPIO pin unavailable");
            return;
        }
        gpioMode_ = GpioMode::Input;
        pins_.setInput(gpioPin_, PinOwner::Gpio);
        changed = true;
    } else if (key == 'M') {
        stopGpioPulse();
        if (gpioMode_ == GpioMode::Input) {
            gpioMode_ = GpioMode::PullUp;
            pins_.setInput(gpioPin_, PinOwner::Gpio, true);
        } else if (gpioMode_ == GpioMode::PullUp) {
            gpioMode_ = GpioMode::PullDown;
            pins_.setInput(gpioPin_, PinOwner::Gpio, false, true);
        } else if (gpioMode_ == GpioMode::PullDown) {
            gpioMode_ = GpioMode::Output;
            gpioValue_ = false;
            pins_.setOutput(gpioPin_, PinOwner::Gpio, false);
        } else {
            gpioMode_ = GpioMode::Input;
            pins_.setInput(gpioPin_, PinOwner::Gpio);
        }
        changed = true;
    } else if (gpioMode_ == GpioMode::Output && (key == 'H' || key == 'L')) {
        gpioValue_ = key == 'H';
        pins_.write(gpioPin_, PinOwner::Gpio, gpioValue_);
        changed = true;
    } else if (key == 'A' && gpioMode_ != GpioMode::Output) {
        gpioAnalog_ = analogRead(gpioPin_);
        std::snprintf(status_, sizeof(status_), "ADC sample: %u", gpioAnalog_);
        changed = true;
    } else if (key == 'F' && gpioMode_ != GpioMode::Output) {
        measureGpioPulse();
        changed = true;
    }
    if (gpioMode_ != GpioMode::Output) pins_.read(gpioPin_, PinOwner::Gpio, gpioValue_);
    if (changed) draw(true);
}

const char* BitPirateTools::gpioModeLabel() const {
    switch (gpioMode_) {
        case GpioMode::Input: return "INPUT";
        case GpioMode::PullUp: return "PULLUP";
        case GpioMode::PullDown: return "PULLDOWN";
        case GpioMode::Output: return "OUTPUT";
    }
    return "INPUT";
}

void BitPirateTools::measureGpioPulse() {
    stopGpioPulse();
    portENTER_CRITICAL(&gPulseMux);
    gPulsePin = gpioPin_;
    gPulseRiseUs = 0;
    gPulseWidthUs = 0;
    gPulseDone = false;
    portEXIT_CRITICAL(&gPulseMux);
    attachInterrupt(gpioPin_, captureGpioPulse, CHANGE);
    gpioPulseActive_ = true;
    gpioPulseDeadline_ = millis() + 100;
    std::strcpy(status_, "Waiting up to 100ms for HIGH pulse...");
}

void BitPirateTools::pollGpioPulse() {
    bool done;
    uint32_t width;
    portENTER_CRITICAL(&gPulseMux);
    done = gPulseDone;
    width = gPulseWidthUs;
    portEXIT_CRITICAL(&gPulseMux);
    if (done) {
        stopGpioPulse();
        gpioPulseUs_ = width;
        std::snprintf(status_, sizeof(status_), "HIGH pulse: %lu us", gpioPulseUs_);
        draw(true);
    } else if (static_cast<int32_t>(millis() - gpioPulseDeadline_) >= 0) {
        stopGpioPulse();
        gpioPulseUs_ = 0;
        std::strcpy(status_, "No complete HIGH pulse within 100ms");
        draw(true);
    }
}

void BitPirateTools::stopGpioPulse() {
    if (gpioPulseActive_) detachInterrupt(gpioPin_);
    gpioPulseActive_ = false;
}


void BitPirateTools::drawGpio() {
    auto& d = M5.Display;
    d.setCursor(8, 31); d.printf("G%u  %s", gpioPin_, gpioModeLabel());
    d.setCursor(8, 46); d.printf("Digital: %s  ADC: %u", gpioValue_ ? "HIGH" : "LOW", gpioAnalog_);
    d.setCursor(8, 61); d.printf("High pulse: %lu us", gpioPulseUs_);
    d.setCursor(8, 81); d.print("P pin | M mode | H/L output");
    d.setCursor(8, 94); d.print("A ADC | F measure HIGH pulse");
}
