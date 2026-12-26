# 開發、編譯與驗證

## 開發環境

- Python 3.11（或相容的 3.11+ 環境）
- PlatformIO Core 6.1.19
- 主機端 C++17 編譯器（`g++` 或 `clang++`，供主機端 C++ 單元測試使用）
- Cardputer Original 或 ADV（只有實機驗收需要）

在專案根目錄用 PowerShell 執行一次完整檢查：

```powershell
python -m pip install "platformio==6.1.19"
.\tools\verify.ps1
```

流程會建置 `cardputer` 韌體與 LittleFS 映像，再執行 Windows Bridge 測試、Python 編譯檢查、韌體設定／協定／版號契約測試，以及主機端編譯的 `PinManager` 與 `VoiceProtocol` C++ smoke tests。
只要檢查 Bridge 與契約測試時，可加 `-SkipFirmware`。CI 的 `Firmware and bridge checks` 工作執行相同檢查；網頁發布工作也會建置韌體與 LittleFS，並封裝安裝映像。

手動執行單項檢查：

```powershell
platformio run -d cardputer-multitool -e cardputer
platformio run -d cardputer-multitool -e cardputer -t buildfs
Push-Location cardputer-multitool/windows_bridge; python -m unittest discover -s tests -v; Pop-Location
python -m compileall -q cardputer-multitool/windows_bridge/cardputer_bridge
python -m unittest discover -s tools/tests -v
```

如果 PowerShell 找不到 `pio`，可使用 PlatformIO Python 入口：

```powershell
python -m platformio run -d cardputer-multitool -e cardputer
```

## 模組修改導覽

- `src/app.*`：頂層畫面狀態、鍵盤事件正規化、互動式 Settings、動態板型 About 與功能進入／離開。
- `src/config_store.*`：LittleFS `config.json` 完整參數讀寫及預設值回退。
- `src/voice_bridge_launcher.*`：透過 HID 啟動 Windows `voicetnt:` 協定。
- `src/voice_tnt.*`、`src/protocol.*`：韌體錄音狀態機（含尾音佇列排空、等待逾時與連線過期偵測）與 USB 封包傳輸。
- `src/macro_pad.*`：microSD 短暫掛載讀取／LittleFS 回退、Profile 記憶與非阻塞 HID 巨集執行。
- `src/bit_pirate_common.h`、`src/pin_manager.cpp`：輸入事件、G1/G2 與內建專用腳位所有權及自動 Hi-Z 釋放。
- `src/gpio_tool.h`、`src/i2c_tool.h`、`src/uart_tool.h`、`src/wired_tools.h`、`src/wireless_tools.h`、`src/builtin_tools.h` 及對應 `bit_pirate_*.cpp`：全部 14 個 Bit Pirate 子工具的獨立狀態類別與生命週期。
- `src/bit_pirate.*`、`src/bit_pirate_tool_host.h`：Bit Pirate 分頁選單路由、共用狀態列與退出雙重 Hi-Z 清理。
- `windows_bridge/cardputer_bridge/`：Windows 端自動重連序列傳輸、WAV 重建、faster-whisper 辨識、語音指令解析（`voice_commands.py`）、剪貼簿備份還原輸出（`text_output.py`）與設定元件。

新增或修改 Bit Pirate 工具時，請建立或擴充獨立工具類別，實作 `enter`、`tick`、`poll`（選用）、`drawBody`、`leave`，透過 `PinManager` 租用腳位，並在 `leave` 停止硬體 peripheral 與釋放 `PinOwner` 讓腳位回到 Hi-Z。

## 驗收與發佈

外設操作需依[實機驗證表](hardware-validation.md)逐項記錄。主機測試與韌體建置不能替代接線驗收；版本候選需完成設定保存、Voice TNT、Macro Pad、GPIO、I²C、UART 及退出後 Hi-Z 項目。

網頁燒錄器只會由 `vMAJOR.MINOR.PATCH` 標籤發布。準備新版本時，請將以下四處同步更新為同一個版本值（`tools/check_release_version.py` 與 `tools/tests/test_firmware_contract.py` 會自動檢查一致性）：

1. `cardputer-multitool/include/version.h`（`CARDPUTER_MULTITOOL_VERSION`）
2. `web-installer/manifest.json`（`"version"`）
3. `web-installer/index.html`（`#firmware-version` 預設顯示文字；網頁載入時亦會自動讀取 `manifest.json`）
4. `cardputer-multitool/windows_bridge/cardputer_bridge/__init__.py`（`__version__`）

完成本機檢查與實機驗收後建立並推送標籤：

```powershell
git tag -a v0.2.2 -m "Release v0.2.2"
git push origin v0.2.2
```

標籤工作流程會先比對標籤與上述版本設定，再重新建置韌體／LittleFS 並執行 Bridge、契約與 C++ 主機測試；全部通過才部署 GitHub Pages。失敗時不會發布網頁燒錄器映像。
