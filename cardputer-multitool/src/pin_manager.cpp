#include "bit_pirate_common.h"

PinManager::PinManager() {
    for (auto& owner : owners_) owner = PinOwner::Free;
}

bool PinManager::isAllowed(uint8_t pin, PinOwner owner) const {
    if (owner == PinOwner::Free || pin >= 49) return false;
    if (pin == BoardPins::GroveSdaRx || pin == BoardPins::GroveSclTx) return true;
    if (pin == BoardPins::InfraredTx) return owner == PinOwner::Infrared;
    if (pin == BoardPins::RgbLed) return owner == PinOwner::Diagnostics;
    if (pin == BoardPins::SdCs || pin == BoardPins::SdMosi ||
        pin == BoardPins::SdMiso || pin == BoardPins::SdClock) {
        return owner == PinOwner::Storage;
    }
    return false;
}

bool PinManager::acquire(uint8_t pin, PinOwner owner) {
    if (!isAvailable(pin, owner)) return false;
    owners_[pin] = owner;
    return true;
}

void PinManager::release(uint8_t pin, PinOwner owner) {
    if (pin >= 49 || owners_[pin] != owner) return;
    pinMode(pin, INPUT);
    owners_[pin] = PinOwner::Free;
}

void PinManager::releaseAll(PinOwner owner) {
    for (uint8_t pin = 0; pin < 49; ++pin) release(pin, owner);
}

bool PinManager::isAvailable(uint8_t pin, PinOwner owner) const {
    return isAllowed(pin, owner) && (owners_[pin] == PinOwner::Free || owners_[pin] == owner);
}

const char* PinManager::description(uint8_t pin) const {
    if (pin == BoardPins::GroveSdaRx) return "G1 Grove SDA/RX";
    if (pin == BoardPins::GroveSclTx) return "G2 Grove SCL/TX";
    if (pin == BoardPins::InfraredTx) return "G44 built-in IR TX";
    if (pin == BoardPins::RgbLed) return "G21 built-in RGB";
    if (pin == BoardPins::SdCs || pin == BoardPins::SdMosi ||
        pin == BoardPins::SdMiso || pin == BoardPins::SdClock) return "Built-in microSD";
    return "Protected";
}

bool PinManager::setInput(uint8_t pin, PinOwner owner, bool pullUp, bool pullDown) {
    if (pin >= 49 || owners_[pin] != owner) return false;
    pinMode(pin, pullUp ? INPUT_PULLUP : (pullDown ? INPUT_PULLDOWN : INPUT));
    return true;
}

bool PinManager::setOutput(uint8_t pin, PinOwner owner, bool high) {
    if (pin >= 49 || owners_[pin] != owner) return false;
    pinMode(pin, OUTPUT);
    digitalWrite(pin, high ? HIGH : LOW);
    return true;
}

bool PinManager::write(uint8_t pin, PinOwner owner, bool high) {
    if (pin >= 49 || owners_[pin] != owner) return false;
    digitalWrite(pin, high ? HIGH : LOW);
    return true;
}

bool PinManager::read(uint8_t pin, PinOwner owner, bool& high) const {
    if (pin >= 49 || owners_[pin] != owner) return false;
    high = digitalRead(pin) == HIGH;
    return true;
}

