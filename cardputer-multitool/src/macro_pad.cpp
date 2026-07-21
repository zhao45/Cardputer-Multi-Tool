#include "macro_pad.h"

#include <LittleFS.h>
#include <M5Unified.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace {
constexpr uint32_t HidInterReportDelayMs = 8;
constexpr uint32_t HidHotkeyHoldMs = 20;
}  // namespace

bool MacroPad::begin() {
    configLoaded_ = loadConfig();
    return configLoaded_;
}

bool MacroPad::loadConfig() {
    File file = LittleFS.open("/macros.json", "r");
    if (!file) {
        std::strcpy(status_, "Upload data/macros.json");
        return false;
    }
    const DeserializationError error = deserializeJson(document_, file);
    file.close();
    if (error || !document_["profiles"].is<JsonArray>()) {
        std::strcpy(status_, "Invalid macros.json");
        return false;
    }

    const char* defaultProfile = document_["default_profile"] | "";
    JsonArrayConst profiles = document_["profiles"].as<JsonArrayConst>();
    profileIndex_ = 0;
    for (size_t index = 0; index < profiles.size(); ++index) {
        const char* id = profiles[index]["id"] | "";
        if (std::strcmp(id, defaultProfile) == 0) {
            profileIndex_ = index;
            break;
        }
    }
    std::strcpy(status_, "Ready");
    return true;
}

void MacroPad::enter() {
    sequenceActive_ = false;
    std::strcpy(status_, configLoaded_ ? "Ready" : "Config unavailable");
    draw();
}

void MacroPad::leave() {
    sequenceActive_ = false;
    keyboard_.releaseAll();
}

JsonObjectConst MacroPad::currentProfile() const {
    JsonArrayConst profiles = document_["profiles"].as<JsonArrayConst>();
    if (profileIndex_ >= profiles.size()) {
        return JsonObjectConst();
    }
    return profiles[profileIndex_].as<JsonObjectConst>();
}

void MacroPad::nextProfile() {
    JsonArrayConst profiles = document_["profiles"].as<JsonArrayConst>();
    if (profiles.size() == 0) {
        return;
    }
    profileIndex_ = (profileIndex_ + 1) % profiles.size();
    sequenceActive_ = false;
    std::strcpy(status_, "Profile changed");
    draw();
}

void MacroPad::tick(char key, bool tabPressed, bool cancelPressed) {
    if (cancelPressed) {
        sequenceActive_ = false;
        keyboard_.releaseAll();
        std::strcpy(status_, "Cancelled");
        draw();
        return;
    }
    if (tabPressed) {
        nextProfile();
        return;
    }
    if (key != 0 && configLoaded_) {
        executeKey(key);
    }

    if (!sequenceActive_ || millis() < nextActionAt_) {
        return;
    }
    if (pendingStepIndex_ >= pendingSteps_.size()) {
        sequenceActive_ = false;
        std::strcpy(status_, "Sequence complete");
        draw();
        return;
    }
    executeAction(pendingSteps_[pendingStepIndex_++], false);
}

void MacroPad::executeKey(char key) {
    char keyName[2] = {static_cast<char>(std::toupper(static_cast<unsigned char>(key))), '\0'};
    JsonObjectConst profile = currentProfile();
    JsonObjectConst keys = profile["keys"].as<JsonObjectConst>();
    JsonVariantConst mapping = keys[keyName];
    if (mapping.isNull()) {
        std::snprintf(status_, sizeof(status_), "No macro for %s", keyName);
        draw();
        return;
    }
    const char* label = mapping["label"] | keyName;
    std::snprintf(status_, sizeof(status_), "Run: %.52s", label);
    executeAction(mapping["action"]);
    draw();
}

