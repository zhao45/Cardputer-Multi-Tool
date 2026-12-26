from __future__ import annotations

from contextlib import ExitStack
import time
from typing import Any, Callable


class TextOutput:
    def __init__(
        self,
        mode: str = "clipboard_paste",
        restore_clipboard: bool = True,
        *,
        clipboard: Any = None,
        keyboard_factory: Callable[[], Any] | None = None,
        sleep_fn: Callable[[float], None] = time.sleep,
    ) -> None:
        if mode not in {"clipboard_paste", "clipboard_only"}:
            raise ValueError(f"unsupported output mode: {mode}")
        self.mode = mode
        self.restore_clipboard = restore_clipboard
        self._clipboard = clipboard
        self._keyboard_factory = keyboard_factory
        self._sleep = sleep_fn

    def _get_clipboard(self) -> Any:
        if self._clipboard is not None:
            return self._clipboard
        import pyperclip

        return pyperclip

    def _create_keyboard(self) -> tuple[Any, dict[str, Any]]:
        if self._keyboard_factory is not None:
            return self._keyboard_factory(), {}
        from pynput.keyboard import Controller, Key

        special_keys: dict[str, Any] = {
            "ctrl": Key.ctrl,
            "shift": Key.shift,
            "alt": Key.alt,
            "enter": Key.enter,
            "tab": Key.tab,
            "esc": Key.esc,
            "backspace": Key.backspace,
            "delete": Key.delete,
            "space": Key.space,
            "home": Key.home,
            "end": Key.end,
            "up": Key.up,
            "down": Key.down,
            "left": Key.left,
            "right": Key.right,
        }
        return Controller(), special_keys

    def send_text(self, text: str) -> None:
        clipboard = self._get_clipboard()
        if self.mode == "clipboard_only":
            clipboard.copy(text)
            return

        previous: str | None = None
        if self.restore_clipboard:
            try:
                captured = clipboard.paste()
                if isinstance(captured, str):
                    previous = captured
            except Exception:
                previous = None

        clipboard.copy(text)
        self._sleep(0.05)
        self.send_keys((("ctrl", "v"),))

        if self.restore_clipboard and previous is not None:
            self._sleep(0.08)
            try:
                clipboard.copy(previous)
            except Exception:
                pass

    def send_keys(self, steps: tuple[tuple[str, ...], ...]) -> None:
        keyboard, special_keys = self._create_keyboard()
        for combo in steps:
            if not combo:
                continue
            resolved = [special_keys.get(token.lower(), token.lower()) for token in combo]
            *modifiers, final_key = resolved
            with ExitStack() as stack:
                for mod in modifiers:
                    stack.enter_context(keyboard.pressed(mod))
                keyboard.press(final_key)
                keyboard.release(final_key)
            if len(steps) > 1:
                self._sleep(0.02)
