from __future__ import annotations

from pathlib import Path


class SpeechEngine:
    def __init__(self, model_name: str, device: str, compute_type: str) -> None:
        self.model_name = model_name
        self.device = device
        self.compute_type = compute_type
        self._model = None

    def _ensure_model(self):
        if self._model is None:
            from faster_whisper import WhisperModel

            self._model = WhisperModel(
                self.model_name,
                device=self.device,
                compute_type=self.compute_type,
            )
        return self._model

    def transcribe(self, wav_path: Path, language: str | None = None) -> str:
        model = self._ensure_model()
        whisper_language = {
            "zh-TW": "zh",
            "zh-CN": "zh",
            "auto": None,
        }.get(language, language)
        segments, _ = model.transcribe(
            str(wav_path),
            language=whisper_language,
            vad_filter=True,
            beam_size=5,
        )
        return "".join(segment.text for segment in segments).strip()