void MacroPad::executeAction(JsonVariantConst action, bool allowSequence) {
    const char* type = action["type"] | "";
    if (std::strcmp(type, "text") == 0) {
        const char* value = action["value"] | "";
        keyboard_.print(value);
    } else if (std::strcmp(type, "key") == 0) {
        const uint8_t code = hidKeyCode(action["key"] | "");
        if (code != 0) {
            keyboard_.write(code);
        }
    } else if (std::strcmp(type, "hotkey") == 0) {
        JsonArrayConst keys = action["keys"].as<JsonArrayConst>();
        keyboard_.releaseAll();
        delay(HidInterReportDelayMs);
        for (JsonVariantConst item : keys) {
            const uint8_t code = hidKeyCode(item.as<const char*>());
            if (code != 0) {
                keyboard_.press(code);
                delay(HidInterReportDelayMs);
            }
        }
        delay(HidHotkeyHoldMs);
        keyboard_.releaseAll();
        delay(HidInterReportDelayMs);
    } else if (std::strcmp(type, "delay") == 0) {
        const uint32_t delayMs = std::min<uint32_t>(action["milliseconds"] | 0, 10000);
        nextActionAt_ = millis() + delayMs;
    } else if (std::strcmp(type, "sequence") == 0 && allowSequence) {
        pendingSteps_ = action["steps"].as<JsonArrayConst>();
        pendingStepIndex_ = 0;
        nextActionAt_ = millis();
        sequenceActive_ = true;
    } else if (std::strcmp(type, "profile_switch") == 0) {
        nextProfile();
    } else {
        std::strcpy(status_, "Unsupported macro action");
    }
}

uint8_t MacroPad::hidKeyCode(const char* name) const {
    if (name == nullptr || name[0] == '\0') return 0;
    if (std::strcmp(name, "CTRL") == 0) return KEY_LEFT_CTRL;
    if (std::strcmp(name, "SHIFT") == 0) return KEY_LEFT_SHIFT;
    if (std::strcmp(name, "ALT") == 0) return KEY_LEFT_ALT;
    if (std::strcmp(name, "WIN") == 0 || std::strcmp(name, "GUI") == 0) return KEY_LEFT_GUI;
    if (std::strcmp(name, "ENTER") == 0) return KEY_RETURN;
    if (std::strcmp(name, "TAB") == 0) return KEY_TAB;
    if (std::strcmp(name, "ESC") == 0) return KEY_ESC;
    if (std::strcmp(name, "BACKSPACE") == 0) return KEY_BACKSPACE;
    if (std::strcmp(name, "SPACE") == 0) return KEY_SPACE;
    if (std::strcmp(name, "UP") == 0) return KEY_UP_ARROW;
    if (std::strcmp(name, "DOWN") == 0) return KEY_DOWN_ARROW;
    if (std::strcmp(name, "LEFT") == 0) return KEY_LEFT_ARROW;
    if (std::strcmp(name, "RIGHT") == 0) return KEY_RIGHT_ARROW;
    if (std::strcmp(name, "GRAVE") == 0) return '`';
    if (name[1] == '\0') return static_cast<uint8_t>(std::tolower(static_cast<unsigned char>(name[0])));
    return 0;
}

void MacroPad::draw() {
    auto& display = M5.Display;
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_GREEN, TFT_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 7);
    display.print("MACRO PAD");
    display.setTextSize(1);
    display.setTextColor(TFT_WHITE, TFT_BLACK);

    JsonObjectConst profile = currentProfile();
    const char* profileName = profile["name"] | "Unavailable";
    display.setCursor(8, 31);
    display.printf("Profile: %s", profileName);

    int y = 48;
    size_t shown = 0;
    JsonObjectConst keys = profile["keys"].as<JsonObjectConst>();
    for (JsonPairConst item : keys) {
        if (shown++ >= 5) break;
        const char* label = item.value()["label"] | "";
        display.setCursor(8, y);
        display.printf("%s  %.26s", item.key().c_str(), label);
        y += 13;
    }

    display.setTextColor(TFT_YELLOW, TFT_BLACK);
    display.setCursor(8, 111);
    display.printf("%.38s", status_);
    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.setCursor(8, 123);
    display.print("TAB: profile  DEL/ESC: back");
}
