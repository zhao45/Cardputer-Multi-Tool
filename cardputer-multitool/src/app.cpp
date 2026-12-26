#include "app.h"

#include <LittleFS.h>
#include <M5Unified.h>
#include <USB.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <version.h>

namespace {
constexpr const char* MenuItems[] = {
    "Voice TNT",
    "Macro Pad",
    "Bit Pirate",
    "Settings",
    "About",
};
constexpr size_t MenuItemCount = sizeof(MenuItems) / sizeof(MenuItems[0]);
constexpr uint8_t SettingsItemCount = 5;
constexpr uint8_t VoiceMaxOptions[] = {5, 10, 15, 20, 30};
constexpr uint32_t I2cSpeedOptions[] = {100000, 400000};
constexpr uint32_t UartBaudOptions[] = {9600, 19200, 38400, 57600, 115200, 230400};

template <typename T, size_t N>
T cycleOption(const T (&options)[N], T current, int direction) {
    size_t idx = 0;
    for (size_t i = 0; i < N; ++i) {
        if (options[i] == current) {
            idx = i;
            break;
        }
    }
    if (direction >= 0) {
        return options[(idx + 1) % N];
    }
    return options[(idx + N - 1) % N];
}
}  // namespace

App::App(USBHIDKeyboard& keyboard, Stream& voiceStream)
    : keyboard_(keyboard),
      transport_(voiceStream),
      voice_(transport_, config_),
      voiceBridgeLauncher_(keyboard_),
      macro_(keyboard, config_, configStore_),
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
        if (event.back && !voice_.isBusy()) {
            returnToMain();
        } else {
            voice_.tick(event.spaceHeld, event.back);
        }
    } else if (screen_ == Screen::Macro) {
        if (event.back) {
            returnToMain();
        } else {
            macro_.tick(event.key, event.tab, event.reload, false);
        }
    } else if (screen_ == Screen::BitPirate) {
        if (event.back) {
            if (bitPirate_.back()) returnToMain();
        } else {
            bitPirate_.tick({event.key, event.enter, event.tab, event.backspace,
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
    event.backspace = state.backspace;
    event.back = state.esc || state.del;
    event.up = state.up;
    event.down = state.down;
    event.left = state.left;
    event.right = state.right;

    // M5Cardputer skips non-fn keys while Fn is held. Allow Fn+Enter, Fn+Tab,
    // and Fn+R/F5 so navigation and reload shortcuts stay seamless.
    if (state.fn) {
        if (M5Cardputer.Keyboard.isKeyPressed(KEY_ENTER)) event.enter = true;
        if (M5Cardputer.Keyboard.isKeyPressed(KEY_TAB)) event.tab = true;
        if (state.f5 || M5Cardputer.Keyboard.isKeyPressed('r')) event.reload = true;
    }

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
    } else if (screen == Screen::Macro) {
        macro_.enter();
    } else if (screen == Screen::BitPirate) {
        bitPirate_.enter();
    } else if (screen == Screen::Settings) {
        settingsIndex_ = 0;
        settingsDirty_ = false;
        macroSourceChanged_ = false;
        std::strcpy(settingsStatus_, "Arrows/+/- adjust | ENTER save");
        drawSettings();
    } else if (screen == Screen::About) {
        drawAbout();
    }
}

void App::returnToMain() {
    if (screen_ == Screen::Voice) {
        voice_.leave();
    } else if (screen_ == Screen::Macro) {
        macro_.leave();
    } else if (screen_ == Screen::BitPirate) {
        bitPirate_.leave();
    } else if (screen_ == Screen::Settings) {
        if (settingsDirty_) {
            configStore_.save(config_);
            settingsDirty_ = false;
        }
        if (macroSourceChanged_) {
            macro_.reload();
            macroSourceChanged_ = false;
        }
    }
    screen_ = Screen::Main;
    drawMain();
}

void App::handleMain(const KeyEvent& event) {
    bool changed = false;
    const bool moveUp = event.up || event.key == ';';
    const bool moveDown = event.down || event.key == '.';
    if (moveUp && menuIndex_ > 0) {
        --menuIndex_;
        changed = true;
    } else if (moveDown && menuIndex_ + 1 < MenuItemCount) {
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

void App::adjustSetting(int direction) {
    switch (settingsIndex_) {
        case 0:
            config_.brightness = static_cast<uint8_t>(
                std::clamp<int>(config_.brightness + direction * 16, 16, 255));
            M5.Display.setBrightness(config_.brightness);
            break;
        case 1:
            config_.voiceMaxSeconds = cycleOption(VoiceMaxOptions, config_.voiceMaxSeconds, direction);
            break;
        case 2:
            config_.i2cFrequency = cycleOption(I2cSpeedOptions, config_.i2cFrequency, direction);
            break;
        case 3:
            config_.uartBaud = cycleOption(UartBaudOptions, config_.uartBaud, direction);
            break;
        case 4:
            config_.macroPreferSd = !config_.macroPreferSd;
            macroSourceChanged_ = true;
            break;
        default:
            return;
    }
    settingsDirty_ = true;
    std::strcpy(settingsStatus_, "Modified (auto-saves on exit)");
}

void App::handleSettings(const KeyEvent& event) {
    const bool moveUp = event.up || event.key == ';';
    const bool moveDown = event.down || event.key == '.';
    const bool dec = event.left || event.key == '-' || event.key == '_' || event.key == ',';
    const bool inc = event.right || event.key == '+' || event.key == '=' || event.key == '/' || event.tab;

    if (moveUp) {
        settingsIndex_ = static_cast<uint8_t>(
            (settingsIndex_ + SettingsItemCount - 1) % SettingsItemCount);
    } else if (moveDown) {
        settingsIndex_ = static_cast<uint8_t>((settingsIndex_ + 1) % SettingsItemCount);
    } else if (dec) {
        adjustSetting(-1);
    } else if (inc) {
        adjustSetting(1);
    } else if (event.enter) {
        const bool saved = configStore_.save(config_);
        if (saved) settingsDirty_ = false;
        if (macroSourceChanged_) {
            macro_.reload();
            macroSourceChanged_ = false;
        }
        std::strcpy(settingsStatus_, saved ? "Saved to LittleFS" : "Save failed");
    } else {
        return;
    }
    drawSettings();
}

void App::drawMain() {
    auto& display = M5.Display;
    display.startWrite();
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_CYAN, TFT_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 5);
    display.print("MULTI-TOOL");
    display.setTextSize(1);
    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.setCursor(196, 12);
    display.print(CARDPUTER_MULTITOOL_VERSION);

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
    display.print("Fn+UP/DOWN or 1-5 | ENTER");
    display.endWrite();
}

void App::drawSettings() {
    auto& display = M5.Display;
    display.startWrite();
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_MAGENTA, TFT_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 5);
    display.print("SETTINGS");
    display.setTextSize(1);

    char rows[SettingsItemCount][36]{};
    std::snprintf(rows[0], sizeof(rows[0]), "Brightness: %u", config_.brightness);
    std::snprintf(rows[1], sizeof(rows[1]), "Voice Max:  %u s", config_.voiceMaxSeconds);
    std::snprintf(rows[2], sizeof(rows[2]), "I2C Speed:  %lu kHz", config_.i2cFrequency / 1000);
    std::snprintf(rows[3], sizeof(rows[3]), "UART Baud:  %lu", config_.uartBaud);
    std::snprintf(rows[4], sizeof(rows[4]), "Macro Src:  %s",
                  config_.macroPreferSd ? "SD -> LittleFS" : "LittleFS only");

    for (uint8_t index = 0; index < SettingsItemCount; ++index) {
        const int y = 30 + static_cast<int>(index) * 15;
        const bool selected = index == settingsIndex_;
        if (selected) display.fillRoundRect(5, y - 2, 229, 13, 3, TFT_DARKGREY);
        display.setTextColor(selected ? TFT_WHITE : TFT_LIGHTGREY,
                             selected ? TFT_DARKGREY : TFT_BLACK);
        display.setCursor(9, y);
        display.printf("%c %s", selected ? '>' : ' ', rows[index]);
    }

    display.setTextColor(TFT_YELLOW, TFT_BLACK);
    display.setCursor(8, 108);
    display.printf("%.38s", settingsStatus_);
    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.setCursor(8, 122);
    display.print("Fn+Arrows adjust | DEL/ESC: back");
    display.endWrite();
}

const char* App::boardLabel() const {
    switch (M5.getBoard()) {
        case m5::board_t::board_M5CardputerADV:
            return "M5Stack Cardputer ADV";
        case m5::board_t::board_M5Cardputer:
            return "M5Stack Cardputer";
        default:
            return "M5Stack Cardputer (ESP32-S3)";
    }
}

void App::drawAbout() {
    auto& display = M5.Display;
    display.startWrite();
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_CYAN, TFT_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 7);
    display.print("ABOUT");
    display.setTextSize(1);
    display.setTextColor(TFT_WHITE, TFT_BLACK);
    display.setCursor(8, 34); display.print("Cardputer Multi-Tool");
    display.setCursor(8, 50); display.printf("Firmware: %s", CARDPUTER_MULTITOOL_VERSION);
    display.setCursor(8, 66); display.printf("Board: %s", boardLabel());
    display.setCursor(8, 82); display.printf("Build: %s", CARDPUTER_MULTITOOL_BUILD_DATE);
    display.setCursor(8, 100); display.print("Voice | Macro | Bit Pirate");
    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.setCursor(8, 122); display.print("ENTER or DEL/ESC: back");
    display.endWrite();
}
