from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import wave

from .protocol import AUDIO_FORMAT


@dataclass(frozen=True, slots=True)
class AudioFormat:
    sample_rate: int
    channels: int
    bits_per_sample: int


class AudioReceiver:
    def __init__(self, output_directory: Path, max_audio_bytes: int = 2_000_000) -> None:
        self.output_directory = output_directory
        self.max_audio_bytes = max_audio_bytes
        self.request_id: int | None = None
        self.format: AudioFormat | None = None
        self._pcm = bytearray()

    def begin(self, request_id: int, payload: bytes) -> AudioFormat:
        if len(payload) != AUDIO_FORMAT.size:
            raise ValueError("invalid AUDIO_BEGIN payload")
        sample_rate, channels, bits = AUDIO_FORMAT.unpack(payload)
        if sample_rate not in (8000, 16000, 22050, 44100, 48000):
            raise ValueError("unsupported sample rate")
        if channels not in (1, 2) or bits != 16:
            raise ValueError("only 16-bit mono/stereo PCM is supported")
        self.request_id = request_id
        self.format = AudioFormat(sample_rate, channels, bits)
        self._pcm.clear()
        return self.format

    def append(self, request_id: int, payload: bytes) -> None:
        if request_id != self.request_id or self.format is None:
            raise ValueError("AUDIO_CHUNK does not match an active request")
        if len(self._pcm) + len(payload) > self.max_audio_bytes:
            self.cancel()
            raise ValueError("audio exceeds configured safety limit")
        self._pcm.extend(payload)

    def finish(self, request_id: int) -> Path:
        if request_id != self.request_id or self.format is None:
            raise ValueError("AUDIO_END does not match an active request")
        if not self._pcm:
            raise ValueError("recording contains no PCM data")
        self.output_directory.mkdir(parents=True, exist_ok=True)
        path = self.output_directory / f"voice-{request_id}.wav"
        with wave.open(str(path), "wb") as output:
            output.setnchannels(self.format.channels)
            output.setsampwidth(self.format.bits_per_sample // 8)
            output.setframerate(self.format.sample_rate)
            output.writeframes(self._pcm)
        self.cancel()
        return path

    def cancel(self) -> None:
        self.request_id = None
        self.format = None
        self._pcm.clear()

