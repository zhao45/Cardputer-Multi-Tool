from __future__ import annotations

import time


class TextOutput:
    def __init__(self, mode: str = "clipboard_paste") -> None:
        if mode not in {"clipboard_paste", "clipboard_only"}:
            raise ValueError(f"unsupported output mode: {mode}")
        self.mode = mode

    def send_text(self, text: str) -> None:
        import pyperclip

        pyperclip.copy(text)
        if self.mode == "clipboard_only":
            return
        from pynput.keyboard import Controller, Key

        keyboard = Controller()
        time.sleep(0.05)
        with keyboard.pressed(Key.ctrl):
            keyboard.press("v")
            keyboard.release("v")

