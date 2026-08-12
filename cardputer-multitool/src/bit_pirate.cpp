#include "bit_pirate.h"

#include <BLEDevice.h>
#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>
#include <WiFi.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <esp32-hal-rgb-led.h>

namespace {
constexpr char MenuKeys[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E'};
constexpr const char* MenuLabels[] = {
    "GPIO / DIO", "I2C tools", "UART terminal", "Half-duplex UART",
    "PWM / Servo", "Infrared TX", "1-Wire", "Wi-Fi scan",
    "Bluetooth scan", "Audio / RGB LED", "SD card", "CAN / TWAI",
    "2-Wire monitor", "Pin information",
};
constexpr uint8_t MenuItemCount = sizeof(MenuKeys) / sizeof(MenuKeys[0]);
constexpr uint8_t MenuPageSize = 5;
}

PinManager::PinManager() {
    for (auto& owner : owners_) owner = PinOwner::Free;
}

bool PinManager::isAllowed(uint8_t pin, PinOwner owner) const {
    if (owner == PinOwner::Free || pin >= 49) return false;
    if (pin == BoardPins::GroveSdaRx || pin == BoardPins::GroveSclTx) return true;
    if (pin == BoardPins::InfraredTx) return owner == PinOwner::Infrared;
    if (pin == BoardPins::RgbLed) return owner == PinOwner::Diagnostics;
    if (pin == BoardPins::SdCs || pin == BoardPins::SdMosi ||
        pin == BoardPins::SdMiso || pin == BoardPins::SdClock) {
        return owner == PinOwner::Storage;
    }
    return false;
}

bool PinManager::acquire(uint8_t pin, PinOwner owner) {
    if (!isAvailable(pin, owner)) return false;
    owners_[pin] = owner;
    return true;
}

void PinManager::release(uint8_t pin, PinOwner owner) {
    if (pin >= 49 || owners_[pin] != owner) return;
    pinMode(pin, INPUT);
    owners_[pin] = PinOwner::Free;
}

void PinManager::releaseAll(PinOwner owner) {
    for (uint8_t pin = 0; pin < 49; ++pin) release(pin, owner);
}

bool PinManager::isAvailable(uint8_t pin, PinOwner owner) const {
    return isAllowed(pin, owner) && (owners_[pin] == PinOwner::Free || owners_[pin] == owner);
}

const char* PinManager::description(uint8_t pin) const {
    if (pin == BoardPins::GroveSdaRx) return "G1 Grove SDA/RX";
    if (pin == BoardPins::GroveSclTx) return "G2 Grove SCL/TX";
    if (pin == BoardPins::InfraredTx) return "G44 built-in IR TX";
    if (pin == BoardPins::RgbLed) return "G21 built-in RGB";
    if (pin == BoardPins::SdCs || pin == BoardPins::SdMosi ||
        pin == BoardPins::SdMiso || pin == BoardPins::SdClock) return "Built-in microSD";
    return "Protected";
}

bool PinManager::setInput(uint8_t pin, PinOwner owner, bool pullUp, bool pullDown) {
    if (pin >= 49 || owners_[pin] != owner) return false;
    pinMode(pin, pullUp ? INPUT_PULLUP : (pullDown ? INPUT_PULLDOWN : INPUT));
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
    menuIndex_ = 0;
    std::strcpy(status_, "Hi-Z: exposed pins are safe");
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
    std::strcpy(status_, "Hi-Z: exposed pins are safe");
    draw(true);
    return false;
}

void BitPirateTools::tick(const BitPirateInput& input) {
    pollMode();
    if (mode_ == Mode::Menu) {
        bool changed = false;
        if (input.up && menuIndex_ > 0) {
            --menuIndex_;
            changed = true;
        } else if (input.down && menuIndex_ + 1 < MenuItemCount) {
            ++menuIndex_;
            changed = true;
        } else if (input.tab) {
            const uint8_t nextPage = static_cast<uint8_t>((menuIndex_ / MenuPageSize + 1) * MenuPageSize);
            menuIndex_ = nextPage < MenuItemCount ? nextPage : 0;
            changed = true;
        } else if (input.enter) {
            openMenuItem(menuIndex_);
            return;
        } else if (input.key != 0) {
            const char key = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
            for (uint8_t index = 0; index < MenuItemCount; ++index) {
                if (MenuKeys[index] == key) {
                    menuIndex_ = index;
                    openMenuItem(index);
                    return;
                }
            }
        }
        if (changed) draw(true);
        return;
    }

    switch (mode_) {
        case Mode::Gpio: tickGpio(input); break;
        case Mode::I2c: tickI2c(input); break;
        case Mode::Uart: tickUart(input, false); break;
        case Mode::HdUart: tickUart(input, true); break;
        case Mode::Pwm: tickPwm(input); break;
        case Mode::Infrared: tickInfrared(input); break;
        case Mode::OneWire: tickOneWire(input); break;
        case Mode::TwoWire: tickTwoWire(input); break;
        case Mode::Wifi: tickWifi(input); break;
        case Mode::Bluetooth: tickBluetooth(input); break;
        case Mode::AudioLed: tickAudioLed(input); break;
        case Mode::Storage: tickStorage(input); break;
        case Mode::Can: tickCan(input); break;
        case Mode::PinInfo: break;
        case Mode::Menu: break;
    }
}

void BitPirateTools::openMenuItem(uint8_t index) {
    switch (index) {
        case 0: enterGpio(); break;
        case 1: enterI2c(); break;
        case 2: enterUart(false); break;
        case 3: enterUart(true); break;
        case 4: enterPwm(); break;
        case 5: enterInfrared(); break;
        case 6: enterOneWire(); break;
        case 7: enterWifi(); break;
        case 8: enterBluetooth(); break;
        case 9: enterAudioLed(); break;
        case 10: enterStorage(); break;
        case 11: enterCan(); break;
        case 12: enterTwoWire(); break;
        case 13: enterPinInfo(); break;
        default: break;
    }
}

void BitPirateTools::pollMode() {
    if (mode_ == Mode::Gpio && gpioPulseActive_) pollGpioPulse();
    else if (mode_ == Mode::I2c && scanActive_) scanNextAddress();
    else if (mode_ == Mode::Uart || mode_ == Mode::HdUart) pollUart();
    if (mode_ == Mode::HdUart && halfDuplexTransmitting_ &&
        static_cast<int32_t>(millis() - halfDuplexRxAt_) >= 0) finishHalfDuplexTransmit();
    if (mode_ == Mode::OneWire && oneWireScanActive_) pollOneWireScan();
    else if (mode_ == Mode::OneWire && temperaturePending_ &&
             static_cast<int32_t>(millis() - temperatureReadyAt_) >= 0) finishTemperatureRead();
    else if (mode_ == Mode::TwoWire && twoWireRunning_) pollTwoWire();
    else if (mode_ == Mode::Wifi && wifiScanning_) pollWifi();
    else if (mode_ == Mode::Bluetooth && bleScanning_) pollBluetooth();
    else if (mode_ == Mode::AudioLed && microphoneSampling_) sampleMicrophone();
    else if (mode_ == Mode::Storage && storageListing_) pollStorage();
    else if (mode_ == Mode::Can && canRunning_) pollCan();
}

void BitPirateTools::cleanupMode() {
    if (mode_ == Mode::I2c) {
        Wire.end();
        scanActive_ = false;
    }
    if (mode_ == Mode::Gpio) stopGpioPulse();
    if (mode_ == Mode::Uart || mode_ == Mode::HdUart) {
        Serial1.end();
        halfDuplexTransmitting_ = false;
    }
    if (mode_ == Mode::Pwm) stopPwm();
    if (mode_ == Mode::Wifi) {
        WiFi.scanDelete();
        WiFi.disconnect(true, false);
        WiFi.mode(WIFI_OFF);
        wifiScanning_ = false;
    }
    if (mode_ == Mode::Bluetooth && bleInitialized_) {
        BLEScan* scan = BLEDevice::getScan();
        if (scan != nullptr) {
            scan->stop();
            scan->clearResults();
        }
        BLEDevice::deinit(false);
        bleInitialized_ = false;
        bleScanning_ = false;
    }
    if (mode_ == Mode::AudioLed) {
        M5.Mic.end();
        M5.Speaker.end();
        microphoneSampling_ = false;
        rgbLedWrite(BoardPins::RgbLed, 0, 0, 0);
    }
    if (mode_ == Mode::Storage) {
        if (storageRoot_) storageRoot_.close();
        storageListing_ = false;
        if (storageMounted_) {
            SD.end();
            SPI.end();
            storageMounted_ = false;
        }
    }
    if (mode_ == Mode::Can) stopCan();
    if (mode_ == Mode::TwoWire) {
        detachInterrupt(BoardPins::GroveSclTx);
        twoWireRunning_ = false;
    }
    temperaturePending_ = false;
    oneWireScanActive_ = false;
    oneWireBus_.reset();

    pins_.releaseAll(PinOwner::Gpio);
    pins_.releaseAll(PinOwner::I2c);
    pins_.releaseAll(PinOwner::Uart);
    pins_.releaseAll(PinOwner::HdUart);
    pins_.releaseAll(PinOwner::Pwm);
    pins_.releaseAll(PinOwner::OneWire);
    pins_.releaseAll(PinOwner::TwoWire);
    pins_.releaseAll(PinOwner::Infrared);
    pins_.releaseAll(PinOwner::Storage);
    pins_.releaseAll(PinOwner::Diagnostics);
    pins_.releaseAll(PinOwner::Can);
}

void BitPirateTools::draw(bool force) {
    const uint32_t now = millis();
    if (!force && now - lastDrawAt_ < 120) return;
    lastDrawAt_ = now;

    auto& display = M5.Display;
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_ORANGE, TFT_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 5);
    display.print("BIT PIRATE");
    display.setTextSize(1);
    display.setTextColor(TFT_WHITE, TFT_BLACK);

