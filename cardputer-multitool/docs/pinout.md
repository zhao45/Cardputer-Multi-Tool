# Cardputer Original／ADV 腳位與安全限制

目前韌體同時支援 Cardputer Original 與 Cardputer ADV，並只把兩款共同的 Grove
G1/G2 開放給一般 Bit Pirate 工具。`PinManager` 會讓所有外接工具獨占所需腳位；
切換或離開子工具時會停止 peripheral、清除 pull、改回 `INPUT` 並釋放資源。

Cardputer ADV 另有 EXT 2.54-14P expansion bus，但部分訊號與鍵盤、音訊或 microSD
等內建硬體共用；目前版本不把 EXT 腳位開放成一般 GPIO，以免衝突。下表只列目前
韌體實際會操作的安全範圍。

## Grove 外接腳位

| Grove | GPIO | 可用模式 |
|---|---:|---|
| G1 | 1 | GPIO、I²C SDA、UART RX、Half-duplex RX/TX、PWM/Servo、1-Wire、CAN RXD、2-Wire DATA |
| G2 | 2 | GPIO、I²C SCL、UART TX、PWM/Servo、CAN TXD、2-Wire CLOCK |

同一時間只能啟用一個使用 G1/G2 的 Bit Pirate 子工具。

## 專用內建腳位

| 硬體 | GPIO | 用途與限制 |
|---|---:|---|
| microSD CS | 12 | 只由 SD 檢視工具使用 |
| microSD MOSI | 14 | 只由 SD 檢視工具使用 |
| RGB LED data | 21 | 只由內建診斷工具使用；ADV 的 LED 電源控制由官方 board support 處理 |
| microSD MISO | 39 | 只由 SD 檢視工具使用 |
| microSD SCK | 40 | 只由 SD 檢視工具使用 |
| Infrared TX | 44 | 只由 IR TX 工具使用 |

其他 Cardputer 內部 GPIO 與 ADV EXT bus 目前不對 Bit Pirate 通用工具開放。這是
SPI、3-Wire、JTAG、邏輯分析等多腳位模式尚未納入的主要原因。

## 接線範例

| 模式 | G1 | G2 | 其他 |
|---|---|---|---|
| I²C | SDA | SCL | 共地，確認適當上拉 |
| UART | 目標 TX | 目標 RX | 共地，3.3 V TTL，TX/RX 交叉 |
| Half-duplex | 單線 RX/TX | 不使用 | RX 時為 Hi-Z，送出時才暫時驅動；共地，不等於 RS-485 |
| 1-Wire | DATA | 不使用 | DATA 用 4.7 kΩ 上拉到 3.3 V |
| CAN/TWAI | transceiver RXD | transceiver TXD | 必須外接 3.3 V transceiver、共地、正確終端 |
| Passive 2-Wire | DATA | CLOCK | 共地；兩腳皆為輸入，目標提供 pull-up |

## 電氣警告

- Cardputer GPIO 是 3.3 V 邏輯，禁止直接接入 5 V。
- 先接 GND，再接資料線；操作前確認目標電壓及腳位方向。
- GPIO Output、PWM、Servo 與 CAN Normal mode 都會主動輸出訊號。
- Servo、馬達、繼電器等負載不可直接由 GPIO 供電。
- RS-232、RS-485、CANH/CANL 都不能直接接到 G1/G2，必須使用對應收發器。
- CAN 預設 Listen-only；只有已獲授權並確認 bus speed 時才使用 Normal mode。
