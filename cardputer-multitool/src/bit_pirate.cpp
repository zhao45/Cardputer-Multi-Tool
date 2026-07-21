#include "bit_pirate.h"

#include <M5Unified.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

PinManager::PinManager() {
    for (auto& owner : owners_) {
        owner = PinOwner::Free;
    }
}

bool PinManager::acquire(uint8_t pin, PinOwner owner) {
    if (!isAvailable(pin) || owner == PinOwner::Free) {
        return false;
    }
    owners_[pin] = owner;
    return true;
}

void PinManager::release(uint8_t pin, PinOwner owner) {
    if (pin >= 49 || owners_[pin] != owner) {
        return;
    }
    pinMode(pin, INPUT);
    owners_[pin] = PinOwner::Free;
}

void PinManager::releaseAll(PinOwner owner) {
    for (uint8_t pin = 0; pin < 49; ++pin) {
        release(pin, owner);
    }
}

bool PinManager::isAvailable(uint8_t pin) const {
    if (pin != BoardPins::GroveSdaRx && pin != BoardPins::GroveSclTx) {
        return false;
    }
    return owners_[pin] == PinOwner::Free;
}

const char* PinManager::description(uint8_t pin) const {
    if (pin == BoardPins::GroveSdaRx) return "G1 Grove SDA/RX";
    if (pin == BoardPins::GroveSclTx) return "G2 Grove SCL/TX";
    return "Protected";
}

bool PinManager::setInput(uint8_t pin, PinOwner owner, bool pullUp) {
    if (pin >= 49 || owners_[pin] != owner) return false;
    pinMode(pin, pullUp ? INPUT_PULLUP : INPUT);
    return true;
}

bool PinManager::setOutput(uint8_t pin, PinOwner owner, bool high) {
    if (pin >= 49 || owners_[pin] != owner) return false;
    pinMode(pin, OUTPUT);
    digitalWrite(pin, high ? HIGH : LOW);
    return true;
}

bool PinManager::write(uint8_t pin, PinOwner owner, bool high) {
    if (pin >= 49 || owners_[pin] != owner) return false;
    digitalWrite(pin, high ? HIGH : LOW);
    return true;
}

bool PinManager::read(uint8_t pin, PinOwner owner, bool& high) const {
    if (pin >= 49 || owners_[pin] != owner) return false;
    high = digitalRead(pin) == HIGH;
    return true;
}

void BitPirateTools::enter() {
    cleanupMode();
    mode_ = Mode::Menu;
    std::strcpy(status_, "Hi-Z: pins are safe");
    draw(true);
}

void BitPirateTools::leave() {
    cleanupMode();
    mode_ = Mode::Menu;
}

bool BitPirateTools::back() {
    if (mode_ == Mode::Menu) {
        leave();
        return true;
    }
    cleanupMode();
    mode_ = Mode::Menu;
    std::strcpy(status_, "Hi-Z: pins are safe");
    draw(true);
    return false;
}

void BitPirateTools::tick(char key, bool enterPressed) {
    if (mode_ == Mode::Menu) {
        if (key == '1') enterGpio();
        else if (key == '2') enterI2c();
        else if (key == '3') enterUart();
    } else if (mode_ == Mode::Gpio) {
        tickGpio(key);
    } else if (mode_ == Mode::I2c) {
        tickI2c(enterPressed);
    } else if (mode_ == Mode::Uart) {
        tickUart(key, enterPressed);
    }
    draw(false);
}

void BitPirateTools::enterGpio() {
    cleanupMode();
    mode_ = Mode::Gpio;
    gpioPin_ = BoardPins::GroveSdaRx;
    gpioMode_ = GpioMode::Input;
    if (!pins_.acquire(gpioPin_, PinOwner::Gpio)) {
        std::strcpy(status_, "GPIO pin unavailable");
        return;
    }
    pins_.setInput(gpioPin_, PinOwner::Gpio);
    std::strcpy(status_, "GPIO ready");
    draw(true);
}

