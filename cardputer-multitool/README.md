# Cardputer Multi-Tool

[![Build firmware and deploy web installer](https://github.com/zhao45/Cardputer-Multi-Tool/actions/workflows/web-installer.yml/badge.svg)](https://github.com/zhao45/Cardputer-Multi-Tool/actions/workflows/web-installer.yml)
[![Firmware and bridge checks](https://github.com/zhao45/Cardputer-Multi-Tool/actions/workflows/quality.yml/badge.svg)](https://github.com/zhao45/Cardputer-Multi-Tool/actions/workflows/quality.yml)

這是支援 M5Stack Cardputer Original 與 Cardputer ADV 的多功能韌體。目前實機
開發與驗證裝置為 **Cardputer ADV**，包含三條主要流程：

- **Voice TNT**：按住 Space 錄音，以 16 kHz/16-bit mono PCM 分段送到 Windows，
  由 faster-whisper 辨識後貼到目前視窗。
- **Macro Pad**：使用 USB HID 與 LittleFS JSON 執行文字、按鍵、Hotkey、
  非阻塞 Sequence，內附 Codex 與 Windows Profile。
- **Bit Pirate Tools**：整合兩款 Cardputer 目前可安全共用的有線工具、內建硬體診斷，
  以及被動 Wi-Fi/BLE 掃描；所有外接 GPIO 模式共用集中式資源管理與自動 Hi-Z。

一般使用者請先閱讀 [繁體中文操作說明](docs/操作說明.md)。原始需求與設計決策見
[Cardputer Multi-Tool 完整規格](../docs/Cardputer_Multi_Tool_SPEC.md)。

文件入口：[文件索引](docs/README.md)｜[開發、編譯與驗證](docs/development.md)｜[系統架構](docs/architecture.md)。

## 目前完成範圍

| 模組 | 狀態 |
|---|---|
| 開機主選單、互動式 Settings（亮度/錄音/I²C/UART/巨集來源）、動態板型 About | 已實作 |
| Voice 錄音（含尾音排空與逾時保護）、USB 自動重連、faster-whisper、剪貼簿還原與語音指令 | 已實作 |
| USB HID JSON 巨集、Profile 記憶、microSD 外部 `macros.json` 熱重載 | 已實作 |
| GPIO：輸入、上下拉、輸出、ADC、頻率/佔空比/脈寬量測 | 已實作 |
| I²C：Scanner（含常見晶片提示與快速切換）、Register Read/Write；被動 2-Wire monitor | 已實作 |
| UART 與 Half-duplex UART（ASCII/HEX 雙模式、G1 Auto-baud）、PWM/Servo、1-Wire | 已實作 |
| 內建 IR TX（手動 HEX + microSD `.ir` 遙控檔載入）、麥克風/喇叭/RGB、microSD 檢視 | 已實作 |
| 被動 Wi-Fi 與 BLE 掃描 | 已實作 |
| CAN/TWAI（需外接 3.3 V CAN 收發器） | 已實作 |
| Windows Bridge 測試 + 主機端 C++ 腳位與協定契約自動測試 | 已實作 |
| Wi-Fi Voice、Bluetooth HID、Windows 系統匣 GUI | 尚未實作 |

上述 Bit Pirate 工具已通過自動建置並燒錄到 Cardputer ADV；選單、USB、Voice TNT
與無外設功能可在本機逐項驗證。I²C、UART、CAN 等電氣接線與協定相容性仍需使用
對應外設驗收。詳細狀態以
[驗證紀錄](docs/verification.md) 為準。

## 硬體與安全

- M5Stack Cardputer ADV（目前實機驗證裝置）或 Cardputer Original
- 具資料傳輸能力的 USB-C 線
- Windows 10/11 與 Python 3.11（只有 Voice TNT 需要）
- 外接工具只使用 Grove G1/G2，邏輯電壓為 3.3 V

請勿把 5 V 訊號直接接到 Cardputer。I²C、UART、1-Wire、CAN 都必須共地；
CAN 必須使用外接 3.3 V 相容收發器，不能把 CANH/CANL 直接接到 G1/G2。
詳見 [docs/pinout.md](docs/pinout.md)。

## 建置 Cardputer 韌體

一般使用者可直接開啟
[Cardputer Multi-Tool 網頁一鍵燒錄器](https://zhao45.github.io/Cardputer-Multi-Tool/)，
使用 Windows 桌面版 Edge 或 Chrome 安裝。網頁提供的完整合併映像包含主程式、
分割區與 LittleFS 預設設定；全新安裝會清除裝置內原有韌體、設定與巨集。

需要修改程式或手動燒錄時，請依[開發流程](docs/development.md)執行固定檢查。單獨編譯韌體：

安裝 VS Code PlatformIO，或先安裝 PlatformIO Core：

```powershell
py -m pip install platformio
cd cardputer-multitool
pio run -e cardputer
pio run -e cardputer -t uploadfs
pio run -e cardputer -t upload
```

若已由 VS Code 安裝 PlatformIO，但 PowerShell 顯示找不到 `pio`，可把上述指令的
`pio` 換成 `& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"`。

`uploadfs` 會上傳 `data/config.json` 與 `data/macros.json`。第一次燒錄或 JSON
有修改時才需要上傳 filesystem。若連接埠無法自動選擇：

```powershell
pio run -e cardputer -t upload --upload-port COM5
```

請將範例中的 `COM5` 換成當下偵測到的 Cardputer 連接埠，不要沿用舊編號，
也不要誤選其他 USB 序列裝置。

## 安裝 Windows Bridge

```powershell
cd windows_bridge
py -3.11 -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install -e .
python -m cardputer_bridge
```

首次執行會下載 faster-whisper 的 `small` 模型。之後可直接雙擊專案根目錄的
`Start Voice TNT.cmd`；完整步驟見 [操作說明](docs/操作說明.md)。

## 操作摘要

### Voice TNT

先啟動 Windows Bridge（支援未插線等待與拔插自動重連），在主選單選 `1 Voice TNT`。按住 Space 說話，放開後排空尾音並送出；辨識文字會貼到目前視窗並自動還原原本的剪貼簿內容，單獨說出「換行」、「復原」、「全選」等語音指令則會直接執行對應快捷鍵。

### Macro Pad

主選單選 `2 Macro Pad`，按畫面列出的鍵執行巨集，`Tab` 切換並記憶 Profile，`Fn+R`（或 `Fn+5`）可免重開機重新載入巨集檔。預設優先讀取 microSD 的 `/macros.json`（畫面右上角顯示 `[SD]`，讀取後立即釋放 SD 腳位回 Hi-Z），無卡或無檔時自動回退至內建 LittleFS（顯示 `[FS]`）。支援 `key`、`hotkey`、`text`、`delay`、`sequence`、`profile_switch`。

### Bit Pirate Tools

主選單選 `3 Bit Pirate`。選單右上角會顯示目前頁碼。按住 `Fn` 再按方向鍵上／下
選擇，並以 `Fn + Enter` 開啟；也可直接按畫面左側的 `1`–`9`、`A`–`E`。
`Tab` 切換選單頁面。選單只在內容改變時重畫，避免 LCD 持續閃爍。

| 鍵 | 工具 |
|---|---|
| `1` | GPIO / DIO（含頻率、佔空比與脈寬量測） |
| `2` | I²C Scanner（含晶片辨識）與 Register Read/Write |
| `3` | UART Terminal（ASCII / HEX + Auto-baud） |
| `4` | Half-duplex UART（ASCII / HEX + Auto-baud） |
| `5` | PWM / Servo |
| `6` | 內建 Infrared TX（手動 HEX + microSD `.ir` 檔） |
| `7` | 1-Wire 掃描與 DS18x20 溫度 |
| `8` | 被動 Wi-Fi 掃描 |
| `9` | 被動 BLE 廣播掃描 |
| `A` | 內建麥克風、喇叭與 RGB LED 診斷 |
| `B` | microSD 容量與根目錄檢視 |
| `C` | CAN/TWAI 接收與測試訊框 |
| `D` | 被動 2-Wire clock/data monitor |
| `E` | G1/G2 與內建硬體腳位資訊 |

任何子工具按 Esc/Del 都會先停止 peripheral、釋放資源並讓外接腳位回到 Hi-Z。

## 設定、架構與測試

- 全域設定：`data/config.json`
- 巨集：`data/macros.json`
- USB binary protocol：[docs/protocol.md](docs/protocol.md)
- 腳位與接線：[docs/pinout.md](docs/pinout.md)
- 系統架構：[docs/architecture.md](docs/architecture.md)
- 驗證紀錄：[docs/verification.md](docs/verification.md)
- 上游逐項對照：[docs/upstream-feature-matrix.md](docs/upstream-feature-matrix.md)

Windows Bridge 測試：

```powershell
cd windows_bridge
python -m unittest discover -s tests -v
python -m compileall -q cardputer_bridge
```

## 未納入的上游功能

這不是將 ESP32 Bit Pirate 原始碼整包搬入。目前通用安全層只開放 Original 與 ADV
共同的 Grove G1/G2；ADV 雖另有 14-pin EXT，但包含與內建硬體共用的腳位，尚未納入
一般工具。因此需要三個以上獨占 GPIO 的 SPI、3-Wire、JTAG、多通道邏輯分析等模式
目前不提供。
CC1101、NRF24、RFID、LoRa、Ethernet、FM、CELL、Expander 等功能還需要原機沒有的外接模組，也未放入
通用韌體。Wi-Fi/BLE 目前只做被動掃描，不提供干擾、欺騙或未授權測試功能。

USB HID 已由 Macro Pad 使用；為避免破壞目前 USB CDC + HID 複合裝置，未加入會動態
改變 USB descriptor 的 flash programmer、mass-storage 或其他 USB adapter 模式。

## 授權與來源

本專案採 MIT License。Bit Pirate 功能參考
[geo-tp/ESP32-Bit-Pirate](https://github.com/geo-tp/ESP32-Bit-Pirate) 的功能分類、
Cardputer 腳位映射與安全模式設計，本專案的模組為重新撰寫。完整聲明見
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
