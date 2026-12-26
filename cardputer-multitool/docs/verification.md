# Verification report

## 0.2.2 full Bit Pirate extraction, UI/Settings upgrade, and Bridge resilience

Date: 2026-12-26

Completed extraction of all 14 Bit Pirate modes into dedicated stateful tool
classes (`GpioTool`, `I2cTool`, `UartTool`, `PwmTool`, `OneWireTool`,
`TwoWireTool`, `CanTool`, `WifiScanTool`, `BleScanTool`, `InfraredTool`,
`AudioLedTool`, `StorageTool`, `PinInfoTool`), added GPIO frequency/duty-cycle
measurement, I²C common chip hints and found-device cycling, UART ASCII/HEX
dual mode plus G1 non-blocking auto-baud detection, Flipper Zero `.ir` microSD
loader (parsed + raw 38 kHz waveforms), partial-redraw anti-flicker rendering,
interactive Settings persistence, dynamic Cardputer Original/ADV board detection,
Macro Pad profile persistence plus transient microSD `macros.json` loading,
Voice TNT tail-chunk draining and timeout detection, and Windows Bridge
auto-reconnect, clipboard restore, and voice commands:

```text
PlatformIO Cardputer firmware build: success
RAM: 97,540 / 327,680 bytes (29.8%)
Flash: 1,640,655 / 3,342,336 bytes (49.1%)
PlatformIO LittleFS image build: success
Windows Bridge unit tests: 16 passed
Python module compilation: passed
Firmware defaults, protocol IDs, and 4-way release version contracts: 4 passed
Host-compiled PinManager, VoiceProtocol & BitPirateParsers C++ tests: 3 passed
git diff --check: passed
```

## Bit Pirate module extraction candidate

Date: 2026-12-21

Automated verification after extracting GPIO, I²C, and UART into separate
stateful classes and moving `PinManager` into its own compilation unit:

```text
PlatformIO Cardputer firmware build: success
RAM: 93,132 / 327,680 bytes (28.4%)
Flash: 1,624,379 / 3,342,336 bytes (48.6%)
PlatformIO LittleFS image build: success
Windows Bridge unit tests: 11 passed
Python module compilation: passed
Firmware defaults, protocol IDs, and release version contracts: 4 passed
Host-compiled PinManager ownership/release smoke test: passed
git diff --check: passed
```

These checks verify compilation, shared settings/protocol contracts, and pin
ownership cleanup logic under host stubs. They do not exercise LittleFS writes,
the USB HID Voice TNT launch path, Macro Pad input/output, or electrical
peripheral behavior on the device. The post-extraction Cardputer ADV checks for
settings persistence, Voice TNT, Macro Pad, GPIO, I²C, UART, and G1/G2 Hi-Z
remain pending in the [hardware validation table](hardware-validation.md).

## 0.2.1 repository audit and Bit Pirate hardening

Date: 2026-08-12

Re-audited the firmware, Windows Bridge, documentation, build inputs, and
repository privacy. Added Pin Information, 100/400 kHz I²C selection,
1/2/4/8-byte register reads and scan timing. GPIO pulse capture, 1-Wire search,
microphone sampling, UART receive, and microSD directory listing now yield back
to the UI loop. Wi-Fi and BLE use passive scan settings. Half-duplex UART keeps
G1 in RX/Hi-Z while idle and only attaches TX for an intentional line send.
External pins remain centrally allocated and return to Hi-Z on exit.

Final clean checks:

