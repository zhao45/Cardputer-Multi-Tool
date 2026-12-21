# 開發、編譯與驗證

## 開發環境

- Python 3.11
- PlatformIO Core 6.1.19
- Cardputer Original 或 ADV（只有實機驗收需要）

在專案根目錄用 PowerShell 執行一次完整檢查：

```powershell
python -m pip install "platformio==6.1.19"
.\tools\verify.ps1
```

流程會建置 `cardputer` 韌體與 LittleFS 映像，再執行 Windows Bridge 單元測試及 Python 編譯檢查。
只要檢查 Bridge 時，可加 `-SkipFirmware`。CI 的 `Firmware and bridge checks` 工作執行相同四項檢查；
網頁發布工作也會建置韌體與 LittleFS，並封裝安裝映像。

手動執行單項檢查：

```powershell
platformio run -d cardputer-multitool -e cardputer
platformio run -d cardputer-multitool -e cardputer -t buildfs
python -m unittest discover -s cardputer-multitool/windows_bridge/tests -v
python -m compileall -q cardputer-multitool/windows_bridge/cardputer_bridge
```

如果 PowerShell 找不到 `pio`，可使用 PlatformIO Python 入口：

```powershell
python -m platformio run -d cardputer-multitool -e cardputer
```

## 模組修改導覽

- `src/app.*`：頂層畫面狀態、鍵盤事件與功能進入／離開。
- `src/config_store.*`：LittleFS `config.json` 讀寫及預設值回退。
- `src/voice_bridge_launcher.*`：透過 HID 啟動 Windows `voicetnt:` 協定。
- `src/voice_tnt.*`、`src/protocol.*`：韌體錄音狀態機與 USB 封包傳輸。
- `src/bit_pirate_gpio.cpp`、`src/bit_pirate_i2c.cpp`、`src/bit_pirate_uart.cpp`：GPIO、I²C、UART／半雙工 UART 的控制與畫面實作。
- `src/bit_pirate.*`、`src/bit_pirate_wired.cpp`、`src/bit_pirate_wireless.cpp`、`src/bit_pirate_builtin.cpp`：共用選單、腳位資源管理及其他工具。
- `windows_bridge/cardputer_bridge/`：Windows 端傳輸、音訊、辨識、輸出與設定元件。

Bit Pirate 工具目前共用 `BitPirateTools` 介面及 `PinManager` 腳位所有權；新增工具需在離開流程中停止 peripheral 並釋放其 owner，確保 G1/G2 回到 Hi-Z。功能拆分採逐步方式，後續工具可沿用上述每工具一個 `.cpp` 的邊界。
