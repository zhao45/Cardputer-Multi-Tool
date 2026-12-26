#include "gpio_tool.h"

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

void GpioTool::enter() {


    gpioPin_ = BoardPins::GroveSdaRx;
    gpioMode_ = Mode::Input;
    gpioPulseUs_ = 0;
    if (!pins_.acquire(gpioPin_, PinOwner::Gpio)) {
        std::strcpy(host_.statusBuffer(), "GPIO pin unavailable");
        return;
    }
    pins_.setInput(gpioPin_, PinOwner::Gpio);
    pins_.read(gpioPin_, PinOwner::Gpio, gpioValue_);
    gpioAnalog_ = analogRead(gpioPin_);
    std::strcpy(host_.statusBuffer(), "GPIO ready; 3.3V logic only");
    host_.draw(true);
}

void GpioTool::tick(const BitPirateInput& input) {
    const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    bool changed = false;
    if (key == 'P') {
        stopPulse();
        pins_.release(gpioPin_, PinOwner::Gpio);
        gpioPin_ = gpioPin_ == BoardPins::GroveSdaRx ? BoardPins::GroveSclTx : BoardPins::GroveSdaRx;
        if (!pins_.acquire(gpioPin_, PinOwner::Gpio)) {
            std::strcpy(host_.statusBuffer(), "GPIO pin unavailable");
            return;
        }
        gpioMode_ = Mode::Input;
        pins_.setInput(gpioPin_, PinOwner::Gpio);
        changed = true;
    } else if (key == 'M') {
        stopPulse();
        if (gpioMode_ == Mode::Input) {
            gpioMode_ = Mode::PullUp;
            pins_.setInput(gpioPin_, PinOwner::Gpio, true);
        } else if (gpioMode_ == Mode::PullUp) {
            gpioMode_ = Mode::PullDown;
            pins_.setInput(gpioPin_, PinOwner::Gpio, false, true);
        } else if (gpioMode_ == Mode::PullDown) {
            gpioMode_ = Mode::Output;
            gpioValue_ = false;
            pins_.setOutput(gpioPin_, PinOwner::Gpio, false);
        } else {
            gpioMode_ = Mode::Input;
            pins_.setInput(gpioPin_, PinOwner::Gpio);
        }
        changed = true;
    } else if (gpioMode_ == Mode::Output && (key == 'H' || key == 'L')) {
        gpioValue_ = key == 'H';
        pins_.write(gpioPin_, PinOwner::Gpio, gpioValue_);
        changed = true;
    } else if (key == 'A' && gpioMode_ != Mode::Output) {
        gpioAnalog_ = analogRead(gpioPin_);
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "ADC sample: %u", gpioAnalog_);
        changed = true;
    } else if (key == 'F' && gpioMode_ != Mode::Output) {
        measurePulse();
        changed = true;
    }
    if (gpioMode_ != Mode::Output) pins_.read(gpioPin_, PinOwner::Gpio, gpioValue_);
    if (changed) host_.draw(true);
}

const char* GpioTool::modeLabel() const {
    switch (gpioMode_) {
        case Mode::Input: return "INPUT";
        case Mode::PullUp: return "PULLUP";
        case Mode::PullDown: return "PULLDOWN";
        case Mode::Output: return "OUTPUT";
    }
    return "INPUT";
}

void GpioTool::measurePulse() {
    stopPulse();
    portENTER_CRITICAL(&gPulseMux);
    gPulsePin = gpioPin_;
    gPulseRiseUs = 0;
    gPulseWidthUs = 0;
    gPulseDone = false;
    portEXIT_CRITICAL(&gPulseMux);
    attachInterrupt(gpioPin_, captureGpioPulse, CHANGE);
    gpioPulseActive_ = true;
    gpioPulseDeadline_ = millis() + 100;
    std::strcpy(host_.statusBuffer(), "Waiting up to 100ms for HIGH pulse...");
}

void GpioTool::pollPulse() {
    bool done;
    uint32_t width;
    portENTER_CRITICAL(&gPulseMux);
    done = gPulseDone;
    width = gPulseWidthUs;
    portEXIT_CRITICAL(&gPulseMux);
    if (done) {
        stopPulse();
        gpioPulseUs_ = width;
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "HIGH pulse: %lu us", gpioPulseUs_);
        host_.draw(true);
    } else if (static_cast<int32_t>(millis() - gpioPulseDeadline_) >= 0) {
        stopPulse();
        gpioPulseUs_ = 0;
        std::strcpy(host_.statusBuffer(), "No complete HIGH pulse within 100ms");
        host_.draw(true);
    }
}

void GpioTool::stopPulse() {
    if (gpioPulseActive_) detachInterrupt(gpioPin_);
    gpioPulseActive_ = false;
}


void GpioTool::drawBody() {
    auto& d = M5.Display;
    d.setCursor(8, 31); d.printf("G%u  %s", gpioPin_, modeLabel());
    d.setCursor(8, 46); d.printf("Digital: %s  ADC: %u", gpioValue_ ? "HIGH" : "LOW", gpioAnalog_);
    d.setCursor(8, 61); d.printf("High pulse: %lu us", gpioPulseUs_);
    d.setCursor(8, 81); d.print("P pin | M mode | H/L output");
    d.setCursor(8, 94); d.print("A ADC | F measure HIGH pulse");
}

void GpioTool::leave() {
    stopPulse();
    pins_.releaseAll(PinOwner::Gpio);
}

void GpioTool::poll() {
    if (gpioPulseActive_) pollPulse();
}
