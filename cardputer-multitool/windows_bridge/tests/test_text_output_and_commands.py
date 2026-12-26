from __future__ import annotations

from contextlib import contextmanager
import unittest

from cardputer_bridge.text_output import TextOutput
from cardputer_bridge.voice_commands import match_voice_command


class FakeClipboard:
    def __init__(self, initial: str = "original clipboard") -> None:
        self.current = initial
        self.history: list[str] = []

    def paste(self) -> str:
        return self.current

    def copy(self, value: str) -> None:
        self.current = value
        self.history.append(value)


class FakeKeyboard:
    def __init__(self) -> None:
        self.events: list[tuple[str, str]] = []
        self._held: list[str] = []

    @contextmanager
    def pressed(self, key: str):
        self._held.append(key)
        self.events.append(("down", key))
        try:
            yield
        finally:
            self._held.remove(key)
            self.events.append(("up", key))

    def press(self, key: str) -> None:
        self.events.append(("press", "+".join([*self._held, key])))

    def release(self, key: str) -> None:
        self.events.append(("release", key))


class TextOutputAndVoiceCommandTests(unittest.TestCase):
    def test_paste_restores_previous_clipboard_by_default(self) -> None:
        clipboard = FakeClipboard("user secret note")
        keyboard = FakeKeyboard()
        output = TextOutput(
            "clipboard_paste",
            restore_clipboard=True,
            clipboard=clipboard,
            keyboard_factory=lambda: keyboard,
            sleep_fn=lambda _: None,
        )

        output.send_text("語音輸入測試")

        self.assertEqual(clipboard.history, ["語音輸入測試", "user secret note"])
        self.assertEqual(clipboard.current, "user secret note")
        self.assertIn(("press", "ctrl+v"), keyboard.events)

    def test_clipboard_only_keeps_new_text_on_clipboard(self) -> None:
        clipboard = FakeClipboard("old")
        keyboard = FakeKeyboard()
        output = TextOutput(
            "clipboard_only",
            restore_clipboard=True,
            clipboard=clipboard,
            keyboard_factory=lambda: keyboard,
            sleep_fn=lambda _: None,
        )

        output.send_text("只複製不貼上")

        self.assertEqual(clipboard.current, "只複製不貼上")
        self.assertEqual(keyboard.events, [])

    def test_voice_commands_match_exact_phrases_with_punctuation(self) -> None:
        cmd = match_voice_command("  換行。 ")
        self.assertIsNotNone(cmd)
        assert cmd is not None
        self.assertEqual(cmd.label, "Enter")
        self.assertEqual(cmd.steps, (("enter",),))

        undo = match_voice_command("復原！")
        self.assertIsNotNone(undo)
        assert undo is not None
        self.assertEqual(undo.steps, (("ctrl", "z"),))

        self.assertIsNone(match_voice_command("請幫我換行一下謝謝"))

    def test_multi_step_command_sends_all_key_combinations(self) -> None:
        keyboard = FakeKeyboard()
        output = TextOutput(
            "clipboard_paste",
            clipboard=FakeClipboard(),
            keyboard_factory=lambda: keyboard,
            sleep_fn=lambda _: None,
        )
        cmd = match_voice_command("清空本行")
        assert cmd is not None

        output.send_keys(cmd.steps)

        pressed = [event[1] for event in keyboard.events if event[0] == "press"]
        self.assertEqual(pressed, ["end", "shift+home", "backspace"])


if __name__ == "__main__":
    unittest.main()
