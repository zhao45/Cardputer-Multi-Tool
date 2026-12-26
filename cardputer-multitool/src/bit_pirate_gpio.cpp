#include "gpio_tool.h"

#include <M5Unified.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <driver/gpio.h>

namespace {
constexpr uint32_t MeasureWindowMs = 250;

volatile uint8_t gWavePin = BoardPins::GroveSdaRx;
volatile uint32_t gLastRiseUs = 0;
volatile uint32_t gPrevRiseUs = 0;
volatile uint32_t gLastHighUs = 0;
volatile uint64_t gTotalPeriodUs = 0;
volatile uint64_t gTotalHighUs = 0;
volatile uint32_t gPeriodCount = 0;
portMUX_TYPE gWaveMux = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR captureGpioWave() {
    const uint32_t now = micros();
    const bool high = gpio_get_level(static_cast<gpio_num_t>(gWavePin)) != 0;
    portENTER_CRITICAL_ISR(&gWaveMux);
    if (high) {
        if (gLastRiseUs != 0) {
            const uint32_t period = now - gLastRiseUs;
            if (period >= 4) {
                gTotalPeriodUs += period;
                gPeriodCount = gPeriodCount + 1;
            }
        }
        gPrevRiseUs = gLastRiseUs;
        gLastRiseUs = now;
    } else if (gLastRiseUs != 0) {
        const uint32_t width = now - gLastRiseUs;
        gLastHighUs = width;
        if (gPrevRiseUs != 0) {
            gTotalHighUs += width;
        }
    }
    portEXIT_CRITICAL_ISR(&gWaveMux);
}
}  // namespace

