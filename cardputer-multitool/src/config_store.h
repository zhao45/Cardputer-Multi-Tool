#pragma once

#include <app_config.h>

class ConfigStore {
public:
    bool load(AppConfig& config) const;
    bool saveDisplay(const AppConfig& config) const;
};