    switch (mode_) {
        case Mode::Menu: drawMenu(); break;
        case Mode::Gpio: drawGpio(); break;
        case Mode::I2c: drawI2c(); break;
        case Mode::Uart: drawUart(false); break;
        case Mode::HdUart: drawUart(true); break;
        case Mode::Pwm: drawPwm(); break;
        case Mode::Infrared: drawInfrared(); break;
        case Mode::OneWire: drawOneWire(); break;
        case Mode::TwoWire: drawTwoWire(); break;
        case Mode::Wifi: drawWifi(); break;
        case Mode::Bluetooth: drawBluetooth(); break;
        case Mode::AudioLed: drawAudioLed(); break;
        case Mode::Storage: drawStorage(); break;
        case Mode::Can: drawCan(); break;
        case Mode::PinInfo: drawPinInfo(); break;
    }

    display.setTextColor(TFT_YELLOW, TFT_BLACK);
    display.setCursor(8, 108);
    display.printf("%.38s", status_);
    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.setCursor(8, 122);
    display.print(mode_ == Mode::Menu ? "Fn+UP/DOWN | Fn+ENTER | TAB page" : "DEL/ESC: back (auto Hi-Z)");
}

void BitPirateTools::drawMenu() {
    auto& display = M5.Display;
    const uint8_t first = static_cast<uint8_t>((menuIndex_ / MenuPageSize) * MenuPageSize);
    const uint8_t last = std::min<uint8_t>(MenuItemCount, first + MenuPageSize);
    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.setCursor(201, 12);
    display.printf("%u/3", first / MenuPageSize + 1);
    for (uint8_t index = first; index < last; ++index) {
        const int y = 31 + static_cast<int>(index - first) * 15;
        const bool selected = index == menuIndex_;
        if (selected) display.fillRoundRect(5, y - 2, 229, 13, 3, TFT_DARKGREY);
        display.setTextColor(selected ? TFT_WHITE : TFT_LIGHTGREY, selected ? TFT_DARKGREY : TFT_BLACK);
        display.setCursor(9, y);
        display.printf("%c  %s", MenuKeys[index], MenuLabels[index]);
    }
}

