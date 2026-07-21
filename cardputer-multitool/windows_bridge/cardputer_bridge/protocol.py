from __future__ import annotations

from dataclasses import dataclass
from enum import IntEnum
import struct
import zlib

MAGIC = b"VTNT"
VERSION = 1
MAX_PAYLOAD = 2048
HEADER = struct.Struct("<4sBBII")
CRC = struct.Struct("<I")
AUDIO_FORMAT = struct.Struct("<IHH")


class MessageType(IntEnum):
    HELLO = 0x01
    HELLO_ACK = 0x02
    AUDIO_BEGIN = 0x10
    AUDIO_CHUNK = 0x11
    AUDIO_END = 0x12
    TRANSCRIPT = 0x20
    STATUS = 0x21
    ERROR = 0x22
    PING = 0x30
    PONG = 0x31


@dataclass(frozen=True, slots=True)
class Packet:
    message_type: MessageType
    request_id: int
    payload: bytes = b""


def encode_packet(
    message_type: MessageType, request_id: int, payload: bytes = b""
) -> bytes:
    if len(payload) > MAX_PAYLOAD:
        raise ValueError(f"payload exceeds {MAX_PAYLOAD} bytes")
    header = HEADER.pack(MAGIC, VERSION, int(message_type), len(payload), request_id)
    checksum = zlib.crc32(header[4:] + payload) & 0xFFFFFFFF
    return header + payload + CRC.pack(checksum)


class PacketDecoder:
    """Incremental, corruption-tolerant VTNT packet decoder."""

    def __init__(self) -> None:
        self._buffer = bytearray()

    def feed(self, data: bytes) -> list[Packet]:
        self._buffer.extend(data)
        packets: list[Packet] = []
        while True:
            magic_at = self._buffer.find(MAGIC)
            if magic_at < 0:
                if len(self._buffer) > len(MAGIC) - 1:
                    del self._buffer[: -(len(MAGIC) - 1)]
                break
            if magic_at > 0:
                del self._buffer[:magic_at]
            if len(self._buffer) < HEADER.size:
                break

            _, version, raw_type, length, request_id = HEADER.unpack_from(self._buffer)
            if version != VERSION or length > MAX_PAYLOAD:
                del self._buffer[0]
                continue
            frame_length = HEADER.size + length + CRC.size
            if len(self._buffer) < frame_length:
                break

            frame = bytes(self._buffer[:frame_length])
            expected_crc = CRC.unpack_from(frame, HEADER.size + length)[0]
            actual_crc = zlib.crc32(frame[4 : HEADER.size + length]) & 0xFFFFFFFF
            if actual_crc != expected_crc:
                del self._buffer[0]
                continue
            try:
                message_type = MessageType(raw_type)
            except ValueError:
                del self._buffer[:frame_length]
                continue
            payload = frame[HEADER.size : HEADER.size + length]
            packets.append(Packet(message_type, request_id, payload))
            del self._buffer[:frame_length]
        return packets