void BitPirateTools::tickGpio(char key) {
    key = static_cast<char>(std::toupper(static_cast<unsigned char>(key)));
    if (key == 'P') {
        pins_.release(gpioPin_, PinOwner::Gpio);
        gpioPin_ = gpioPin_ == BoardPins::GroveSdaRx ? BoardPins::GroveSclTx : BoardPins::GroveSdaRx;
        if (!pins_.acquire(gpioPin_, PinOwner::Gpio)) {
            std::strcpy(status_, "GPIO pin unavailable");
            return;
        }
        pins_.setInput(gpioPin_, PinOwner::Gpio);
        gpioMode_ = GpioMode::Input;
    } else if (key == 'M') {
        if (gpioMode_ == GpioMode::Input) {
            gpioMode_ = GpioMode::PullUp;
            pins_.setInput(gpioPin_, PinOwner::Gpio, true);
        } else if (gpioMode_ == GpioMode::PullUp) {
            gpioMode_ = GpioMode::Output;
            gpioValue_ = false;
            pins_.setOutput(gpioPin_, PinOwner::Gpio, false);
        } else {
            gpioMode_ = GpioMode::Input;
            pins_.setInput(gpioPin_, PinOwner::Gpio);
        }
    } else if (gpioMode_ == GpioMode::Output && (key == 'H' || key == 'L')) {
        gpioValue_ = key == 'H';
        pins_.write(gpioPin_, PinOwner::Gpio, gpioValue_);
    }
    if (gpioMode_ != GpioMode::Output) {
        pins_.read(gpioPin_, PinOwner::Gpio, gpioValue_);
    }
    draw(true);
}

void BitPirateTools::enterI2c() {
    cleanupMode();
    mode_ = Mode::I2c;
    if (!pins_.acquire(BoardPins::GroveSdaRx, PinOwner::I2c) ||
        !pins_.acquire(BoardPins::GroveSclTx, PinOwner::I2c)) {
        pins_.releaseAll(PinOwner::I2c);
        std::strcpy(status_, "I2C pins unavailable");
        return;
    }
    Wire.begin(BoardPins::GroveSdaRx, BoardPins::GroveSclTx, config_.i2cFrequency);
    std::strcpy(status_, "ENTER to scan");
    draw(true);
}

void BitPirateTools::tickI2c(bool enterPressed) {
    if (enterPressed && !scanActive_) {
        startI2cScan();
    }
    if (scanActive_) {
        scanNextAddress();
    }
}

void BitPirateTools::startI2cScan() {
    foundCount_ = 0;
    scanAddress_ = 0x08;
    scanActive_ = true;
    std::strcpy(status_, "Scanning...");
    draw(true);
}

void BitPirateTools::scanNextAddress() {
    Wire.beginTransmission(scanAddress_);
    const uint8_t result = Wire.endTransmission();
    if (result == 0 && foundCount_ < sizeof(found_)) {
        found_[foundCount_++] = scanAddress_;
    }
    if (++scanAddress_ > 0x77) {
        scanActive_ = false;
        std::snprintf(status_, sizeof(status_), "Scan complete: %u found", foundCount_);
        draw(true);
    }
}

void BitPirateTools::enterUart() {
    cleanupMode();
    mode_ = Mode::Uart;
    if (!pins_.acquire(BoardPins::GroveSdaRx, PinOwner::Uart) ||
        !pins_.acquire(BoardPins::GroveSclTx, PinOwner::Uart)) {
        pins_.releaseAll(PinOwner::Uart);
        std::strcpy(status_, "UART pins unavailable");
        return;
    }
    Serial1.begin(config_.uartBaud, SERIAL_8N1, BoardPins::GroveSdaRx, BoardPins::GroveSclTx);
    serialInputLength_ = 0;
    serialOutputLength_ = 0;
    serialInput_[0] = '\0';
    serialOutput_[0] = '\0';
    std::strcpy(status_, "UART ready");
    draw(true);
}

