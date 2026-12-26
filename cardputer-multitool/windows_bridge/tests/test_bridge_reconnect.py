from __future__ import annotations

from pathlib import Path
import tempfile
import unittest

from cardputer_bridge.config import BridgeConfig
from cardputer_bridge.main import Bridge
from cardputer_bridge.protocol import MessageType, Packet


class FakeReconnectTransport:
    def __init__(self) -> None:
        self.port = "COM12"
        self.open_calls = 0
        self.sent: list[tuple[MessageType, int, bytes]] = []
        self._step = 0

    def open(self) -> None:
        self.open_calls += 1
        if self.open_calls == 1:
            raise OSError("Cardputer not plugged in yet")
        self.port = f"COM{10 + self.open_calls}"

    def close(self) -> None:
        pass

    def read_packets(self) -> list[Packet]:
        self._step += 1
        if self._step == 1:
            return [Packet(MessageType.HELLO, 0, b"Cardputer")]
        if self._step == 2:
            raise OSError("USB cable unplugged")
        if self._step == 3:
            return [Packet(MessageType.PING, 9, b"")]
        raise KeyboardInterrupt()

    def send(self, message_type: MessageType, request_id: int, payload: bytes = b"") -> None:
        self.sent.append((message_type, request_id, payload))


class BridgeReconnectTests(unittest.TestCase):
    def test_bridge_recovers_from_startup_wait_and_usb_disconnect(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            config = BridgeConfig(auto_reconnect=True, reconnect_interval_seconds=0.0)
            transport = FakeReconnectTransport()
            sleeps: list[float] = []
            bridge = Bridge(
                config,
                Path(directory),
                transport=transport,  # type: ignore[arg-type]
                sleep_fn=sleeps.append,
            )

            with self.assertRaises(KeyboardInterrupt):
                bridge.run()

            self.assertEqual(transport.open_calls, 3)
            self.assertEqual(len(sleeps), 2)
            self.assertEqual(transport.sent[0][0], MessageType.HELLO_ACK)
            self.assertEqual(transport.sent[1], (MessageType.PONG, 9, b""))


if __name__ == "__main__":
    unittest.main()
