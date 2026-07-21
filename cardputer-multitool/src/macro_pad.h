#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <USBHIDKeyboard.h>

class MacroPad {
public:
    explicit MacroPad(USBHIDKeyboard& keyboard) : keyboard_(keyboard) {}

    bool begin();
    void enter();
    void leave();
    void tick(char key, bool tabPressed, bool cancelPressed);
    void draw();

private:
    bool loadConfig();
    JsonObjectConst currentProfile() const;
    void nextProfile();
    void executeKey(char key);
    void executeAction(JsonVariantConst action, bool allowSequence = true);
    uint8_t hidKeyCode(const char* name) const;

    USBHIDKeyboard& keyboard_;
    JsonDocument document_;
    size_t profileIndex_ = 0;
    bool configLoaded_ = false;
    bool sequenceActive_ = false;
    JsonArrayConst pendingSteps_;
    size_t pendingStepIndex_ = 0;
    uint32_t nextActionAt_ = 0;
    char status_[64] = "Ready";
};

