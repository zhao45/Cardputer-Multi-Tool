from __future__ import annotations

from .protocol import MessageType, Packet, PacketDecoder, encode_packet


CARDPUTER_USB_IDS = {(0x303A, 0x1001)}


def select_serial_port(ports) -> str:
    ports = list(ports)
    if not ports:
        raise RuntimeError("no serial ports found")

    cardputers = [
        port
        for port in ports
        if (getattr(port, "vid", None), getattr(port, "pid", None)) in CARDPUTER_USB_IDS
    ]
    if cardputers:
        return cardputers[0].device

    named = [
        port
        for port in ports
        if any(
            token in (getattr(port, "description", "") or "").lower()
            for token in ("cardputer", "esp32", "espressif")
        )
    ]
    if named:
        return named[0].device

    usb_ports = [
        port
        for port in ports
        if "usb" in (getattr(port, "description", "") or "").lower()
    ]
    if len(usb_ports) == 1:
        return usb_ports[0].device
    if len(ports) == 1:
        return ports[0].device

    devices = ", ".join(port.device for port in ports)
    raise RuntimeError(
        f"Cardputer serial port was not found among: {devices}; use --serial COMx"
    )


def discover_serial_port() -> str:
    from serial.tools import list_ports

    return select_serial_port(list_ports.comports())


class SerialPacketTransport:
    def __init__(self, port: str, baud: int) -> None:
        self.requested_port = port
        self.port = port
        self.baud = baud
        self._serial = None
        self._decoder = PacketDecoder()

    def open(self) -> None:
        import serial

        self.close()
        self._decoder = PacketDecoder()
        resolved_port = (
            discover_serial_port()
            if self.requested_port == "auto"
            else self.requested_port
        )
        self._serial = serial.Serial(
            resolved_port, self.baud, timeout=0.2, write_timeout=2
        )
        self.port = resolved_port

    def close(self) -> None:
        if self._serial is not None:
            try:
                self._serial.close()
            except OSError:
                pass
            self._serial = None

    def read_packets(self) -> list[Packet]:
        if self._serial is None:
            raise RuntimeError("serial transport is not open")
        waiting = max(1, self._serial.in_waiting)
        return self._decoder.feed(self._serial.read(waiting))

    def send(self, message_type: MessageType, request_id: int, payload: bytes = b"") -> None:
        if self._serial is None:
            raise RuntimeError("serial transport is not open")
        self._serial.write(encode_packet(message_type, request_id, payload))
        self._serial.flush()
