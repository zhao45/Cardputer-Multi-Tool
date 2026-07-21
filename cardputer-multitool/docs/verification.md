# MVP verification report

Date: 2026-07-21

## Added

- PlatformIO Cardputer firmware with menu, settings, and about screens.
- Asynchronous Voice TNT PCM capture and VTNT USB serial transport.
- USB HID macro engine with JSON profiles and tick-driven sequences.
- Centralized PinManager plus GPIO, incremental I²C scan, and UART terminal.
- Python 3.11 Windows Bridge with serial framing, WAV rebuild,
  faster-whisper adapter, clipboard output, and result/error packets.
- Protocol, pinout, architecture, installation, and licensing documents.

## Automated checks

```text
python -m unittest discover -s tests -v
7 tests passed

python -m compileall -q cardputer_bridge
passed

JSON parse: config.json, macros.json, windows_bridge/config.json
passed

CRC cross-language test vector
firmware_crc=0x471462e6 python_crc=0x471462e6 match=True
```

## Firmware build and upload status

Executed on 2026-07-21 with PlatformIO Core 6.1.19:

```text
Firmware build: success
RAM:   65,540 / 327,680 bytes (20.0%)
Flash: 701,927 / 3,342,336 bytes (21.0%)
firmware.bin: 702,336 bytes
littlefs.bin: 1,572,864 bytes
```

The bootloader, partition table, boot_app0, firmware, and LittleFS images were
written to the physical Cardputer. Esptool reported `Hash of data verified` for
every written region. A watchdog reset returned the device from the ROM
bootloader interface to the application USB CDC interface, and Windows opened
the application port successfully at 921600 baud.

This verifies build, flash integrity, reset behavior, and USB CDC availability.
Actual microphone quality, speech-to-text output, Grove I²C devices, GPIO
electrical behavior, and UART loopback still require user-facing hardware
tests.

## USB HID regression verification

Executed on 2026-07-21 after changing the composite USB startup to initialize
the explicit `USBCDC` and `USBHIDKeyboard` interfaces before `USB.begin()`.
Hotkey reports also retain short inter-report and key-hold delays.

```text
Firmware build: success
firmware.bin: 702,176 bytes
firmware SHA-256: 61C779355AFA4E9DCA62EA944F554352550719AB90EE84B5C96C6978A3014E2C
Flash offset: 0x10000
Esptool verification: Hash of data verified
Bootloader: COM9, MAC 28:84:85:75:C9:E0
Application CDC: COM12, 921600 baud open passed
Application HID: VID:PID 303A:1001, HID Keyboard Device started
LittleFS: preserved, not rewritten
```

The Cardputer displayed `Run: Copy` in the Windows profile, and a physical
Notepad test successfully copied and pasted selected text using Macro Pad keys
`1` and `2`. This verifies the complete path from Cardputer key input through
LittleFS mapping and USB HID delivery to Windows.

## Known issues

- The final two queued microphone chunks (about 40 ms) are intentionally not
  drained on key release in this MVP, keeping the UI loop non-blocking.
- PWM, IR TX, and I²C register read/write are the next Bit Pirate milestone.
- No physical-device soak test has been run yet.
