#include <cassert>

#include "bit_pirate_common.h"

int main() {
    PinManager pins;

    // Grove G1/G2 mutual exclusion across wired tools
    const PinOwner groveOwners[] = {
        PinOwner::Gpio, PinOwner::I2c, PinOwner::Uart, PinOwner::HdUart,
        PinOwner::Pwm, PinOwner::OneWire, PinOwner::TwoWire, PinOwner::Can,
    };
    for (PinOwner owner : groveOwners) {
        assert(pins.acquire(BoardPins::GroveSdaRx, owner));
        assert(pins.acquire(BoardPins::GroveSclTx, owner));
        assert(!pins.acquire(BoardPins::GroveSdaRx, PinOwner::Infrared));
        assert(pins.setOutput(BoardPins::GroveSdaRx, owner, true));
        assert(fakePinModes[BoardPins::GroveSdaRx] == OUTPUT);
        assert(fakePinValues[BoardPins::GroveSdaRx] == HIGH);

        pins.releaseAll(owner);
        assert(fakePinModes[BoardPins::GroveSdaRx] == INPUT);
        assert(fakePinModes[BoardPins::GroveSclTx] == INPUT);
    }

    // Dedicated built-in peripherals cannot be acquired by generic tools
    assert(!pins.acquire(3, PinOwner::Gpio));
    assert(!pins.acquire(BoardPins::InfraredTx, PinOwner::Gpio));
    assert(!pins.acquire(BoardPins::RgbLed, PinOwner::Pwm));
    assert(!pins.acquire(BoardPins::SdCs, PinOwner::Uart));

    assert(pins.acquire(BoardPins::InfraredTx, PinOwner::Infrared));
    pins.releaseAll(PinOwner::Infrared);
    assert(fakePinModes[BoardPins::InfraredTx] == INPUT);

    assert(pins.acquire(BoardPins::RgbLed, PinOwner::Diagnostics));
    pins.releaseAll(PinOwner::Diagnostics);
    assert(fakePinModes[BoardPins::RgbLed] == INPUT);

    const uint8_t sdPins[] = {
        BoardPins::SdCs, BoardPins::SdMosi, BoardPins::SdMiso, BoardPins::SdClock,
    };
    for (uint8_t sdPin : sdPins) {
        assert(pins.acquire(sdPin, PinOwner::Storage));
        assert(pins.setOutput(sdPin, PinOwner::Storage, true));
    }
    pins.releaseAll(PinOwner::Storage);
    for (uint8_t sdPin : sdPins) {
        assert(fakePinModes[sdPin] == INPUT);
    }
}