void BitPirateTools::drawGpio() {
    auto& d = M5.Display;
    d.setCursor(8, 31); d.printf("G%u  %s", gpioPin_, gpioModeLabel());
    d.setCursor(8, 46); d.printf("Digital: %s  ADC: %u", gpioValue_ ? "HIGH" : "LOW", gpioAnalog_);
    d.setCursor(8, 61); d.printf("High pulse: %lu us", gpioPulseUs_);
    d.setCursor(8, 81); d.print("P pin | M mode | H/L output");
    d.setCursor(8, 94); d.print("A ADC | F measure HIGH pulse");
}

void BitPirateTools::drawI2c() {
    auto& d = M5.Display;
    const char* field = i2cField_ == I2cField::Address ? "ADDR" : (i2cField_ == I2cField::Register ? "REG" : "VALUE");
    d.setCursor(8, 31); d.printf("G1 SDA G2 SCL %lukHz", i2cFrequency_ / 1000);
    d.setCursor(8, 46); d.printf("A:%02X R:%02X V:%02X [%s]", i2cAddress_, i2cRegister_, i2cValue_, field);
    d.setCursor(8, 61); d.printf("Read:");
    for (uint8_t i = 0; i < i2cReadCount_ && i < 6; ++i) d.printf(" %02X", i2cRead_[i]);
    d.setCursor(8, 76); d.print("Scan:");
    for (uint8_t i = 0; i < foundCount_ && i < 6; ++i) d.printf(" %02X", found_[i]);
    d.setCursor(8, 92); d.printf("S scan R read%u W write F speed L len", i2cReadLength_);
}

