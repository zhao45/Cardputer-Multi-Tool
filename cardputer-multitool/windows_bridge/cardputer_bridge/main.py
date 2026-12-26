from __future__ import annotations

import argparse
import logging
from pathlib import Path
import sys
import time

from . import __version__
from .audio_receiver import AudioReceiver
from .config import BridgeConfig
from .protocol import MessageType, Packet
from .serial_transport import SerialPacketTransport
from .single_instance import SingleInstance
from .speech_engine import SpeechEngine
from .text_output import TextOutput
from .voice_commands import match_voice_command

LOGGER = logging.getLogger("cardputer_bridge")


class Bridge:
    def __init__(
        self,
        config: BridgeConfig,
        base_directory: Path,
        *,
        transport: SerialPacketTransport | None = None,
        sleep_fn=time.sleep,
    ) -> None:
        self.config = config
        self.transport = transport or SerialPacketTransport(config.serial_port, config.baud)
        self.audio = AudioReceiver(base_directory / config.audio_directory)
        self.speech = SpeechEngine(config.model, config.device, config.compute_type)
        self.output = TextOutput(config.output_mode, config.restore_clipboard)
        self._sleep = sleep_fn

    def run(self) -> None:
        waiting_logged = False
        while True:
            try:
                self.transport.open()
                waiting_logged = False
                LOGGER.info("Connected to %s at %s baud", self.transport.port, self.config.baud)
                while True:
                    for packet in self.transport.read_packets():
                        self._handle(packet)
            except KeyboardInterrupt:
                raise
            except Exception as error:
                self.audio.cancel()
                self.transport.close()
                if not self.config.auto_reconnect:
                    raise
                if not waiting_logged:
                    LOGGER.warning(
                        "Serial link unavailable (%s); waiting to reconnect...",
                        error,
                    )
                    waiting_logged = True
                else:
                    LOGGER.debug("Reconnect attempt failed: %s", error)
                self._sleep(max(0.1, self.config.reconnect_interval_seconds))
            finally:
                self.transport.close()

    def _handle(self, packet: Packet) -> None:
        try:
            if packet.message_type is MessageType.HELLO:
                version = f"Windows Bridge {__version__}".encode("ascii")
                self.transport.send(MessageType.HELLO_ACK, 0, version)
            elif packet.message_type is MessageType.PING:
                self.transport.send(MessageType.PONG, packet.request_id)
            elif packet.message_type is MessageType.AUDIO_BEGIN:
                audio_format = self.audio.begin(packet.request_id, packet.payload)
                LOGGER.info("Recording request %s at %s Hz", packet.request_id, audio_format.sample_rate)
                self.transport.send(MessageType.STATUS, packet.request_id, b"Receiving audio...")
            elif packet.message_type is MessageType.AUDIO_CHUNK:
                self.audio.append(packet.request_id, packet.payload)
            elif packet.message_type is MessageType.AUDIO_END:
                self._finish_audio(packet.request_id)
            elif packet.message_type is MessageType.STATUS and packet.payload == b"cancelled":
                self.audio.cancel()
                LOGGER.info("Request %s cancelled", packet.request_id)
        except Exception as error:
            LOGGER.exception("Request %s failed", packet.request_id)
            self.audio.cancel()
            message = str(error).encode("utf-8", errors="replace")[:512]
            self.transport.send(MessageType.ERROR, packet.request_id, message)

    def _finish_audio(self, request_id: int) -> None:
        wav_path = self.audio.finish(request_id)
        self.transport.send(MessageType.STATUS, request_id, b"Recognizing speech...")
        try:
            text = self.speech.transcribe(wav_path, self.config.language)
            if not text:
                raise RuntimeError("speech engine returned empty text")
            command = (
                match_voice_command(text)
                if self.config.voice_commands_enabled
                else None
            )
            if command is not None and self.config.output_mode != "clipboard_only":
                self.output.send_keys(command.steps)
                reply = f"[CMD] {command.label}"
                self.transport.send(
                    MessageType.TRANSCRIPT,
                    request_id,
                    reply.encode("utf-8")[:2048],
                )
                LOGGER.info("Request %s executed command %s", request_id, command.label)
            else:
                self.output.send_text(text)
                self.transport.send(
                    MessageType.TRANSCRIPT,
                    request_id,
                    text.encode("utf-8")[:2048],
                )
                LOGGER.info("Request %s completed (%s characters)", request_id, len(text))
        finally:
            if not self.config.keep_audio_files:
                wav_path.unlink(missing_ok=True)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="Cardputer Multi-Tool Windows Bridge")
    parser.add_argument("--config", type=Path, default=Path("config.json"))
    parser.add_argument("--serial", dest="serial_port")
    parser.add_argument("--baud", type=int)
    parser.add_argument("--model")
    parser.add_argument("--language")
    parser.add_argument("--device")
    parser.add_argument("--compute-type")
    parser.add_argument("--output-mode", choices=("clipboard_paste", "clipboard_only"))
    parser.add_argument("--no-restore-clipboard", action="store_true")
    parser.add_argument("--no-voice-commands", action="store_true")
    parser.add_argument("--no-reconnect", action="store_true")
    parser.add_argument("--keep-audio", action="store_true")
    parser.add_argument("--debug", action="store_true")
    return parser


def main(argv: list[str] | None = None) -> int:
    arguments = build_parser().parse_args(argv)
    config = BridgeConfig.from_file(arguments.config)
    for field_name in ("serial_port", "baud", "model", "language", "device", "compute_type", "output_mode"):
        value = getattr(arguments, field_name)
        if value is not None:
            setattr(config, field_name, value)
    if arguments.no_restore_clipboard:
        config.restore_clipboard = False
    if arguments.no_voice_commands:
        config.voice_commands_enabled = False
    if arguments.no_reconnect:
        config.auto_reconnect = False
    if arguments.keep_audio:
        config.keep_audio_files = True
    if arguments.debug:
        config.log_level = "DEBUG"

    logging.basicConfig(
        level=getattr(logging, config.log_level.upper(), logging.INFO),
        format="%(asctime)s %(levelname)s %(name)s: %(message)s",
    )
    instance = SingleInstance("Local\\CardputerVoiceTNTBridge")
    if not instance.acquire():
        LOGGER.info("Voice TNT Bridge is already running")
        return 0
    try:
        Bridge(config, arguments.config.parent.resolve()).run()
    except KeyboardInterrupt:
        LOGGER.info("Stopped")
        return 0
    except Exception as error:
        LOGGER.error("Bridge stopped: %s", error)
        return 1
    finally:
        instance.release()
    return 0


if __name__ == "__main__":
    sys.exit(main())
