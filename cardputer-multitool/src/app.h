#pragma once

#include <M5Cardputer.h>
#include <USBHIDKeyboard.h>

#include <app_config.h>
#include "bit_pirate.h"
#include "macro_pad.h"
#include "protocol.h"
#include "voice_tnt.h"
#include "config_store.h"
#include "voice_bridge_launcher.h"

class App {
public:
    App(USBHIDKeyboard& keyboard, Stream& voiceStream);
    void begin();
    void tick();

private:
    enum class Screen { Main, Voice, Macro, BitPirate, Settings, About };

    struct KeyEvent {
        char key = 0;
        bool pressed = false;
        bool enter = false;
        bool tab = false;
        bool back = false;
        bool up = false;
        bool down = false;
        bool left = false;
        bool right = false;
        bool spaceHeld = false;
    };

    KeyEvent readKeyboard();
    void openScreen(Screen screen);
    void returnToMain();
    void handleMain(const KeyEvent& event);
    void handleSettings(const KeyEvent& event);
    void drawMain();
    void drawSettings();
    void drawAbout();

    USBHIDKeyboard& keyboard_;
    AppConfig config_;
    UsbSerialTransport transport_;
    VoiceTnt voice_;
    ConfigStore configStore_;
    VoiceBridgeLauncher voiceBridgeLauncher_;
    MacroPad macro_;
    BitPirateTools bitPirate_;
    Screen screen_ = Screen::Main;
    uint8_t menuIndex_ = 0;
};
