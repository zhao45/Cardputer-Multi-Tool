# 系統架構

```text
M5 Cardputer
  App / screen state machine
    VoiceTnt -> fixed audio buffers -> VTNT packets -> USB CDC
    MacroPad -> LittleFS JSON actions -> USB HID keyboard
    BitPirateTools
      PinManager -> G1/G2 ownership + automatic Hi-Z
      wired      -> GPIO / I2C / UART / HDUART / PWM / 1-Wire / 2-Wire / CAN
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

`App` 只負責頂層畫面與鍵盤事件，`BitPirateTools` 對外維持 `enter`、`leave`、
`tick`、`back`、`draw` 這組介面。各協定的狀態、資源取得、非阻塞輪詢與清理由
模組內部處理，避免頂層知道每個 peripheral 的生命週期。

`PinManager` 是外接腳位的單一所有權邊界。G1/G2 可分配給一般硬體工具；IR、RGB、
microSD 腳位只能分配給對應的內建功能，其他系統 GPIO 永不開放。退出任何模式都會
先停止 UART、I²C、PWM、CAN、BLE、SD、音訊等資源，再讓外接腳位回到 Hi-Z。

UI loop 維持非阻塞：I²C 每次 tick 掃一個位址、Wi-Fi/BLE 使用非同步掃描、
1-Wire 溫度轉換用 deadline 等待、CAN/UART 每次只取有限資料。麥克風錄音使用三個
固定 buffer，Macro sequence 也逐步執行，不把完整錄音或大型動態資料留在 RAM。

未納入的上游模式由硬體邊界而非選單決定：Cardputer Original 對外只有兩個 GPIO，
不足以安全提供 SPI、3-Wire、JTAG、logic analyzer 等模式；特定 RF/Ethernet/RFID
功能又依賴原機沒有的外接晶片。Wi-Fi/BLE 僅做被動掃描。
