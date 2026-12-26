# 系統架構

```text
M5 Cardputer Original / ADV
  App / screen state machine + unified Fn/key navigation
    ConfigStore -> LittleFS config.json (display, voice, macro, bus defaults)
    VoiceBridgeLauncher -> HID voicetnt: startup
    VoiceTnt -> 3-slot PCM capture + tail drain + timeout -> VTNT packets -> USB CDC
    MacroPad -> microSD (transient mount -> Hi-Z) or LittleFS JSON -> USB HID keyboard
    BitPirateTools (menu router + BitPirateToolHost)
      PinManager    -> G1/G2 & dedicated built-in pin ownership + automatic Hi-Z
      GpioTool      -> gpio_tool.h / bit_pirate_gpio.cpp (DIO, ADC, freq/duty/pulse)
      I2cTool       -> i2c_tool.h / bit_pirate_i2c.cpp (scan + chip hints + R/W)
      UartTool      -> uart_tool.h / bit_pirate_uart.cpp (ASCII/HEX + G1 auto-baud)
      Wired tools   -> wired_tools.h / bit_pirate_wired.cpp (PWM, 1-Wire, 2-Wire, CAN)
      Wireless      -> wireless_tools.h / bit_pirate_wireless.cpp (passive Wi-Fi & BLE)
      Built-in      -> builtin_tools.h / bit_pirate_builtin.cpp (IR TX + SD .ir, Audio/RGB, SD, PinInfo)
      Parsers       -> bit_pirate_parsers.* (host-tested HEX, auto-baud, I2C hints, Flipper .ir)
  LittleFS -> config.json + macros.json

Windows
  SerialPacketTransport (auto-discovery + hot-plug reconnect)
    -> PacketDecoder -> AudioReceiver -> WAV
                                          |
                                          v
                                   faster-whisper
                                          |
                         +----------------+----------------+
                         | (exact voice command)           | (dictation text)
                         v                                 v
               VoiceCommand key steps        clipboard backup -> Ctrl+V -> restore
                         |                                 |
                         +----------------+----------------+
                                          v
                                TRANSCRIPT to Cardputer
```

`App` 只負責頂層畫面路由、設定頁操作與鍵盤事件正規化（包含補強 `M5Cardputer` 按住 `Fn` 時對 `Enter`、`Tab` 與 `Fn+R` 熱重載組合鍵的處理）。`ConfigStore` 管理 LittleFS `/config.json` 的亮度、錄音秒數、I²C 速率、UART Baud、巨集來源偏好與上次使用的巨集 Profile，並在離開畫面時批次寫回以減少 Flash 磨損。

`MacroPad` 若啟用 `SD -> LittleFS`，會在載入或按 `Fn+R` 重載時短暫掛載 microSD 讀取 `/macros.json`（或 `/cardputer-multitool/macros.json`），解析完成後立即關閉檔案、`SD.end()`、`SPI.end()` 並將四根 SD 腳位設回 `INPUT`（Hi-Z），不長期佔用 SPI 匯流排。

`BitPirateTools` 對外維持 `enter`、`leave`、`tick`、`back`、`draw` 介面；底下全部 14 種工具皆封裝為獨立狀態類別（`GpioTool`、`I2cTool`、`UartTool`、`PwmTool`、`OneWireTool`、`TwoWireTool`、`CanTool`、`WifiScanTool`、`BleScanTool`、`InfraredTool`、`AudioLedTool`、`StorageTool`、`PinInfoTool`），透過 `BitPirateToolHost` 更新狀態列與畫面，並統一由 `PinManager` 管理腳位租用與退出時的雙重 Hi-Z 釋放。

`VoiceTnt` 錄音使用三個固定 PCM buffer，放開空白鍵時會等待最多 60 ms 將佇列中最後 1–2 個已完成取樣的 chunk 排空送出，避免尾音截斷；等待辨識結果時具備逾時保護，並根據心跳封包即時反映 USB Bridge 連線或斷線狀態。Windows Bridge 則支援啟動前等待裝置與拔插自動重連、貼上後自動還原剪貼簿，以及精確匹配的單句語音快捷鍵指令。
