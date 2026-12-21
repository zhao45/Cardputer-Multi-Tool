#pragma once

#include <USBHIDKeyboard.h>

class VoiceBridgeLauncher {
public:
    explicit VoiceBridgeLauncher(USBHIDKeyboard& keyboard) : keyboard_(keyboard) {}
    void launch();

private:
    USBHIDKeyboard& keyboard_;
};
