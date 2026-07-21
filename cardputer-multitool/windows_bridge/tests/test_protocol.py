import unittest

from cardputer_bridge.protocol import MessageType, PacketDecoder, encode_packet


class ProtocolTests(unittest.TestCase):
    def test_known_crc_vector_matches_firmware_algorithm(self) -> None:
        encoded = encode_packet(
            MessageType.AUDIO_BEGIN,
            42,
            bytes.fromhex("803e000001001000"),
        )
        self.assertEqual(encoded[-4:].hex(), "e6621447")

    def test_fragmented_packet_round_trip(self) -> None:
        encoded = encode_packet(MessageType.TRANSCRIPT, 42, "測試".encode())
        decoder = PacketDecoder()
        packets = []
        for byte in encoded:
            packets.extend(decoder.feed(bytes([byte])))
        self.assertEqual(len(packets), 1)
        self.assertEqual(packets[0].request_id, 42)
        self.assertEqual(packets[0].payload.decode(), "測試")

    def test_bad_crc_is_skipped_and_next_packet_decodes(self) -> None:
        damaged = bytearray(encode_packet(MessageType.STATUS, 1, b"bad"))
        damaged[-1] ^= 0xFF
        valid = encode_packet(MessageType.PONG, 2)
        packets = PacketDecoder().feed(b"noise" + damaged + valid)
        self.assertEqual([(packet.message_type, packet.request_id) for packet in packets], [(MessageType.PONG, 2)])


if __name__ == "__main__":
    unittest.main()
