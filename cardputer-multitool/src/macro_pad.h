#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <USBHIDKeyboard.h>

#include <app_config.h>
#include "config_store.h"

class MacroPad {
public:
    MacroPad(USBHIDKeyboard& keyboard, AppConfig& config, ConfigStore& configStore)
        : keyboard_(keyboard), config_(config), configStore_(configStore) {}

    bool begin();
    bool reload();
    void enter();
    void leave();
    void tick(char key, bool tabPressed, bool reloadPressed, bool cancelPressed);
    void draw();

private:
    bool loadConfig();
    bool tryLoadFromSd();
    bool tryLoadFromLittleFs();
    bool parseMacroFile(Stream& file);
    void syncActiveProfileToConfig();
    JsonObjectConst currentProfile() const;
    void nextProfile();
    void executeKey(char key);
    void executeAction(JsonVariantConst action, bool allowSequence = true);
    uint8_t hidKeyCode(const char* name) const;

    USBHIDKeyboard& keyboard_;
    AppConfig& config_;
    ConfigStore& configStore_;
    JsonDocument document_;
    size_t profileIndex_ = 0;
    bool configLoaded_ = false;
    bool loadedFromSd_ = false;
    bool profileDirty_ = false;
    bool sequenceActive_ = false;
    JsonArrayConst pendingSteps_;
    size_t pendingStepIndex_ = 0;
    uint32_t nextActionAt_ = 0;
    char status_[64] = "Ready";
};