void BitPirateTools::drawUart(bool halfDuplex) {
    static constexpr uint32_t BaudRates[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400};
    auto& d = M5.Display;
    d.setCursor(8, 29); d.printf("%s %lu 8N1%s", halfDuplex ? "HD G1" : "RX:G1 TX:G2",
                                BaudRates[uartBaudIndex_], halfDuplexTransmitting_ ? " TX" : "");
    d.setCursor(8, 44); d.printf("RX: %.34s", serialOutput_ + (serialOutputLength_ > 34 ? serialOutputLength_ - 34 : 0));
    d.setCursor(8, 72); d.printf("> %.34s", serialInput_);
    d.setCursor(8, 90); d.print("ENTER send CRLF | TAB baud | C clear");
}

void BitPirateTools::drawPwm() {
    static constexpr uint32_t Frequencies[] = {50, 100, 1000, 10000, 25000};
    auto& d = M5.Display;
    d.setCursor(8, 31); d.printf("G%u  %s  %s", pwmPin_, pwmKind_ == PwmKind::Pwm ? "PWM" : "SERVO", pwmRunning_ ? "ON" : "OFF");
    d.setCursor(8, 48); d.printf("Frequency: %lu Hz", Frequencies[pwmFrequencyIndex_]);
    d.setCursor(8, 64); d.printf("Duty: %u%%  Angle: %u", pwmDuty_, servoAngle_);
    d.setCursor(8, 82); d.print("ENTER on/off | P pin | M kind");
    d.setCursor(8, 95); d.print("F freq | arrows adjust value");
}

void BitPirateTools::drawInfrared() {
    static constexpr const char* Names[] = {"NEC", "SONY", "SAMSUNG", "RC5", "RC6"};
    auto& d = M5.Display;
    d.setCursor(8, 31); d.printf("Built-in IR TX G44  %s", Names[irProtocol_]);
    d.setCursor(8, 50); d.printf("Code: %08llX", static_cast<unsigned long long>(irCode_));
    d.setCursor(8, 66); d.printf("Bits: %u", irBits_);
    d.setCursor(8, 83); d.print("HEX keys append | X clear");
    d.setCursor(8, 96); d.print("TAB protocol | ENTER send");
}

void BitPirateTools::drawOneWire() {
    auto& d = M5.Display;
    d.setCursor(8, 31); d.printf("1-Wire data: G1  found:%u", oneWireTotal_);
    int y = 47;
    for (uint8_t i = 0; i < oneWireCount_ && i < 3; ++i) {
        d.setCursor(8, y); d.printf("%02X:", oneWireAddresses_[i][0]);
        for (uint8_t b = 1; b < 5; ++b) d.printf("%02X", oneWireAddresses_[i][b]);
        y += 14;
    }
    d.setCursor(8, 89);
    if (isnan(temperatureC_)) d.print("Temp: --"); else d.printf("Temp: %.2f C", temperatureC_);
    d.setCursor(128, 89); d.print("ENTER scan | T temp");
}

void BitPirateTools::drawTwoWire() {
    auto& d = M5.Display;
    d.setCursor(8, 31); d.printf("2-Wire DATA:G1 CLOCK:G2 %s", twoWireRunning_ ? "RUN" : "PAUSE");
    d.setCursor(8, 49); d.printf("Sample edge: %s", twoWireFallingEdge_ ? "FALLING" : "RISING");
    d.setCursor(8, 66); d.printf("Clock edges: %lu", twoWireEdges_);
    d.setCursor(8, 81); d.printf("Last %u bits: %08lX", twoWireBits_, twoWireShift_);
    d.setCursor(8, 96); d.print("ENTER run | TAB edge | C clear");
}

