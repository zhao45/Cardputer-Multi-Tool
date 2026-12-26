# ESP32 Bit Pirate 功能對照

基準為 [geo-tp/ESP32-Bit-Pirate](https://github.com/geo-tp/ESP32-Bit-Pirate) 公開的
mode 清單。這份表區分「本專案已有可操作核心功能」與「完整複製上游所有命令」；
兩者不能混為一談。

目前通用安全層只開放 Cardputer Original／ADV 共同的 Grove G1/G2。ADV 的 EXT bus
仍保留給日後獨立做腳位衝突與電氣驗證後再擴充。

| 上游 mode | 本專案 0.2.2 | 說明 |
|---|---|---|
| HiZ | 已實作 | 進出所有外接工具會釋放 G1/G2 並回復輸入 |
| I2C | 核心功能 | 100/400 kHz Scan（含常見晶片型號提示與快速跳轉）、1/2/4/8-byte Register Read、1-byte Register Write；未做自訂腳位、glitch/slave/完整 EEPROM shell |
| SPI | 暫不提供 | 一般 SPI 至少需要 SCK/MOSI/MISO，通常還需要 CS；目前安全層只有 G1/G2，ADV EXT bus 尚未開放 |
| UART | 核心功能 | RX/TX、常見 baud、G1 Auto-baud 自動測速、8N1、ASCII 文字與 HEX 原始位元組收發；未做完整 AT command shell |
| Half-Duplex UART | 核心功能 | G1 單線收發（支援 ASCII/HEX 與 Auto-baud），RX 時保持 Hi-Z、送出時暫時切 TX；未做外接 RS-485 direction pin |
| 1WIRE | 核心功能 | ROM scan、DS18S20/DS1822/DS18B20 溫度；未做完整 iButton/EEPROM shell |
| 2WIRE | 安全核心功能 | 被動 clock/data edge monitor，最近 32 bits；未驅動匯流排、未做 smartcard 自動解碼 |
| 3WIRE | 不適用 | 需要 clock/data/chip-select 三個訊號，超過 G1/G2 |
| DIO | 已實作 | Input、Pull-up、Pull-down、Output、即時電位偵測、ADC、頻率（Hz）／佔空比（%）／脈寬（us）量測、PWM/Servo |
| Infrared | 發射核心功能 | 內建 IR LED，支援手動送 NEC/Sony/Samsung/RC5/RC6 及從 microSD 載入 Flipper `.ir` 檔（含 Parsed 與 Raw 脈波）；無內建 IR RX，不能 record/learn |
| USB | 已整合於其他模組 | Voice TNT 使用 USB CDC、Macro Pad 使用 USB HID；未做 flashrom/storage/USB-UART mode，以免破壞既有 composite descriptor |
| Bluetooth | 被動掃描 | BLE advertisement scan；依先前決定不加入 BLE HID，亦不做 spoofing/sniffing |
| Wi-Fi | 被動掃描 | 2.4 GHz AP scan；不做 deauth 或未授權網路探測，Voice 仍走 USB |
| JTAG / SWD | 不適用 | 訊號數超過兩個外接 GPIO |
| LED | 基本診斷 | 內建 RGB 的關、紅、綠、藍、白測試 |
| I2S | 基本診斷 | 內建麥克風 peak 與喇叭 880 Hz 測試，不開放外接 I2S pins |
| CAN / TWAI | 核心功能 | Listen-only/Normal、五種 bit rate、接收及 opt-in 測試 frame；必須外接 3.3 V transceiver |
| Ethernet | 暫不提供 | 常見 W5500 需要 SPI 與額外 GPIO；目前安全層腳位不足且未驗證 ADV EXT bus |
| SUBGHZ | 不適用 | 原機沒有 CC1101 等 radio，常見模組也需要 SPI |
| RFID | 未納入 | 原機沒有 PN532；雖可另購 I²C 模組，但讀寫/複製屬特定硬體工作流程，不放入通用韌體 |
| RF24 | 不適用 | 原機沒有 NRF24，模組需要 SPI 與控制腳 |
| FM | 未納入 | 原機沒有 FM 收發晶片，且發射受地區法規限制 |
| CELL | 未納入 | 原機沒有 cellular modem/SIM 介面；通話、簡訊與 SIM 操作不是通用內建能力 |
| EXPANDER | 不適用 | 需要上游專用擴充硬體，本專案不假設其存在 |
| Pin Information | 已實作 | 本機顯示 G1/G2、內建 IR/RGB/microSD 腳位與 3.3 V 安全提醒 |

上游的 Web CLI、完整 Serial CLI、Bus Pirate bytecode/Python scripting、檔案匯入匯出、
Pirate assistant，以及每種 EEPROM/flash 的專用 shell 也不是 0.2.2 的範圍。本專案保留
Cardputer 本機選單與專用畫面，優先提供不會讓 G1/G2 衝突的日常核心工具。
