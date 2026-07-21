# MVP architecture

```text
M5 Cardputer
  App / screen state machine
    VoiceTnt -> fixed audio ring -> VTNT packets -> USB CDC
    MacroPad -> JSON actions -> USB HID keyboard
    BitPirateTools -> PinManager -> GPIO / Wire / Serial1
  LittleFS -> config.json + macros.json

Windows
  SerialPacketTransport -> PacketDecoder -> AudioReceiver -> WAV
                                             |
                                             v
                                      faster-whisper
                                             |
                                             v
                                  clipboard + Ctrl+V
                                             |
                                             v
                                  TRANSCRIPT to Cardputer
```

The Cardputer UI loop is a state machine. Microphone capture runs through the
M5Unified asynchronous recorder and three fixed buffers. I²C scans one address
per UI tick. Macro sequences execute one step per tick. No full recording is
kept in Cardputer RAM.

The first MVP intentionally excludes Wi-Fi transport, Bluetooth HID, deep
Office automation, PWM/IR UI, and the larger ESP32 Bit Pirate protocol set.