void GpioTool::enter() {
    gpioPin_ = BoardPins::GroveSdaRx;
    gpioMode_ = Mode::Input;
    gpioPulseUs_ = 0;
    gpioFreqHz_ = 0;
    gpioDutyPercent_ = 0;
    gpioHasFreq_ = false;
    gpioMeasureActive_ = false;
    lastInputCheckAt_ = millis();
    if (!pins_.acquire(gpioPin_, PinOwner::Gpio)) {
        std::strcpy(host_.statusBuffer(), "GPIO pin unavailable");
        host_.draw(true);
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
        stopMeasure();
        pins_.release(gpioPin_, PinOwner::Gpio);
        gpioPin_ = gpioPin_ == BoardPins::GroveSdaRx ? BoardPins::GroveSclTx : BoardPins::GroveSdaRx;
        if (!pins_.acquire(gpioPin_, PinOwner::Gpio)) {
            std::strcpy(host_.statusBuffer(), "GPIO pin unavailable");
            host_.draw(true);
            return;
        }
        gpioMode_ = Mode::Input;
        gpioPulseUs_ = 0;
        gpioFreqHz_ = 0;
        gpioHasFreq_ = false;
        pins_.setInput(gpioPin_, PinOwner::Gpio);
        gpioAnalog_ = analogRead(gpioPin_);
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "Selected G%u (INPUT)", gpioPin_);
        changed = true;
    } else if (key == 'M') {
        stopMeasure();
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
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "Mode: %s", modeLabel());
        changed = true;
    } else if (gpioMode_ == Mode::Output && (key == 'H' || key == 'L')) {
        gpioValue_ = key == 'H';
        pins_.write(gpioPin_, PinOwner::Gpio, gpioValue_);
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                      "Output G%u = %s", gpioPin_, gpioValue_ ? "HIGH" : "LOW");
        changed = true;
    } else if (key == 'A' && gpioMode_ != Mode::Output) {
        gpioAnalog_ = analogRead(gpioPin_);
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize, "ADC sample: %u", gpioAnalog_);
        changed = true;
    } else if (key == 'F' && gpioMode_ != Mode::Output && !gpioMeasureActive_) {
        startMeasure();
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

void GpioTool::startMeasure() {
    stopMeasure();
    portENTER_CRITICAL(&gWaveMux);
    gWavePin = gpioPin_;
    gLastRiseUs = 0;
    gPrevRiseUs = 0;
    gLastHighUs = 0;
    gTotalPeriodUs = 0;
    gTotalHighUs = 0;
    gPeriodCount = 0;
    portEXIT_CRITICAL(&gWaveMux);
    attachInterrupt(gpioPin_, captureGpioWave, CHANGE);
    gpioMeasureActive_ = true;
    gpioMeasureDeadline_ = millis() + MeasureWindowMs;
    std::strcpy(host_.statusBuffer(), "Sampling signal for 250ms...");
}

void GpioTool::pollMeasure() {
    if (static_cast<int32_t>(millis() - gpioMeasureDeadline_) < 0) {
        return;
    }
    stopMeasure();

    uint32_t periods;
    uint32_t lastHigh;
    uint64_t totalPeriod;
    uint64_t totalHigh;
    portENTER_CRITICAL(&gWaveMux);
    periods = gPeriodCount;
    lastHigh = gLastHighUs;
    totalPeriod = gTotalPeriodUs;
    totalHigh = gTotalHighUs;
    portEXIT_CRITICAL(&gWaveMux);

    gpioPulseUs_ = lastHigh;
    if (periods > 0 && totalPeriod > 0) {
        gpioFreqHz_ = static_cast<uint32_t>((periods * 1000000ULL + totalPeriod / 2ULL) / totalPeriod);
        const uint64_t highBasis = totalHigh > 0 ? totalHigh : (static_cast<uint64_t>(lastHigh) * periods);
        gpioDutyPercent_ = static_cast<uint8_t>(
            std::clamp<uint64_t>((highBasis * 100ULL + totalPeriod / 2ULL) / totalPeriod, 0ULL, 100ULL));
        gpioHasFreq_ = true;
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                      "%lu Hz | %u%% duty | %lu us", gpioFreqHz_, gpioDutyPercent_, gpioPulseUs_);
    } else if (lastHigh > 0) {
        gpioFreqHz_ = 0;
        gpioDutyPercent_ = 0;
        gpioHasFreq_ = false;
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                      "Single HIGH pulse: %lu us", gpioPulseUs_);
    } else {
        gpioFreqHz_ = 0;
        gpioDutyPercent_ = 0;
        gpioHasFreq_ = false;
        std::strcpy(host_.statusBuffer(), "No edges detected in 250ms");
    }
    host_.draw(true);
}

void GpioTool::stopMeasure() {
    if (gpioMeasureActive_) detachInterrupt(gpioPin_);
    gpioMeasureActive_ = false;
}

void GpioTool::drawBody() {
    auto& d = M5.Display;
    d.setCursor(8, 30);
    d.printf("G%u %-8s Lv:%-4s ADC:%u", gpioPin_, modeLabel(),
             gpioValue_ ? "HIGH" : "LOW", gpioAnalog_);
    d.setCursor(8, 45);
    if (gpioHasFreq_) {
        d.printf("Freq: %lu Hz   Duty: %u%%", gpioFreqHz_, gpioDutyPercent_);
    } else {
        d.print("Freq: -- Hz   Duty: --%");
    }
    d.setCursor(8, 60);
    d.printf("High pulse: %lu us", gpioPulseUs_);
    d.setCursor(8, 80);
    d.print("P pin | M mode | H/L output");
    d.setCursor(8, 94);
    d.print("A ADC | F freq/duty/pulse");
}

void GpioTool::leave() {
    stopMeasure();
    pins_.releaseAll(PinOwner::Gpio);
}

void GpioTool::poll() {
    if (gpioMeasureActive_) {
        pollMeasure();
        return;
    }
    const uint32_t now = millis();
    if (gpioMode_ != Mode::Output && now - lastInputCheckAt_ >= 150) {
        lastInputCheckAt_ = now;
        bool current = gpioValue_;
        if (pins_.read(gpioPin_, PinOwner::Gpio, current) && current != gpioValue_) {
            gpioValue_ = current;
            host_.draw(false);
        }
    }
}