void BitPirateTools::tickUart(char key, bool enterPressed) {
    while (Serial1.available() > 0) {
        const int value = Serial1.read();
        if (value >= 0) appendSerial(static_cast<char>(value));
    }

    if (enterPressed) {
        Serial1.write(reinterpret_cast<const uint8_t*>(serialInput_), serialInputLength_);
        Serial1.write('\r');
        Serial1.write('\n');
        serialInputLength_ = 0;
        serialInput_[0] = '\0';
        std::strcpy(status_, "Sent with CRLF");
        draw(true);
    } else if (key >= 32 && key <= 126 && serialInputLength_ < sizeof(serialInput_) - 1) {
        serialInput_[serialInputLength_++] = key;
        serialInput_[serialInputLength_] = '\0';
        draw(true);
    }
}

void BitPirateTools::appendSerial(char value) {
    if (value != '\n' && value != '\r' && (value < 32 || value > 126)) {
        value = '.';
    }
    if (serialOutputLength_ >= sizeof(serialOutput_) - 1) {
        std::memmove(serialOutput_, serialOutput_ + 1, sizeof(serialOutput_) - 2);
        serialOutputLength_ = sizeof(serialOutput_) - 2;
    }
    serialOutput_[serialOutputLength_++] = value;
    serialOutput_[serialOutputLength_] = '\0';
}

void BitPirateTools::cleanupMode() {
    if (mode_ == Mode::I2c) {
        Wire.end();
        scanActive_ = false;
    } else if (mode_ == Mode::Uart) {
        Serial1.end();
    }
    pins_.releaseAll(PinOwner::Gpio);
    pins_.releaseAll(PinOwner::I2c);
    pins_.releaseAll(PinOwner::Uart);
}

const char* BitPirateTools::gpioModeLabel() const {
    if (gpioMode_ == GpioMode::Input) return "INPUT";
    if (gpioMode_ == GpioMode::PullUp) return "INPUT_PULLUP";
    return "OUTPUT";
}

void BitPirateTools::draw(bool force) {
    const uint32_t now = millis();
    if (!force && now - lastDrawAt_ < 150) return;
    lastDrawAt_ = now;

    auto& display = M5.Display;
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_ORANGE, TFT_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 7);
    display.print("BIT PIRATE");
    display.setTextSize(1);
    display.setTextColor(TFT_WHITE, TFT_BLACK);

    if (mode_ == Mode::Menu) {
        display.setCursor(8, 34); display.print("Mode: Hi-Z (safe)");
        display.setCursor(8, 53); display.print("1  GPIO");
        display.setCursor(8, 68); display.print("2  I2C Scanner");
        display.setCursor(8, 83); display.print("3  UART Terminal");
    } else if (mode_ == Mode::Gpio) {
        display.setCursor(8, 34); display.printf("Pin: G%u", gpioPin_);
        display.setCursor(8, 49); display.printf("Mode: %s", gpioModeLabel());
        display.setCursor(8, 64); display.printf("Value: %s", gpioValue_ ? "HIGH" : "LOW");
        display.setCursor(8, 83); display.print("P pin | M mode | H/L output");
    } else if (mode_ == Mode::I2c) {
        display.setCursor(8, 34); display.printf("SDA:G1 SCL:G2 %lukHz", config_.i2cFrequency / 1000);
        display.setCursor(8, 49); display.print("Found:");
        int x = 54;
        for (uint8_t index = 0; index < foundCount_; ++index) {
            display.setCursor(x, 49);
            display.printf("%02X ", found_[index]);
            x += 27;
        }
        display.setCursor(8, 83); display.print("ENTER: non-blocking scan");
    } else if (mode_ == Mode::Uart) {
        display.setCursor(8, 31); display.printf("%lu 8N1 RX:G1 TX:G2", config_.uartBaud);
        display.setCursor(8, 45); display.printf("RX: %.34s", serialOutput_ + (serialOutputLength_ > 34 ? serialOutputLength_ - 34 : 0));
        display.setCursor(8, 75); display.printf("> %.34s", serialInput_);
        display.setCursor(8, 91); display.print("ENTER: send CRLF");
    }

    display.setTextColor(TFT_YELLOW, TFT_BLACK);
    display.setCursor(8, 108);
    display.printf("%.38s", status_);
    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.setCursor(8, 122);
    display.print("DEL/ESC: back (auto Hi-Z)");
}
