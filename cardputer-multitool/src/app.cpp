#include "app.h"

#include <LittleFS.h>
#include <M5Unified.h>
#include <USB.h>
#include <version.h>
#include <algorithm>

namespace {
constexpr const char* MenuItems[] = {
    "Voice TNT",
    "Macro Pad",
    "Bit Pirate",
    "Settings",
    "About",
};
constexpr size_t MenuItemCount = sizeof(MenuItems) / sizeof(MenuItems[0]);
}  // namespace

App::App(USBHIDKeyboard& keyboard, Stream& voiceStream)
    : keyboard_(keyboard),
      transport_(voiceStream),
      voice_(transport_, config_),
      voiceBridgeLauncher_(keyboard_),
      macro_(keyboard),
      bitPirate_(config_) {}

void App::begin() {
    auto m5Config = M5.config();
    M5Cardputer.begin(m5Config, true);
    M5.Display.setRotation(1);
    M5.Display.setTextWrap(false);

    LittleFS.begin(true);
    configStore_.load(config_);
    M5.Display.setBrightness(config_.brightness);
    macro_.begin();

    keyboard_.begin();
    USB.begin();
    drawMain();
}
void App::tick() {
    M5Cardputer.update();
    const KeyEvent event = readKeyboard();

    if (screen_ == Screen::Voice) {
        if (event.back && !voice_.isRecording()) {
            returnToMain();
        } else {
            voice_.tick(event.spaceHeld, event.back);
        }
    } else if (screen_ == Screen::Macro) {
        if (event.back) {
            returnToMain();
        } else {
            macro_.tick(event.key, event.tab, false);
        }
    } else if (screen_ == Screen::BitPirate) {
        if (event.back) {
            if (bitPirate_.back()) returnToMain();
        } else {
            bitPirate_.tick({event.key, event.enter, event.tab,
                             event.up, event.down, event.left, event.right});
        }
    } else if (screen_ == Screen::Settings) {
        if (event.back) returnToMain();
        else handleSettings(event);
    } else if (screen_ == Screen::About) {
        if (event.back || event.enter) returnToMain();
    } else {
        handleMain(event);
    }

    delay(2);
}

App::KeyEvent App::readKeyboard() {
    KeyEvent event;
    auto state = M5Cardputer.Keyboard.keysState();
    event.spaceHeld = state.space;

    if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) {
        return event;
    }

    event.pressed = true;
    event.enter = state.enter;
    event.tab = state.tab;
    event.back = state.esc || state.del;
    event.up = state.up;
    event.down = state.down;
    event.left = state.left;
    event.right = state.right;
    if (!state.word.empty()) {
        event.key = state.word.front();
        if (event.key == '`') event.back = true;
    }
    return event;
}

void App::openScreen(Screen screen) {
    screen_ = screen;
    if (screen == Screen::Voice) {
        voice_.enter();
        voiceBridgeLauncher_.launch();
    }
    else if (screen == Screen::Macro) macro_.enter();
    else if (screen == Screen::BitPirate) bitPirate_.enter();
    else if (screen == Screen::Settings) drawSettings();
    else if (screen == Screen::About) drawAbout();
}

void App::returnToMain() {
    if (screen_ == Screen::Voice) voice_.leave();
    else if (screen_ == Screen::Macro) macro_.leave();
    else if (screen_ == Screen::BitPirate) bitPirate_.leave();
    screen_ = Screen::Main;
    drawMain();
}

void App::handleMain(const KeyEvent& event) {
    bool changed = false;
    if (event.up && menuIndex_ > 0) {
        --menuIndex_;
        changed = true;
    } else if (event.down && menuIndex_ + 1 < MenuItemCount) {
        ++menuIndex_;
        changed = true;
    } else if (event.key >= '1' && event.key <= '5') {
        menuIndex_ = static_cast<uint8_t>(event.key - '1');
        openScreen(static_cast<Screen>(menuIndex_ + 1));
        return;
    } else if (event.enter) {
        openScreen(static_cast<Screen>(menuIndex_ + 1));
        return;
    }
    if (changed) drawMain();
}

void App::handleSettings(const KeyEvent& event) {
    if (event.key == '+' || event.key == '=') {
        config_.brightness = static_cast<uint8_t>(std::min<int>(255, config_.brightness + 16));
    } else if (event.key == '-' || event.key == '_') {
        config_.brightness = static_cast<uint8_t>(std::max<int>(16, config_.brightness - 16));
    } else {
        return;
    }
    M5.Display.setBrightness(config_.brightness);
    configStore_.saveDisplay(config_);
    drawSettings();
}

void App::drawMain() {
    auto& display = M5.Display;
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_CYAN, TFT_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 5);
    display.print("MULTI-TOOL");
    display.setTextSize(1);
    for (size_t index = 0; index < MenuItemCount; ++index) {
        const int y = 31 + static_cast<int>(index) * 17;
        const bool selected = index == menuIndex_;
        if (selected) display.fillRoundRect(5, y - 3, 226, 15, 3, TFT_DARKCYAN);
        display.setTextColor(selected ? TFT_WHITE : TFT_LIGHTGREY,
                             selected ? TFT_DARKCYAN : TFT_BLACK);
        display.setCursor(10, y);
        display.printf("%u  %s", static_cast<unsigned>(index + 1), MenuItems[index]);
    }
    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.setCursor(8, 121);
    display.print("Arrows/1-5 + ENTER");
}

void App::drawSettings() {
    auto& display = M5.Display;
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_MAGENTA, TFT_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 7);
    display.print("SETTINGS");
    display.setTextSize(1);
    display.setTextColor(TFT_WHITE, TFT_BLACK);
    display.setCursor(8, 38); display.printf("Brightness: %u", config_.brightness);
    display.setCursor(8, 55); display.printf("Voice: %luHz / %us max", config_.voiceSampleRate, config_.voiceMaxSeconds);
    display.setCursor(8, 72); display.printf("I2C: %lukHz", config_.i2cFrequency / 1000);
    display.setCursor(8, 89); display.printf("UART: %lu", config_.uartBaud);
    display.setTextColor(TFT_YELLOW, TFT_BLACK);
    display.setCursor(8, 108); display.print("+/-: brightness (saved)");
    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.setCursor(8, 122); display.print("DEL/ESC: back");
}

void App::drawAbout() {
    auto& display = M5.Display;
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_CYAN, TFT_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 7);
    display.print("ABOUT");
    display.setTextSize(1);
    display.setTextColor(TFT_WHITE, TFT_BLACK);
    display.setCursor(8, 34); display.print("Cardputer Multi-Tool");
    display.setCursor(8, 50); display.printf("Firmware: %s", CARDPUTER_MULTITOOL_VERSION);
    display.setCursor(8, 66); display.print("Board: M5Stack Cardputer");
    display.setCursor(8, 82); display.printf("Build: %s", CARDPUTER_MULTITOOL_BUILD_DATE);
    display.setCursor(8, 100); display.print("Voice | Macro | Bit Pirate");
    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.setCursor(8, 122); display.print("ENTER or DEL/ESC: back");
}
