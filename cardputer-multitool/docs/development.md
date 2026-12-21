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

流程會建置 `cardputer` 韌體與 LittleFS 映像，再執行 Windows Bridge 測試、韌體設定／協定契約測試及 Python 編譯檢查。
只要檢查 Bridge 時，可加 `-SkipFirmware`。CI 的 `Firmware and bridge checks` 工作執行相同四項檢查；
網頁發布工作也會建置韌體與 LittleFS，並封裝安裝映像。

手動執行單項檢查：

```powershell
platformio run -d cardputer-multitool -e cardputer
platformio run -d cardputer-multitool -e cardputer -t buildfs
python -m unittest discover -s cardputer-multitool/windows_bridge/tests -v
python -m compileall -q cardputer-multitool/windows_bridge/cardputer_bridge
python -m unittest discover -s tools/tests -v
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
- `src/bit_pirate_common.h`、`src/pin_manager.cpp`：輸入事件、G1/G2 所有權與 Hi-Z 釋放。
- `src/gpio_tool.*`、`src/i2c_tool.*`、`src/uart_tool.*` 及對應 `bit_pirate_*.cpp`：GPIO、I²C、UART／半雙工 UART 的狀態與生命週期。
- `src/bit_pirate.*`、`src/bit_pirate_wired.cpp`、`src/bit_pirate_wireless.cpp`、`src/bit_pirate_builtin.cpp`：共用選單、腳位資源管理及其他工具。
- `windows_bridge/cardputer_bridge/`：Windows 端傳輸、音訊、辨識、輸出與設定元件。

GPIO、I²C、UART／半雙工 UART 已是獨立類別，各自持有操作狀態，並以 `enter`、`tick`／`poll`、`drawBody`、`leave` 管理生命週期。它們共用 `BitPirateToolHost` 更新狀態列與畫面，並向 `PinManager` 租用 G1/G2；新增工具也應在 `leave` 停止 peripheral、釋放 owner，讓腳位回到 Hi-Z。其他 Bit Pirate 工具仍在 `BitPirateTools` 內，後續逐一採此邊界拆分。

## 驗收與發佈

外設操作需依[實機驗證表](hardware-validation.md)逐項記錄。主機測試與韌體建置不能替代接線驗收；版本候選需完成設定保存、Voice TNT、Macro Pad、GPIO、I²C、UART 及退出後 Hi-Z 項目。

網頁燒錄器只會由 `vMAJOR.MINOR.PATCH` 標籤發布。準備版本時，更新 `include/version.h` 與 `web-installer/manifest.json` 的同一個版本值，完成本機檢查與實機驗收後建立並推送標籤：

```powershell
git tag -a v0.2.2 -m "Release v0.2.2"
git push origin v0.2.2
```

標籤工作流程會先比對標籤、韌體版本與 manifest，再重新建置韌體／LittleFS 並執行 Bridge 與韌體契約測試；全部通過才部署 GitHub Pages。失敗時不會發布網頁燒錄器映像。
