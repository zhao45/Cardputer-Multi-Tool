#include <cassert>

#include "bit_pirate_common.h"

int main() {
    PinManager pins;

    assert(pins.acquire(BoardPins::GroveSdaRx, PinOwner::Gpio));
    assert(!pins.acquire(BoardPins::GroveSdaRx, PinOwner::I2c));
    assert(pins.setOutput(BoardPins::GroveSdaRx, PinOwner::Gpio, true));
    assert(fakePinModes[BoardPins::GroveSdaRx] == OUTPUT);
    assert(fakePinValues[BoardPins::GroveSdaRx] == HIGH);

    pins.releaseAll(PinOwner::Gpio);
    assert(fakePinModes[BoardPins::GroveSdaRx] == INPUT);
    assert(pins.isAvailable(BoardPins::GroveSdaRx, PinOwner::I2c));

    assert(pins.acquire(BoardPins::GroveSdaRx, PinOwner::I2c));
    assert(pins.acquire(BoardPins::GroveSclTx, PinOwner::I2c));
    pins.releaseAll(PinOwner::I2c);
    assert(fakePinModes[BoardPins::GroveSdaRx] == INPUT);
    assert(fakePinModes[BoardPins::GroveSclTx] == INPUT);
    assert(pins.isAvailable(BoardPins::GroveSdaRx, PinOwner::Uart));
    assert(pins.isAvailable(BoardPins::GroveSclTx, PinOwner::Uart));

    assert(!pins.acquire(3, PinOwner::Gpio));
    assert(!pins.acquire(BoardPins::InfraredTx, PinOwner::Gpio));
    assert(pins.acquire(BoardPins::InfraredTx, PinOwner::Infrared));
    pins.releaseAll(PinOwner::Infrared);
    assert(fakePinModes[BoardPins::InfraredTx] == INPUT);
}
