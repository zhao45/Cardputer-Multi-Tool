#include <Arduino.h>
#include <USBCDC.h>
#include <USBHIDKeyboard.h>

#include "app.h"

// USB interfaces must have static lifetime so TinyUSB can register the
// composite CDC + HID descriptors before the device stack starts.
USBHIDKeyboard hidKeyboard;
USBCDC usbSerial(0);
App application(hidKeyboard, usbSerial);

void setup() {
    usbSerial.begin(921600);
    application.begin();
}

void loop() {
    application.tick();
}
