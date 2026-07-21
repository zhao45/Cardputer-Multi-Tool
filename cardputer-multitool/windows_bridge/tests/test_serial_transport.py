from __future__ import annotations

from types import SimpleNamespace
import unittest

from cardputer_bridge.serial_transport import select_serial_port


def port(device: str, description: str, vid: int | None = None, pid: int | None = None):
    return SimpleNamespace(
        device=device,
        description=description,
        vid=vid,
        pid=pid,
    )


class SerialPortSelectionTests(unittest.TestCase):
    def test_prefers_cardputer_usb_id_over_other_usb_serial_devices(self) -> None:
        ports = [
            port("COM21", "USB-Enhanced-SERIAL CH343", 0x1A86, 0x55D3),
            port("COM12", "USB Serial Device", 0x303A, 0x1001),
        ]

        self.assertEqual(select_serial_port(ports), "COM12")

    def test_uses_named_esp32_device_when_usb_id_is_unavailable(self) -> None:
        ports = [
            port("COM1", "Communications Port"),
            port("COM8", "Espressif ESP32-S3"),
        ]

        self.assertEqual(select_serial_port(ports), "COM8")

    def test_rejects_ambiguous_ports_instead_of_guessing(self) -> None:
        ports = [
            port("COM4", "USB Serial Device"),
            port("COM5", "USB Serial Device"),
        ]

        with self.assertRaisesRegex(RuntimeError, "use --serial COMx"):
            select_serial_port(ports)


if __name__ == "__main__":
    unittest.main()
