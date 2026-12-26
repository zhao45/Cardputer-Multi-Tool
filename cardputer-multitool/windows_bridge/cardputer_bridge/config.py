from __future__ import annotations

from dataclasses import dataclass, fields
import json
from pathlib import Path
from typing import Any


@dataclass(slots=True)
class BridgeConfig:
    serial_port: str = "auto"
    baud: int = 921600
    model: str = "small"
    language: str = "zh-TW"
    device: str = "cpu"
    compute_type: str = "int8"
    output_mode: str = "clipboard_paste"
    restore_clipboard: bool = True
    voice_commands_enabled: bool = True
    auto_reconnect: bool = True
    reconnect_interval_seconds: float = 1.5
    keep_audio_files: bool = False
    audio_directory: str = "audio"
    log_level: str = "INFO"

    @classmethod
    def from_file(cls, path: Path) -> "BridgeConfig":
        if not path.exists():
            return cls()
        raw: dict[str, Any] = json.loads(path.read_text(encoding="utf-8"))
        allowed = {field.name for field in fields(cls)}
        return cls(**{key: value for key, value in raw.items() if key in allowed})

