# VTNT USB Serial protocol

Voice TNT uses a binary framed protocol over the Cardputer native USB CDC
interface. The same USB device also exposes HID keyboard reports.

## Frame

All integers are little-endian.

| Field | Size | Value |
|---|---:|---|
| Magic | 4 | ASCII `VTNT` |
| Version | 1 | `1` |
| Type | 1 | message type |
| Payload length | 4 | 0–2048 |
| Request ID | 4 | unsigned counter |
| Payload | N | message-specific bytes |
| CRC32 | 4 | IEEE CRC32 of Version through Payload |

Decoders discard bytes until the next valid magic marker after malformed
lengths, unknown versions, or CRC failures.

## Message types

| Type | Name | Payload |
|---:|---|---|
| `0x01` | HELLO | UTF-8 device/version |
| `0x02` | HELLO_ACK | UTF-8 bridge/version |
| `0x10` | AUDIO_BEGIN | `<IHH`: sample rate, channels, bits/sample |
| `0x11` | AUDIO_CHUNK | signed PCM little-endian |
| `0x12` | AUDIO_END | empty |
| `0x20` | TRANSCRIPT | UTF-8 recognized text |
| `0x21` | STATUS | UTF-8 status or `cancelled` |
| `0x22` | ERROR | UTF-8 safe error message |
| `0x30` | PING | optional bytes |
| `0x31` | PONG | optional bytes |

The MVP sends 320 mono samples (640 bytes, 20 ms at 16 kHz) in each audio
chunk. The bridge adds the WAV header after `AUDIO_END`; raw audio is never
mixed with text logs on the serial channel.

