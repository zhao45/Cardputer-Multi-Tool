#include "voice_bridge_launcher.h"

#include <Arduino.h>

namespace {
constexpr uint32_t InterReportDelayMs = 8;
constexpr uint32_t HotkeyHoldMs = 20;
constexpr uint32_t RunDialogDelayMs = 800;
constexpr uint32_t ProtocolOpenDelayMs = 250;
}

void VoiceBridgeLauncher::launch() {
    keyboard_.releaseAll();
    delay(InterReportDelayMs);
    keyboard_.press(KEY_LEFT_GUI);
    delay(InterReportDelayMs);
    keyboard_.press('r');
    delay(HotkeyHoldMs);
    keyboard_.releaseAll();
    delay(RunDialogDelayMs);
    keyboard_.print("voicetnt:");
    delay(ProtocolOpenDelayMs);
    keyboard_.write(KEY_RETURN);
}
