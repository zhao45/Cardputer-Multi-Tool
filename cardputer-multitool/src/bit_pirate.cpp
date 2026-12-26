#include "bit_pirate.h"

#include <M5Unified.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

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
}  // namespace

BitPirateTools::BitPirateTools(const AppConfig& config)
    : config_(config),
      gpioTool_(pins_, *this),
      i2cTool_(pins_, config_, *this),
      uartTool_(pins_, config_, *this),
      pwmTool_(pins_, *this),
      oneWireTool_(pins_, *this),
      twoWireTool_(pins_, *this),
      canTool_(pins_, *this),
      wifiTool_(*this),
      bleTool_(*this),
      infraredTool_(pins_, *this),
      audioLedTool_(pins_, *this),
      storageTool_(pins_, *this),
      pinInfoTool_(*this) {}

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
        const bool moveUp = input.up || input.key == ';';
        const bool moveDown = input.down || input.key == '.';
        if (moveUp && menuIndex_ > 0) {
            --menuIndex_;
            changed = true;
        } else if (moveDown && menuIndex_ + 1 < MenuItemCount) {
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
        case Mode::Gpio: gpioTool_.tick(input); break;
        case Mode::I2c: i2cTool_.tick(input); break;
        case Mode::Uart: uartTool_.tick(input, false); break;
        case Mode::HdUart: uartTool_.tick(input, true); break;
        case Mode::Pwm: pwmTool_.tick(input); break;
        case Mode::Infrared: infraredTool_.tick(input); break;
        case Mode::OneWire: oneWireTool_.tick(input); break;
        case Mode::TwoWire: twoWireTool_.tick(input); break;
        case Mode::Wifi: wifiTool_.tick(input); break;
        case Mode::Bluetooth: bleTool_.tick(input); break;
        case Mode::AudioLed: audioLedTool_.tick(input); break;
        case Mode::Storage: storageTool_.tick(input); break;
        case Mode::Can: canTool_.tick(input); break;
        case Mode::PinInfo: break;
        case Mode::Menu: break;
    }
}

void BitPirateTools::openMenuItem(uint8_t index) {
    cleanupMode();
    switch (index) {
        case 0: mode_ = Mode::Gpio; gpioTool_.enter(); break;
        case 1: mode_ = Mode::I2c; i2cTool_.enter(); break;
        case 2: mode_ = Mode::Uart; uartTool_.enter(false); break;
        case 3: mode_ = Mode::HdUart; uartTool_.enter(true); break;
        case 4: mode_ = Mode::Pwm; pwmTool_.enter(); break;
        case 5: mode_ = Mode::Infrared; infraredTool_.enter(); break;
        case 6: mode_ = Mode::OneWire; oneWireTool_.enter(); break;
        case 7: mode_ = Mode::Wifi; wifiTool_.enter(); break;
        case 8: mode_ = Mode::Bluetooth; bleTool_.enter(); break;
        case 9: mode_ = Mode::AudioLed; audioLedTool_.enter(); break;
        case 10: mode_ = Mode::Storage; storageTool_.enter(); break;
        case 11: mode_ = Mode::Can; canTool_.enter(); break;
        case 12: mode_ = Mode::TwoWire; twoWireTool_.enter(); break;
        case 13: mode_ = Mode::PinInfo; pinInfoTool_.enter(); break;
        default: break;
    }
}

void BitPirateTools::pollMode() {
    switch (mode_) {
        case Mode::Gpio: gpioTool_.poll(); break;
        case Mode::I2c: i2cTool_.poll(); break;
        case Mode::Uart: uartTool_.poll(); break;
        case Mode::HdUart:
            uartTool_.poll();
            uartTool_.finishTransmitIfReady();
            break;
        case Mode::OneWire: oneWireTool_.poll(); break;
        case Mode::TwoWire: twoWireTool_.poll(); break;
        case Mode::Wifi: wifiTool_.poll(); break;
        case Mode::Bluetooth: bleTool_.poll(); break;
        case Mode::AudioLed: audioLedTool_.poll(); break;
        case Mode::Storage: storageTool_.poll(); break;
        case Mode::Can: canTool_.poll(); break;
        case Mode::Menu:
        case Mode::Pwm:
        case Mode::Infrared:
        case Mode::PinInfo:
            break;
    }
}

void BitPirateTools::cleanupMode() {
    switch (mode_) {
        case Mode::Gpio: gpioTool_.leave(); break;
        case Mode::I2c: i2cTool_.leave(); break;
        case Mode::Uart:
        case Mode::HdUart: uartTool_.leave(); break;
        case Mode::Pwm: pwmTool_.leave(); break;
        case Mode::Infrared: infraredTool_.leave(); break;
        case Mode::OneWire: oneWireTool_.leave(); break;
        case Mode::TwoWire: twoWireTool_.leave(); break;
        case Mode::Wifi: wifiTool_.leave(); break;
        case Mode::Bluetooth: bleTool_.leave(); break;
        case Mode::AudioLed: audioLedTool_.leave(); break;
        case Mode::Storage: storageTool_.leave(); break;
        case Mode::Can: canTool_.leave(); break;
        case Mode::PinInfo: pinInfoTool_.leave(); break;
        case Mode::Menu: break;
    }
    releaseAllOwners();
}

void BitPirateTools::releaseAllOwners() {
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
    if (!force && now - lastDrawAt_ < 150) return;
    lastDrawAt_ = now;

    auto& display = M5.Display;
    display.startWrite();
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_ORANGE, TFT_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 5);
    display.print("BIT PIRATE");
    display.setTextSize(1);
    display.setTextColor(TFT_WHITE, TFT_BLACK);

    switch (mode_) {
        case Mode::Menu: drawMenu(); break;
        case Mode::Gpio: gpioTool_.drawBody(); break;
        case Mode::I2c: i2cTool_.drawBody(); break;
        case Mode::Uart: uartTool_.drawBody(false); break;
        case Mode::HdUart: uartTool_.drawBody(true); break;
        case Mode::Pwm: pwmTool_.drawBody(); break;
        case Mode::Infrared: infraredTool_.drawBody(); break;
        case Mode::OneWire: oneWireTool_.drawBody(); break;
        case Mode::TwoWire: twoWireTool_.drawBody(); break;
        case Mode::Wifi: wifiTool_.drawBody(); break;
        case Mode::Bluetooth: bleTool_.drawBody(); break;
        case Mode::AudioLed: audioLedTool_.drawBody(); break;
        case Mode::Storage: storageTool_.drawBody(); break;
        case Mode::Can: canTool_.drawBody(); break;
        case Mode::PinInfo: pinInfoTool_.drawBody(); break;
    }

    display.setTextColor(TFT_YELLOW, TFT_BLACK);
    display.setCursor(8, 108);
    display.printf("%.38s", status_);
    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.setCursor(8, 122);
    display.print(mode_ == Mode::Menu ? "Fn+UP/DOWN or key | ENTER | TAB"
                                      : "DEL/ESC: back (auto Hi-Z)");
    display.endWrite();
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
        display.setTextColor(selected ? TFT_WHITE : TFT_LIGHTGREY,
                             selected ? TFT_DARKGREY : TFT_BLACK);
        display.setCursor(9, y);
        display.printf("%c  %s", MenuKeys[index], MenuLabels[index]);
    }
}
