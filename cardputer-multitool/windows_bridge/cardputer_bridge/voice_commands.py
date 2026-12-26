from __future__ import annotations

from dataclasses import dataclass
import re


@dataclass(frozen=True, slots=True)
class VoiceCommand:
    label: str
    steps: tuple[tuple[str, ...], ...]


_TRAILING_PUNCTUATION = re.compile(r"[\s。，、！？!?,.;；:：…~～]+$")
_LEADING_PUNCTUATION = re.compile(r"^[\s。，、！？!?,.;；:：…~～]+")


COMMANDS: dict[str, VoiceCommand] = {
    "換行": VoiceCommand("Enter", (("enter",),)),
    "新的一行": VoiceCommand("Enter", (("enter",),)),
    "enter": VoiceCommand("Enter", (("enter",),)),
    "new line": VoiceCommand("Enter", (("enter",),)),
    "newline": VoiceCommand("Enter", (("enter",),)),
    "退格": VoiceCommand("Backspace", (("backspace",),)),
    "倒退": VoiceCommand("Backspace", (("backspace",),)),
    "backspace": VoiceCommand("Backspace", (("backspace",),)),
    "刪除": VoiceCommand("Delete", (("delete",),)),
    "delete": VoiceCommand("Delete", (("delete",),)),
    "全選": VoiceCommand("Select All", (("ctrl", "a"),)),
    "select all": VoiceCommand("Select All", (("ctrl", "a"),)),
    "複製": VoiceCommand("Copy", (("ctrl", "c"),)),
    "copy": VoiceCommand("Copy", (("ctrl", "c"),)),
    "貼上": VoiceCommand("Paste", (("ctrl", "v"),)),
    "paste": VoiceCommand("Paste", (("ctrl", "v"),)),
    "剪下": VoiceCommand("Cut", (("ctrl", "x"),)),
    "cut": VoiceCommand("Cut", (("ctrl", "x"),)),
    "復原": VoiceCommand("Undo", (("ctrl", "z"),)),
    "上一步": VoiceCommand("Undo", (("ctrl", "z"),)),
    "undo": VoiceCommand("Undo", (("ctrl", "z"),)),
    "重做": VoiceCommand("Redo", (("ctrl", "y"),)),
    "下一步": VoiceCommand("Redo", (("ctrl", "y"),)),
    "redo": VoiceCommand("Redo", (("ctrl", "y"),)),
    "儲存": VoiceCommand("Save", (("ctrl", "s"),)),
    "存檔": VoiceCommand("Save", (("ctrl", "s"),)),
    "save": VoiceCommand("Save", (("ctrl", "s"),)),
    "清空本行": VoiceCommand(
        "Clear Line", (("end",), ("shift", "home"), ("backspace",))
    ),
    "刪除整行": VoiceCommand(
        "Clear Line", (("end",), ("shift", "home"), ("backspace",))
    ),
    "clear line": VoiceCommand(
        "Clear Line", (("end",), ("shift", "home"), ("backspace",))
    ),
}


def normalize_utterance(text: str) -> str:
    cleaned = _LEADING_PUNCTUATION.sub("", text)
    cleaned = _TRAILING_PUNCTUATION.sub("", cleaned)
    cleaned = re.sub(r"\s+", " ", cleaned)
    return cleaned.lower()


def match_voice_command(text: str) -> VoiceCommand | None:
    normalized = normalize_utterance(text)
    if not normalized:
        return None
    return COMMANDS.get(normalized)
