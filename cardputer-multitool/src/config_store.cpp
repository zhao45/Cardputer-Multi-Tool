#include "config_store.h"

#include <ArduinoJson.h>
#include <LittleFS.h>

bool ConfigStore::load(AppConfig& config) const {
    File file = LittleFS.open("/config.json", "r");
    if (!file) return false;

    JsonDocument document;
    const DeserializationError error = deserializeJson(document, file);
    file.close();
    if (error) return false;

    config.brightness = document["display"]["brightness"] | config.brightness;
    config.voiceSampleRate = document["voice_tnt"]["sample_rate"] | config.voiceSampleRate;
    config.voiceMaxSeconds = document["voice_tnt"]["max_record_seconds"] | config.voiceMaxSeconds;
    config.i2cFrequency = document["bit_pirate"]["i2c_speed"] | config.i2cFrequency;
    config.uartBaud = document["bit_pirate"]["uart_baud"] | config.uartBaud;
    return true;
}

bool ConfigStore::saveDisplay(const AppConfig& config) const {
    JsonDocument document;
    File input = LittleFS.open("/config.json", "r");
    if (input) {
        deserializeJson(document, input);
        input.close();
    }

    document["version"] = 1;
    document["display"]["brightness"] = config.brightness;
    File output = LittleFS.open("/config.json", "w");
    if (!output) return false;
    serializeJsonPretty(document, output);
    output.close();
    return true;
}
