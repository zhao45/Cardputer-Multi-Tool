# Cardputer Multi-Tool MVP

依 [Cardputer Multi-Tool 完整規格](../docs/Cardputer_Multi_Tool_SPEC.md) 建立的第一個最小可行系統，目標板為
M5Stack Cardputer Original。它把三條主要流程放進同一個可擴充韌體：

- Voice TNT：按住 Space 錄音，以 16 kHz/16-bit mono PCM 分段送到 Windows，
  由 faster-whisper 辨識後貼到目前視窗。
- Macro Pad：使用 USB HID 與 LittleFS JSON 執行文字、按鍵、Hotkey、
  非阻塞 Sequence，內附 Codex 與 Windows 兩個 Profile。
- Bit Pirate：Hi-Z 優先的 GPIO、非阻塞 I²C Scanner 與 UART Terminal。

一般使用者請先閱讀 [繁體中文操作說明](docs/操作說明.md)。規格書描述完整目標；操作說明只列出目前 MVP 實際可用功能。

## 目前完成範圍

| 模組 | MVP 狀態 |
|---|---|
| 開機主選單、Settings、About | 已實作 |
| Voice 按住錄音、分段傳輸、WAV 重建 | 已實作 |
| faster-whisper、Clipboard + Ctrl+V、結果回傳 | 已實作 |
| USB HID JSON 巨集與 Profile 切換 | 已實作 |
| GPIO / I²C Scanner / UART / 自動 Hi-Z | 已實作 |
| Windows protocol/WAV/config 自動測試 | 7 項已通過 |
| PWM、IR、I²C Register Tool | 下一階段 |
| Wi-Fi Voice、Bluetooth HID、完整 Bit Pirate | 不在第一版 |

## 硬體與安全

- M5Stack Cardputer Original
- 具資料傳輸能力的 USB-C 線
- Windows 10/11 與 Python 3.11
- GPIO 僅使用 Grove G1/G2，邏輯電壓為 3.3 V

請勿把 5 V 訊號直接接到 Cardputer。I²C/UART 必須共地；進入與離開
Bit Pirate 工具時會回復 Hi-Z。詳見 [docs/pinout.md](docs/pinout.md)。

## 1. 建置 Cardputer 韌體

安裝 VS Code PlatformIO，或先安裝 PlatformIO Core：

```powershell
py -m pip install platformio
cd cardputer-multitool
pio run -e cardputer
pio run -e cardputer -t uploadfs
pio run -e cardputer -t upload
```

`uploadfs` 會上傳 `data/config.json` 與 `data/macros.json`。第一次燒錄請
依序執行 filesystem 與 firmware upload。若連接埠無法自動選擇：

```powershell
pio run -e cardputer -t upload --upload-port COM5
```

## 2. 安裝 Windows Bridge

```powershell
cd windows_bridge
py -3.11 -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install -e .
python -m cardputer_bridge
```

首次執行會下載 `faster-whisper` 的 `small` 模型。CPU 預設使用 `int8`；
可在 `windows_bridge/config.json` 調整 COM port、模型、語言與輸出模式。

```powershell
python -m cardputer_bridge --serial COM5 --model base --debug
```

## 3. 使用方式

### Voice TNT

1. 先啟動 Windows Bridge，再以 USB 連接 Cardputer。
2. 主選單選 `1 Voice TNT`。
3. 在 Windows 目標程式點選輸入位置。
4. 按住 Space 說話，放開後送出。
5. Bridge 辨識並以剪貼簿貼上；Cardputer 顯示結果。

Esc 取消錄音；非錄音狀態按 Esc 返回。音訊預設辨識後刪除。

### Macro Pad

主選單選 `2`，按畫面列出的鍵執行巨集，Tab 切換 Profile。巨集來源為
`data/macros.json`。支援 `key`、`hotkey`、`text`、`delay`、`sequence`、
`profile_switch`；單次 delay 上限 10 秒，Esc 可中止。

### Bit Pirate

主選單選 `3`：

- `1 GPIO`：P 切 G1/G2、M 切模式、H/L 控制輸出。
- `2 I2C`：ENTER 掃描 `0x08`–`0x77`，每個 UI tick 掃一個位址。
- `3 UART`：115200 8N1，直接輸入文字，ENTER 以 CRLF 送出。

任何子工具按 Esc 都會先停止 peripheral、釋放腳位並回到 Hi-Z。

## 設定與協定

- 全域設定：`data/config.json`
- 巨集：`data/macros.json`
- USB binary protocol：[docs/protocol.md](docs/protocol.md)
- 系統架構：[docs/architecture.md](docs/architecture.md)

## 測試

Windows Bridge 測試不需要 Whisper 或 serial 套件：

```powershell
cd windows_bridge
python -m unittest discover -s tests -v
python -m compileall -q cardputer_bridge
```

硬體驗收建議依序測試：主選單反覆切換、5 秒錄音、記事本貼上、兩組
Macro Profile、已知 I²C 裝置、UART loopback，最後確認離開工具後 G1/G2
均為輸入模式。

## 已知限制

- USB CDC + HID composite 必須使用 Arduino-ESP32 TinyUSB 設定。
- 韌體端最後約 40 ms 的錄音佇列可能在放開 Space 時被捨棄，以避免阻塞 UI。
- 中文不可由 HID 可靠逐字輸入，因此 Voice TNT 使用 Windows 剪貼簿。
- 原版 Cardputer 僅暴露 G1/G2，硬體工具不能同時使用。
- 目前沒有 Windows GUI、Wi-Fi、Bluetooth HID、PWM、IR 或完整 Bit Pirate。

## Roadmap

1. 實機校正麥克風增益與 USB composite 穩定性。
2. 加入 I²C Register Read/Write、PWM 與 NEC IR TX。
3. 加入韌體端 protocol/PinManager native tests。
4. 加入斷線重連、音訊尾端 drain 與長時間 soak test。

## 授權與來源

本專案採 MIT License。Bit Pirate 功能參考使用者提供的
[geo-tp/ESP32-Bit-Pirate](https://github.com/geo-tp/ESP32-Bit-Pirate)（MIT）之 Cardputer pin mapping 與安全模式
設計，MVP 模組為重新撰寫的精簡實作。完整聲明見
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
