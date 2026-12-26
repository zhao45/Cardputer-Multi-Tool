#include "config_store.h"

#include <ArduinoJson.h>
#include <LittleFS.h>
#include <algorithm>
#include <cstring>

bool ConfigStore::load(AppConfig& config) const {
    File file = LittleFS.open("/config.json", "r");
    if (!file) return false;

    JsonDocument document;
    const DeserializationError error = deserializeJson(document, file);
    file.close();
    if (error) return false;

    const int brightness = document["display"]["brightness"] | config.brightness;
    config.brightness = static_cast<uint8_t>(std::clamp(brightness, 16, 255));
    config.voiceSampleRate = document["voice_tnt"]["sample_rate"] | config.voiceSampleRate;

    const int maxSec = document["voice_tnt"]["max_record_seconds"] | config.voiceMaxSeconds;
    config.voiceMaxSeconds = static_cast<uint8_t>(std::clamp(maxSec, 5, 60));

    const int timeoutSec = document["voice_tnt"]["result_timeout_seconds"] | config.voiceTimeoutSeconds;
    config.voiceTimeoutSeconds = static_cast<uint8_t>(std::clamp(timeoutSec, 5, 60));

    if (!document["macro_pad"]["prefer_sd"].isNull()) {
        config.macroPreferSd = document["macro_pad"]["prefer_sd"].as<bool>();
    }
    const char* activeProfile = document["macro_pad"]["active_profile"] | "";
    if (activeProfile[0] != '\0') {
        std::strncpy(config.macroProfile, activeProfile, sizeof(config.macroProfile) - 1);
        config.macroProfile[sizeof(config.macroProfile) - 1] = '\0';
    }

    config.i2cFrequency = document["bit_pirate"]["i2c_speed"] | config.i2cFrequency;
    config.uartBaud = document["bit_pirate"]["uart_baud"] | config.uartBaud;
    return true;
}

bool ConfigStore::save(const AppConfig& config) const {
    JsonDocument document;
    File input = LittleFS.open("/config.json", "r");
    if (input) {
        deserializeJson(document, input);
        input.close();
    }

    document["version"] = 1;
    document["display"]["brightness"] = config.brightness;
    document["voice_tnt"]["sample_rate"] = config.voiceSampleRate;
    document["voice_tnt"]["max_record_seconds"] = config.voiceMaxSeconds;
    document["voice_tnt"]["result_timeout_seconds"] = config.voiceTimeoutSeconds;
    if (document["voice_tnt"]["connection"].isNull()) {
        document["voice_tnt"]["connection"] = "usb";
    }
    if (document["voice_tnt"]["language"].isNull()) {
        document["voice_tnt"]["language"] = "zh-TW";
    }
    document["macro_pad"]["prefer_sd"] = config.macroPreferSd;
    document["macro_pad"]["active_profile"] = config.macroProfile;
    if (document["bit_pirate"]["auto_hiz_on_exit"].isNull()) {
        document["bit_pirate"]["auto_hiz_on_exit"] = true;
    }
    document["bit_pirate"]["i2c_speed"] = config.i2cFrequency;
    document["bit_pirate"]["uart_baud"] = config.uartBaud;

    File output = LittleFS.open("/config.json", "w");
    if (!output) return false;
    serializeJsonPretty(document, output);
    output.close();
    return true;
}

bool ConfigStore::saveDisplay(const AppConfig& config) const {
    return save(config);
}
