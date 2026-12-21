# 系統架構

```text
M5 Cardputer Original / ADV
  App / screen state machine
    ConfigStore -> LittleFS config.json
    VoiceBridgeLauncher -> HID voicetnt: startup
    VoiceTnt -> fixed audio buffers -> VTNT packets -> USB CDC
    MacroPad -> LittleFS JSON actions -> USB HID keyboard
    BitPirateTools
      PinManager -> G1/G2 ownership + automatic Hi-Z
      GPIO       -> bit_pirate_gpio.cpp
      I2C        -> bit_pirate_i2c.cpp
      UART/HD    -> bit_pirate_uart.cpp
      wired      -> PWM / 1-Wire / 2-Wire / CAN
      wireless   -> passive Wi-Fi scan / BLE advertisement scan
      built-in   -> IR TX / audio+RGB diagnostics / read-only microSD
  LittleFS -> config.json + macros.json

Windows
  SerialPacketTransport -> PacketDecoder -> AudioReceiver -> WAV
                                             |
                                             v
                                      faster-whisper
                                             |
                                             v
                                  clipboard + Ctrl+V
                                             |
                                             v
                                  TRANSCRIPT to Cardputer
```

`App` 只負責頂層畫面與鍵盤事件。`ConfigStore` 管理 LittleFS 設定，
`VoiceBridgeLauncher` 封裝 Windows HID 啟動按鍵序列，`VoiceTnt` 管理錄音與協定狀態。
`BitPirateTools` 對外維持 `enter`、`leave`、`tick`、`back`、`draw` 介面；GPIO、I²C、
UART／半雙工 UART 已各自放在獨立編譯單元，工具狀態仍由共用控制器與 `PinManager`
協調。其餘工具沿用同一生命週期，後續可逐一拆成獨立編譯單元。

`PinManager` 是外接腳位的單一所有權邊界。G1/G2 可分配給一般硬體工具；IR、RGB、
microSD 腳位只能分配給對應的內建功能，其他系統 GPIO 永不開放。退出任何模式都會
先停止 UART、I²C、PWM、CAN、BLE、SD、音訊等資源，再讓外接腳位回到 Hi-Z。

UI loop 維持非阻塞：I²C 每次 tick 掃一個位址、Wi-Fi/BLE 使用非同步掃描、
GPIO pulse 使用中斷與 deadline、1-Wire ROM 每次只搜尋一筆、溫度轉換用 deadline
等待、CAN/UART/microSD 目錄每次只取有限資料。麥克風診斷分次取樣；Voice 錄音使用三個
固定 buffer，Macro sequence 也逐步執行，不把完整錄音或大型動態資料留在 RAM。

未納入的上游模式由目前安全邊界而非選單決定：通用韌體只開放兩款共同的 Grove
G1/G2。ADV 雖有額外 EXT bus，但目前不開放共用內建腳位，所以仍不足以安全提供
SPI、3-Wire、JTAG、logic analyzer 等模式；特定 RF/Ethernet/RFID 功能也依賴外接
晶片。Wi-Fi/BLE 僅做被動掃描。

Bit Pirate 選單採事件驅動重畫：只有按鍵、狀態或掃描資料改變時才刷新畫面，避免
週期性 `fillScreen()` 造成 LCD 閃爍。