```text
PlatformIO firmware build: success
PlatformIO LittleFS build: success
RAM:   93,084 / 327,680 bytes (28.4%)
Flash: 1,623,519 / 3,342,336 bytes (48.6%)
firmware.bin: 1,623,920 bytes
firmware SHA-256: 1F04C4448AE53B0C2AAB501FFD6798AE257DF9B996E2CB97A0A79D03B9C73D65
firmware.factory.bin: 1,689,456 bytes
factory SHA-256: E8A62E8E7426394E10CC2ECDC85F5210194A7AE8EA06F5C01C96F0DDB406615B
littlefs.bin: 1,572,864 bytes
littlefs SHA-256: 962840D385F8D43DA00ED35DB1226511759CE29CD60934065F73C685134C82C2

python -m unittest discover -s tests -v
11 tests passed

python -m compileall -q cardputer_bridge
passed

editable package metadata: cardputer-bridge 0.2.1
Start Voice TNT.cmd --check: passed
voicetnt: protocol registration path check: passed
JSON parse: config.json, macros.json, windows_bridge/config.json
passed
```

## 2026-08-12 Cardputer ADV hardware check

The user's photograph identified the physical unit as Cardputer ADV. The pinned
M5Cardputer/M5Unified libraries detect `board_M5CardputerADV` and provide the ADV
keyboard, display, audio, SD, and RGB board support. The generic Bit Pirate pin
manager intentionally remains limited to the G1/G2 Grove pins shared by
Original and ADV; ADV EXT bus pins are not exposed by this release.

The first 0.2.1 image was written as bootloader, partition table, boot_app0,
firmware, and LittleFS. Esptool verified all five regions. The application then
re-enumerated on COM12 with USB CDC and HID Keyboard status `OK`. Serial bridge
auto-discovery selected COM12 and opened it at 921600 baud. A physical Voice TNT
test captured the ADV microphone, transmitted audio to the Windows Bridge,
recognized the Mandarin phrase `語音測試成功`, and copied/pasted the result.

The Bit Pirate menu was then observed to flicker. A deterministic source check
confirmed that `BitPirateTools::tick()` called full-screen `draw(false)` while
idle. The unconditional redraw was removed, navigation help was changed to
`Fn+UP/DOWN | Fn+ENTER | TAB page`, and a three-page indicator was added.

The display-fix firmware was rebuilt and written only to application offset
`0x10000`; LittleFS and the partition table were preserved:

```text
Target hardware: Cardputer ADV / ESP32-S3 revision v0.2 / 8 MB flash
Bootloader port: COM9
Application port: COM12
RAM:   93,084 / 327,680 bytes (28.4%)
Flash: 1,623,519 / 3,342,336 bytes (48.6%)
firmware.bin: 1,623,920 bytes
firmware SHA-256: 6D51FC8EFEA17720C7AE0AE9B43A9915CC3098547AD781980DE7BB873AE5A5F5
Flash offset: 0x10000
Esptool verification: Hash of data verified
Application USB CDC: COM12, status OK
Application HID Keyboard: status OK
LittleFS: preserved during display-fix upload
```

The user then confirmed on the physical Cardputer ADV that the menu no longer
flickers and that Fn+Up/Down navigation and page switching work correctly.
GPIO/bus/IR/SD/CAN electrical behavior still requires the corresponding
peripheral or receiver.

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
Bootloader: detected and accepted by esptool
Application CDC: re-enumerated and opened at 921600 baud
Application HID: VID:PID 303A:1001, HID Keyboard Device started
LittleFS: preserved, not rewritten
```

The Cardputer displayed `Run: Copy` in the Windows profile, and a physical
Notepad test successfully copied and pasted selected text using Macro Pad keys
`1` and `2`. This verifies the complete path from Cardputer key input through
LittleFS mapping and USB HID delivery to Windows.

## Known issues

- The 0.2.2 release candidate is build-verified and covered by host C++ and
  Python contract tests; post-refactor physical peripheral checks remain tracked
  in the [hardware validation table](hardware-validation.md).
- Half-duplex UART compatibility depends on the target's single-wire timing and
  electrical design; RS-485 still requires a transceiver and direction control.
- BLE scanning, IR protocol/code conventions, SD card compatibility, and CAN
  bus timing require target-specific hardware validation.
- No physical-device soak test has been run yet.