void BitPirateTools::drawWifi() {
    auto& d = M5.Display;
    d.setCursor(8, 29); d.printf("Wi-Fi 2.4GHz  found:%u", wifiCount_);
    int y = 40;
    for (uint8_t i = 0; i < wifiCount_ && i < 5; ++i) {
        d.setCursor(8, y); d.printf("%c ch%u %ddB %.17s", wifiOpen_[i] ? 'O' : 'L', wifiChannel_[i], wifiRssi_[i], wifiSsid_[i]);
        y += 12;
    }
    d.setCursor(8, 99); d.print("ENTER: passive network scan");
}

void BitPirateTools::drawBluetooth() {
    auto& d = M5.Display;
    d.setCursor(8, 29); d.printf("BLE advertisements  found:%u", bleCount_);
    int y = 40;
    for (uint8_t i = 0; i < bleCount_ && i < 5; ++i) {
        d.setCursor(8, y); d.printf("%ddB %.12s %.8s", bleRssi_[i], bleName_[i], bleAddress_[i] + 9);
        y += 12;
    }
    d.setCursor(8, 99); d.print("ENTER: BLE advertisement scan");
}

void BitPirateTools::drawAudioLed() {
    static constexpr const char* Colors[] = {"OFF", "RED", "GREEN", "BLUE", "WHITE"};
    auto& d = M5.Display;
    d.setCursor(8, 31); d.print("Built-in I2S mic / speaker");
    d.setCursor(8, 49); d.printf("Mic peak: %u%%", microphoneLevel_);
    d.setCursor(8, 65); d.printf("RGB LED: %s", Colors[diagnosticLedIndex_]);
    d.setCursor(8, 83); d.print("T speaker tone | M mic sample");
    d.setCursor(8, 96); d.print("L cycle RGB LED");
}

void BitPirateTools::drawStorage() {
    auto& d = M5.Display;
    d.setCursor(8, 29); d.printf("microSD: %s  %llu/%lluMB", storageMounted_ ? "mounted" : "not mounted",
                                storageUsedBytes_ / 1048576ULL, storageTotalBytes_ / 1048576ULL);
    int y = 40;
    for (uint8_t i = 0; i < storageEntryCount_ && i < 5; ++i) {
        d.setCursor(8, y); d.printf("%.35s", storageEntry_[i]);
        y += 12;
    }
    d.setCursor(8, 99); d.print("ENTER: mount and list root (read-only)");
}

void BitPirateTools::drawCan() {
    static constexpr uint16_t Rates[] = {100, 125, 250, 500, 1000};
    auto& d = M5.Display;
    d.setCursor(8, 29); d.printf("CAN G2:TX G1:RX %uk", Rates[canRateIndex_]);
    d.setCursor(8, 44); d.printf("%s  %s  RX:%lu", canRunMode_ == CanRunMode::ListenOnly ? "LISTEN" : "NORMAL",
                                canRunning_ ? "RUN" : "STOP", canRxCount_);
    d.setCursor(8, 59); d.printf("Last %03lX [%u]", canLastId_, canLastLength_);
    d.setCursor(8, 74); for (uint8_t i = 0; i < canLastLength_; ++i) d.printf("%02X ", canLastData_[i]);
    d.setCursor(8, 90); d.print("ENTER run | TAB rate | M mode | T test");
}

void BitPirateTools::enterPinInfo() {
    cleanupMode();
    mode_ = Mode::PinInfo;
    std::strcpy(status_, "Built-in pins stay protected");
    draw(true);
}

void BitPirateTools::drawPinInfo() {
    auto& d = M5.Display;
    d.setCursor(8, 29); d.print("G1 GPIO1: SDA / RX / DATA");
    d.setCursor(8, 44); d.print("G2 GPIO2: SCL / TX / CLOCK");
    d.setCursor(8, 59); d.print("IR TX: G44   RGB: G21");
    d.setCursor(8, 74); d.print("microSD: G12/G14/G39/G40");
    d.setCursor(8, 89); d.print("Logic: 3.3V only; always share GND");
}
