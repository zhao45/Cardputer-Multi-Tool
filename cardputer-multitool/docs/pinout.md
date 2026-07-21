# Cardputer Original pin safety

The MVP follows the Cardputer mapping in the supplied ESP32 Bit Pirate source.
Only the two Grove pins can be allocated by hardware tools.

| Logical use | GPIO | MVP modes |
|---|---:|---|
| Grove SDA / UART RX | 1 | GPIO, I²C SDA, UART RX |
| Grove SCL / UART TX | 2 | GPIO, I²C SCL, UART TX |
| Built-in IR TX | 44 | reserved; not exposed in this MVP |

Every other GPIO is treated as protected. `PinManager` enforces exclusive
ownership. Leaving GPIO, I²C, UART, or the Bit Pirate menu stops the peripheral,
changes allocated pins to `INPUT`, clears pulls, and releases ownership.

## Electrical warning

- Cardputer GPIO is 3.3 V logic. Never connect a 5 V signal directly.
- Connect grounds before using I²C or UART.
- Verify target voltage and pin direction before enabling GPIO output.
- GPIO 1/2 are shared: only one Bit Pirate mode may use them at a time.

