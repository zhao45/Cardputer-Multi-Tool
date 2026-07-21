from pathlib import Path
import struct
import tempfile
import unittest
import wave

from cardputer_bridge.audio_receiver import AudioReceiver
from cardputer_bridge.protocol import AUDIO_FORMAT


class AudioReceiverTests(unittest.TestCase):
    def test_pcm_is_rebuilt_as_valid_wav(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            receiver = AudioReceiver(Path(directory))
            receiver.begin(7, AUDIO_FORMAT.pack(16000, 1, 16))
            pcm = struct.pack("<4h", 0, 100, -100, 0)
            receiver.append(7, pcm)
            path = receiver.finish(7)
            with wave.open(str(path), "rb") as source:
                self.assertEqual(source.getframerate(), 16000)
                self.assertEqual(source.getnchannels(), 1)
                self.assertEqual(source.getsampwidth(), 2)
                self.assertEqual(source.readframes(4), pcm)

    def test_wrong_request_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            receiver = AudioReceiver(Path(directory))
            receiver.begin(1, AUDIO_FORMAT.pack(16000, 1, 16))
            with self.assertRaises(ValueError):
                receiver.append(2, b"\0\0")


if __name__ == "__main__":
    unittest.main()

