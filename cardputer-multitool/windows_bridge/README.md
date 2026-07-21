# Cardputer Windows Bridge

The bridge receives 16 kHz/16-bit PCM from the Cardputer over the binary VTNT
USB serial protocol, writes a WAV file, transcribes it with `faster-whisper`,
copies the result to the Windows clipboard, presses `Ctrl+V`, and returns the
transcript to the Cardputer.

## Install and run

```powershell
cd windows_bridge
py -3.11 -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install -e .
python -m cardputer_bridge
```

After the environment is installed, Windows users can double-click
`Start Voice TNT.cmd` in the project root. The launcher uses the existing
`windows_bridge/.venv`, reads `config.json`, and automatically prefers the
Cardputer USB device with VID:PID `303A:1001` instead of another USB serial
adapter.

Run `Register Voice TNT Protocol.cmd` once on each Windows computer. It
registers the per-user `voicetnt:` URL protocol for the current project path.
After the matching firmware is flashed, entering the Cardputer Voice TNT screen
opens `voicetnt:` and starts the bridge automatically. A Windows named mutex
prevents a second bridge process from opening the same serial port.

The default configuration is in `config.json`. On CPU, `small` + `int8` is the
default. To verify the serial connection before loading a Whisper model:

```powershell
python -m cardputer_bridge --model tiny --output-mode clipboard_only --debug
```

Run dependency-free unit tests with:

```powershell
python -m unittest discover -s tests -v
```

Audio files are deleted after transcription unless `keep_audio_files` is true.
