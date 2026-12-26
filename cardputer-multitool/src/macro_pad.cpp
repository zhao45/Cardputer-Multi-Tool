#include "macro_pad.h"

#include <LittleFS.h>
#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>
#include <algorithm>
#include <board_pins.h>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace {
constexpr uint32_t HidInterReportDelayMs = 8;
constexpr uint32_t HidHotkeyHoldMs = 20;

void releaseSdPinsToHiZ() {
    SD.end();
    SPI.end();
    pinMode(BoardPins::SdCs, INPUT);
    pinMode(BoardPins::SdMosi, INPUT);
    pinMode(BoardPins::SdMiso, INPUT);
    pinMode(BoardPins::SdClock, INPUT);
}
}  // namespace

bool MacroPad::begin() {
    return loadConfig();
}

bool MacroPad::reload() {
    sequenceActive_ = false;
    keyboard_.releaseAll();
    const bool ok = loadConfig();
    if (ok) {
        std::strcpy(status_, loadedFromSd_ ? "Reloaded from microSD" : "Reloaded from LittleFS");
    }
    return ok;
}

bool MacroPad::parseMacroFile(Stream& file) {
    JsonDocument candidate;
    const DeserializationError error = deserializeJson(candidate, file);
    if (error || !candidate["profiles"].is<JsonArray>()) {
        return false;
    }
    JsonArrayConst profiles = candidate["profiles"].as<JsonArrayConst>();
    if (profiles.size() == 0) {
        return false;
    }
    document_ = std::move(candidate);
    return true;
}

bool MacroPad::tryLoadFromSd() {
    SPI.begin(BoardPins::SdClock, BoardPins::SdMiso, BoardPins::SdMosi, BoardPins::SdCs);
    if (!SD.begin(BoardPins::SdCs, SPI, 20000000)) {
        releaseSdPinsToHiZ();
        return false;
    }

    static constexpr const char* SdPaths[] = {
        "/macros.json",
        "/cardputer-multitool/macros.json",
    };
    bool ok = false;
    for (const char* path : SdPaths) {
        File file = SD.open(path, FILE_READ);
        if (!file) continue;
        ok = parseMacroFile(file);
        file.close();
        if (ok) break;
    }
    releaseSdPinsToHiZ();
    return ok;
}

bool MacroPad::tryLoadFromLittleFs() {
    File file = LittleFS.open("/macros.json", "r");
    if (!file) {
        return false;
    }
    const bool ok = parseMacroFile(file);
    file.close();
    return ok;
}

bool MacroPad::loadConfig() {
    loadedFromSd_ = false;
    configLoaded_ = false;

    if (config_.macroPreferSd && tryLoadFromSd()) {
        loadedFromSd_ = true;
        configLoaded_ = true;
    } else if (tryLoadFromLittleFs()) {
        loadedFromSd_ = false;
        configLoaded_ = true;
    } else {
        std::strcpy(status_, "Missing or invalid macros.json");
        return false;
    }

    JsonArrayConst profiles = document_["profiles"].as<JsonArrayConst>();
    const char* preferred = config_.macroProfile[0] != '\0'
                                ? config_.macroProfile
                                : (document_["default_profile"] | "");
    profileIndex_ = 0;
    bool matched = false;
    for (size_t index = 0; index < profiles.size(); ++index) {
        const char* id = profiles[index]["id"] | "";
        if (std::strcmp(id, preferred) == 0) {
            profileIndex_ = index;
            matched = true;
            break;
        }
    }
    if (!matched) {
        const char* fallback = document_["default_profile"] | "";
        for (size_t index = 0; index < profiles.size(); ++index) {
            const char* id = profiles[index]["id"] | "";
            if (std::strcmp(id, fallback) == 0) {
                profileIndex_ = index;
                break;
            }
        }
    }
    syncActiveProfileToConfig();
    std::strcpy(status_, "Ready");
    return true;
}

void MacroPad::syncActiveProfileToConfig() {
    JsonObjectConst profile = currentProfile();
    const char* id = profile["id"] | "";
    if (id[0] != '\0' && std::strcmp(config_.macroProfile, id) != 0) {
        std::strncpy(config_.macroProfile, id, sizeof(config_.macroProfile) - 1);
        config_.macroProfile[sizeof(config_.macroProfile) - 1] = '\0';
        profileDirty_ = true;
    }
}

void MacroPad::enter() {
    sequenceActive_ = false;
    if (!configLoaded_) {
        loadConfig();
    } else {
        std::strcpy(status_, "Ready");
    }
    draw();
}

void MacroPad::leave() {
    sequenceActive_ = false;
    keyboard_.releaseAll();
    if (profileDirty_) {
        configStore_.save(config_);
        profileDirty_ = false;
    }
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
    syncActiveProfileToConfig();
    std::strcpy(status_, "Profile changed");
    draw();
}

void MacroPad::tick(char key, bool tabPressed, bool reloadPressed, bool cancelPressed) {
    if (cancelPressed) {
        sequenceActive_ = false;
        keyboard_.releaseAll();
        std::strcpy(status_, "Cancelled");
        draw();
        return;
    }
    if (reloadPressed) {
        reload();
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
    if (std::strcmp(name, "DELETE") == 0 || std::strcmp(name, "DEL") == 0) return KEY_DELETE;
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
    display.startWrite();
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_GREEN, TFT_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 7);
    display.print("MACRO PAD");
    display.setTextSize(1);

    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.setCursor(198, 12);
    display.print(configLoaded_ ? (loadedFromSd_ ? "[SD]" : "[FS]") : "[--]");

    display.setTextColor(TFT_WHITE, TFT_BLACK);
    JsonObjectConst profile = currentProfile();
    const char* profileName = profile["name"] | "Unavailable";
    display.setCursor(8, 31);
    display.printf("Profile: %.25s", profileName);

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
    display.print("TAB: profile | Fn+R: reload | ESC: back");
    display.endWrite();
}
