# Cardputer Multi-Tool 專案規格書

## 1. 專案名稱

**Cardputer Multi-Tool**

一套運行於 **M5Stack Cardputer** 的多功能工具程式，整合以下三種模式：

1. **Voice TNT**：按鍵錄音，將語音傳送到 Windows 進行語音辨識，再自動輸入至目前作用中的軟體。
2. **Macro Pad**：將 Cardputer 作為 USB/Bluetooth 巨集鍵盤，執行快捷鍵、文字輸入與多步驟巨集。
3. **Bit Pirate Tools**：提供 UART、I²C、GPIO、PWM、紅外線等嵌入式硬體測試功能。

本文件可直接交給程式開發 Agent 作為實作規格。

---

# 2. 專案目標

將 M5Stack Cardputer 打造成一台可攜式多功能控制器，兼具：

- Windows 語音輸入裝置
- Office 與一般 Windows 軟體的語音文字輸入工具
- Codex、VS Code、Terminal、瀏覽器等工具的巨集鍵盤
- UART、I²C、GPIO 等基礎嵌入式硬體除錯工具
- Cardputer 本機圖形化選單與設定介面

第一版重點不是一次完成所有 Bit Pirate 功能，而是建立一個可持續擴充的穩定架構，確保三種模式能在同一套韌體中切換。

---

# 3. 目標硬體

## 3.1 必要硬體

- M5Stack Cardputer
- USB-C 傳輸線
- Windows 10 或 Windows 11 電腦
- Cardputer 內建：
  - ESP32-S3
  - LCD 螢幕
  - 實體鍵盤
  - 麥克風
  - 喇叭
  - Wi-Fi
  - Bluetooth
  - 紅外線發射器
  - microSD 卡槽
  - Grove 連接埠
  - 內建電池

## 3.2 預設硬體版本

原始 MVP 規格預設使用：

- **M5Stack Cardputer 原版**
- 暫時不依賴額外 GPIO 擴充板
- microSD 為選用，但巨集設定檔功能應預留支援

目前實際開發與驗證裝置已確認為 **Cardputer ADV**。實作透過 M5Cardputer/M5Unified
board detection 支援 Original 與 ADV；一般 Bit Pirate 工具只開放兩款共同的 Grove
G1/G2。ADV 的 EXT 2.54-14P bus 暫未作為通用 GPIO，避免與內建硬體共用腳位衝突。

---

# 4. 開發環境

## 4.1 Cardputer 韌體

建議使用：

- PlatformIO
- Arduino Framework
- ESP32-S3
- M5Cardputer 或 M5Unified 函式庫
- C++17
- LittleFS 作為內建設定儲存
- microSD 作為外部設定檔儲存
- ArduinoJson 處理 JSON 設定
- TinyUSB 或 ESP32 USB HID
- Wi-Fi 與 WebSocket 或 HTTP
- I2S 麥克風錄音

## 4.2 Windows Bridge

建議使用：

- Python 3.11 或更新版本
- FastAPI 或 Flask
- WebSocket 或 USB Serial 通訊
- faster-whisper 或 Windows Speech Recognition
- pyserial
- keyboard 或 pynput
- pyperclip
- pywin32
- soundfile
- numpy

Windows Bridge 第一版應能以 Python 執行，後續再考慮打包成 `.exe`。

---

# 5. 整體系統架構

系統分成兩部分。

## 5.1 Cardputer 端

Cardputer 負責：

- 顯示主選單
- 讀取鍵盤輸入
- 麥克風錄音
- 音訊暫存
- 將音訊送至 Windows
- 顯示語音辨識與連線狀態
- 模擬 USB HID 鍵盤
- 執行巨集
- 執行 I²C、UART、GPIO、PWM、IR 工具
- 儲存使用者設定
- 處理錯誤與返回主選單

## 5.2 Windows 端

Windows Bridge 負責：

- 接收 Cardputer 傳來的音訊
- 執行語音辨識
- 將辨識結果轉換為文字
- 將文字輸入目前作用中的視窗
- 執行 Windows 快捷鍵與命令
- 回傳辨識狀態與結果給 Cardputer
- 提供語音指令解析
- 管理語音模型與設定

## 5.3 基本資料流

```text
Cardputer 麥克風
      ↓
按住指定按鍵錄音
      ↓
放開按鍵停止錄音
      ↓
USB Serial 或 Wi-Fi 傳送音訊
      ↓
Windows Bridge 接收音訊
      ↓
語音辨識
      ↓
辨識文字
      ↓
輸入目前作用中的 Windows 軟體
```

---

# 6. 主選單

## 6.1 開機畫面

啟動後顯示：

```text
Cardputer Multi-Tool

1. Voice TNT
2. Macro Pad
3. Bit Pirate
4. Settings
5. About
```

## 6.2 操作方式

- 方向鍵上／下：移動選項
- Enter：進入功能
- Esc：返回上一層
- Fn + Esc：強制返回主選單
- 長按 Esc 2 秒：返回主選單
- 若功能執行中，Esc 應先停止目前操作，再返回上一層

## 6.3 UI 要求

- 所有畫面必須顯示標題
- 所有畫面必須顯示目前模式
- 所有長時間操作必須顯示狀態
- 禁止無畫面卡死
- 發生錯誤時必須顯示簡短錯誤訊息
- 畫面底部顯示按鍵提示
- 介面需支援英文，中文顯示可作為第二階段
- 第一版可全部使用英文 UI，README 使用中文說明

---

# 7. 功能一：Voice TNT

## 7.1 功能定位

Voice TNT 參考老羅 TNT 與 VoiceStick 的概念。

使用者在 Cardputer 上按住指定按鍵開始錄音，放開後將錄音傳送到 Windows。Windows 執行語音辨識，完成後將文字輸入到目前作用中的應用程式。

主要應用：

- Microsoft Word
- Microsoft PowerPoint
- Microsoft Excel
- Microsoft Outlook
- 記事本
- 瀏覽器
- ChatGPT
- Codex
- VS Code
- Terminal
- 其他可接受鍵盤文字輸入的 Windows 應用程式

## 7.2 預設錄音按鍵

第一版預設：

- 按住 `Space`：開始錄音
- 放開 `Space`：停止錄音並送出
- `Esc`：取消本次錄音
- `Enter`：重新送出上一次錄音
- `Backspace`：清除畫面上的上一筆辨識結果

應將錄音按鍵定義在設定檔中，不要寫死。

## 7.3 Voice TNT 狀態機

Voice TNT 至少包含以下狀態：

```text
IDLE
RECORDING
ENCODING
SENDING
WAITING_RESULT
RESULT_RECEIVED
ERROR
CANCELLED
```

狀態轉移：

```text
IDLE
  └─按住錄音鍵→ RECORDING

RECORDING
  ├─放開錄音鍵→ ENCODING
  └─Esc→ CANCELLED

ENCODING
  ├─成功→ SENDING
  └─失敗→ ERROR

SENDING
  ├─成功→ WAITING_RESULT
  └─失敗→ ERROR

WAITING_RESULT
  ├─收到結果→ RESULT_RECEIVED
  ├─逾時→ ERROR
  └─Esc→ CANCELLED

RESULT_RECEIVED
  └─完成顯示→ IDLE

ERROR
  ├─Enter 重試
  └─Esc 返回
```

## 7.4 Voice TNT 畫面

### Ready

```text
VOICE TNT

Status: Ready
Connection: USB
Language: zh-TW

Hold SPACE to talk
ESC: Back
```

### Recording

```text
VOICE TNT

● Recording
Time: 00:04
Level: ███████░░░

Release SPACE to send
ESC: Cancel
```

### Sending

```text
VOICE TNT

Sending audio...
32 KB / 58 KB
```

### Recognizing

```text
VOICE TNT

Recognizing speech...
Please wait
```

### Result

```text
VOICE TNT

Text sent to Windows

今天下午三點召開會議
```

### Error

```text
VOICE TNT

Error:
Windows bridge not found

ENTER: Retry
ESC: Back
```

## 7.5 音訊格式

第一版建議：

- PCM
- 單聲道
- 16-bit signed little-endian
- 16 kHz sample rate
- 最長錄音 30 秒
- 建議單次錄音 1 至 15 秒
- 音訊先暫存在 RAM
- 若錄音超過 RAM 安全限制，可改用 microSD 暫存
- 傳送前可加上 WAV header
- 第一版直接傳 WAV，方便 Windows 處理

## 7.6 音訊傳輸方式

第一優先使用：

### 模式 A：USB Serial

優點：

- 不需要 Wi-Fi
- 設定簡單
- 延遲低
- 適合第一版

傳輸協定需避免直接混合文字 Log 與二進位音訊。

建議封包格式：

```text
MAGIC      4 bytes   "VTNT"
VERSION    1 byte
TYPE       1 byte
LENGTH     4 bytes little-endian
REQUEST_ID 4 bytes
PAYLOAD    N bytes
CRC32      4 bytes
```

封包類型：

```text
0x01 HELLO
0x02 HELLO_ACK
0x10 AUDIO_BEGIN
0x11 AUDIO_CHUNK
0x12 AUDIO_END
0x20 TRANSCRIPT
0x21 STATUS
0x22 ERROR
0x30 PING
0x31 PONG
```

音訊建議分段：

- 每 chunk 1024 或 2048 bytes
- 每個錄音有唯一 request ID
- Windows 收到 AUDIO_END 後開始辨識
- Windows 回傳 TRANSCRIPT

### 模式 B：Wi-Fi

作為第二階段：

- Cardputer 與 Windows 在同一區域網路
- 使用 WebSocket
- Windows Bridge 顯示 IP 與 port
- Cardputer 可手動輸入 IP
- 或透過 mDNS 尋找 `_cardputer-bridge._tcp`

第一版只要求 USB Serial，Wi-Fi 架構預留即可。

## 7.7 Windows 語音辨識

第一版建議使用 `faster-whisper`。

預設：

- 模型：`small` 或 `base`
- 語言：`zh`
- 可切換：
  - `zh-TW`
  - `zh-CN`
  - `en`
  - `auto`
- 支援 CPU
- 若有 NVIDIA GPU，可使用 CUDA
- Windows Bridge 啟動時檢查模型是否存在
- 模型不存在時顯示明確錯誤，不要靜默失敗

## 7.8 文字輸入方式

辨識完成後，Windows Bridge 將文字輸入目前作用中的視窗。

建議流程：

1. 保存辨識結果
2. 複製文字到剪貼簿
3. 模擬 `Ctrl+V`
4. 視設定決定是否自動加空格、換行或 Enter
5. 將結果回傳 Cardputer

預設不要直接逐字模擬鍵盤，避免中文輸入法相容問題。

應提供三種輸出模式：

```text
clipboard_paste
keyboard_typing
clipboard_only
```

預設：

```text
clipboard_paste
```

## 7.9 語音命令

第一版應支援可選的語音命令解析。

設定：

```json
{
  "voice_command_enabled": true,
  "command_prefix": ""
}
```

預設命令：

| 辨識內容 | Windows 動作 |
|---|---|
| 換行 | Enter |
| 新的一行 | Enter |
| 複製 | Ctrl+C |
| 貼上 | Ctrl+V |
| 全選 | Ctrl+A |
| 儲存 | Ctrl+S |
| 復原 | Ctrl+Z |
| 重做 | Ctrl+Y |
| 刪除上一句 | Ctrl+Z |
| 送出 | Enter |
| 切換視窗 | Alt+Tab |

要求：

- 完全匹配時才執行指令
- 不要在一般句子中誤觸發
- 可透過設定停用
- 指令表使用 JSON 設定
- 一般文字與控制指令分開處理

## 7.10 Office 支援

第一版不做 Microsoft Office COM 深度整合。

第一版只需確保：

- Word 能貼上文字
- PowerPoint 文字框能貼上文字
- Excel 儲存格能貼上文字
- Outlook 編輯區能貼上文字

第二階段再考慮：

- PowerPoint 新增投影片
- Word 標題格式
- Excel 儲存格移動
- Office COM Automation
- 依目前軟體判斷命令

---

# 8. 功能二：Macro Pad

## 8.1 功能定位

將 Cardputer 作為可自訂巨集鍵盤。

使用者可透過鍵盤按鍵執行：

- 單一按鍵
- 組合快捷鍵
- 自動輸入文字
- 多步驟巨集
- 啟動程式
- 輸入 Prompt
- 執行 Windows Terminal 指令
- 控制 Codex、VS Code、瀏覽器與 Office

## 8.2 連接模式

第一版：

- USB HID Keyboard

第二階段：

- Bluetooth HID Keyboard
- USB Serial Bridge 巨集
- Windows Bridge 進階命令

## 8.3 巨集頁面

支援多組 Profile：

- Codex
- VS Code
- Office
- Browser
- Windows
- Custom

每個 Profile 最多支援 Cardputer 可用按鍵範圍內的巨集。

畫面範例：

```text
MACRO PAD
Profile: Codex  1/3

1 New Task
2 Accept
3 Reject
4 Terminal

Q VS Code
W Git Status
E Git Pull
R Prompt

TAB: Next Profile
ESC: Back
```

## 8.4 巨集動作類型

至少支援：

```text
key
hotkey
text
delay
sequence
open_url
shell
profile_switch
consumer_key
```

其中：

- `key`：單一鍵
- `hotkey`：多鍵組合
- `text`：輸入文字
- `delay`：延遲
- `sequence`：多步驟巨集
- `open_url`：透過 Windows Bridge 開啟網址
- `shell`：透過 Windows Bridge 執行白名單命令
- `profile_switch`：切換 Profile
- `consumer_key`：音量、播放、暫停等媒體鍵

## 8.5 巨集設定檔

設定檔可放：

- LittleFS `/config/macros.json`
- 或 SD 卡 `/cardputer/macros.json`

SD 卡設定優先，若不存在則使用 LittleFS 預設檔。

範例：

```json
{
  "version": 1,
  "default_profile": "codex",
  "profiles": [
    {
      "id": "codex",
      "name": "Codex",
      "keys": {
        "1": {
          "label": "New Task",
          "action": {
            "type": "hotkey",
            "keys": ["CTRL", "SHIFT", "P"]
          }
        },
        "2": {
          "label": "Accept",
          "action": {
            "type": "text",
            "value": "accept"
          }
        },
        "3": {
          "label": "Reject",
          "action": {
            "type": "text",
            "value": "reject"
          }
        },
        "Q": {
          "label": "Terminal",
          "action": {
            "type": "hotkey",
            "keys": ["WIN", "X"]
          }
        },
        "W": {
          "label": "Git Status",
          "action": {
            "type": "sequence",
            "steps": [
              {
                "type": "text",
                "value": "git status"
              },
              {
                "type": "key",
                "key": "ENTER"
              }
            ]
          }
        },
        "R": {
          "label": "Code Review",
          "action": {
            "type": "text",
            "value": "請檢查這份程式碼的錯誤、風險與可改善之處，並提供修改後版本。"
          }
        }
      }
    }
  ]
}
```

## 8.6 安全限制

- `shell` 動作預設停用
- 使用者需在 Windows Bridge 設定中啟用
- 只允許白名單命令
- 禁止預設提供刪除檔案、格式化磁碟、修改登錄檔等高風險操作
- 巨集執行前應能被 Esc 中止
- Sequence 最長步數需限制，例如 32 步
- 單一 delay 最長 10 秒
- 單一文字長度限制，例如 2048 字元

---

# 9. 功能三：Bit Pirate Tools

## 9.1 功能定位

參考 ESP32 Bit Pirate 的操作概念，提供 Cardputer 本機可操作的嵌入式硬體工具。

第一版不要求完整移植 ESP32 Bit Pirate，而是建立一組適合 Cardputer 的精簡工具。

## 9.2 第一版功能

必須完成：

1. GPIO
2. I²C Scanner
3. I²C Register Read/Write
4. UART Terminal
5. PWM Output
6. Infrared TX 基礎功能
7. Pin Information
8. Hi-Z 安全模式

## 9.3 Hi-Z 安全模式

進入 Bit Pirate 時，所有可控制接腳預設為：

- INPUT
- 不開啟 pull-up
- 不輸出高電位
- 不輸出 PWM
- UART TX 未啟用
- I²C 未啟用

離開任一工具時，應回到安全狀態。

畫面：

```text
BIT PIRATE

Mode: Hi-Z
Pins are safe

1 GPIO
2 I2C
3 UART
4 PWM
5 Infrared
6 Pin Info

ESC: Back
```

## 9.4 GPIO 工具

功能：

- 選擇 GPIO
- 設定 INPUT
- 設定 INPUT_PULLUP
- 設定 OUTPUT
- 輸出 HIGH
- 輸出 LOW
- 即時讀取電位
- 顯示警告

禁止：

- 操作 Cardputer 內部已使用且可能造成系統異常的 GPIO
- 直接輸出 5V
- 將不安全腳位預設為 OUTPUT

畫面：

```text
GPIO TOOL

Pin: G2
Mode: INPUT
Value: HIGH

M: Change Mode
H: HIGH
L: LOW
R: Refresh
ESC: Back
```

## 9.5 I²C Scanner

功能：

- 選擇 SDA/SCL
- 選擇頻率：
  - 100 kHz
  - 400 kHz
- 掃描 0x08 至 0x77
- 顯示找到的位址
- 顯示掃描耗時
- 可選擇裝置進行 Register Read/Write

畫面：

```text
I2C SCANNER

SDA: G2
SCL: G1
Speed: 100 kHz

Found:
0x3C
0x68

ENTER: Scan
R: Register Tool
ESC: Back
```

Register Tool 必須支援：

- 8-bit register address
- 8-bit data
- 連續讀取
- 指定長度
- Hex 顯示

## 9.6 UART Terminal

功能：

- 選擇 RX/TX
- Baud rate：
  - 9600
  - 19200
  - 38400
  - 57600
  - 115200
  - 自訂
- Data bits：預設 8
- Stop bits：預設 1
- Parity：None
- 顯示接收資料
- 鍵盤輸入並傳送
- Hex/Text 切換
- 清除畫面
- 暫停顯示
- 可選擇換行格式：
  - None
  - LF
  - CR
  - CRLF

畫面：

```text
UART TERMINAL

115200 8N1
RX:G1 TX:G2
Mode: Text

Hello from device

TAB: Input
F1: Hex
F2: Clear
ESC: Back
```

## 9.7 PWM 工具

功能：

- 選擇 GPIO
- 設定頻率
- 設定 Duty Cycle
- Start/Stop
- 顯示目前輸出

限制：

- 頻率範圍預設 1 Hz 至 100 kHz
- Duty 0 至 100%
- 離開頁面時必須停止 PWM
- 不允許使用被系統占用的腳位

## 9.8 Infrared TX

第一版只要求：

- 發送 NEC 格式
- 輸入 Address
- 輸入 Command
- 發送
- 提供幾組測試按鍵
- 明確標示僅供控制本人或已授權設備

第二階段：

- IR 接收
- 學習
- 儲存
- 重播
- 多協定支援

## 9.9 第二階段功能

可擴充：

- SPI
- EEPROM
- Flash
- 1-Wire
- JTAG
- SWD
- CAN Bus
- RFID
- NRF24
- Sub-GHz
- 邏輯分析儀
- Web CLI
- Python Script Bridge

---

# 10. Settings

## 10.1 設定項目

```text
Display
Audio
Voice TNT
Connection
Macro Pad
Bit Pirate
Storage
System
```

## 10.2 Display

- 亮度
- 螢幕休眠時間
- UI 字體大小
- 主題
- 是否顯示狀態列

## 10.3 Audio

- 麥克風增益
- 錄音測試
- 按鍵音
- 提示音
- 喇叭音量

## 10.4 Voice TNT

- 錄音按鍵
- 語言
- 最大錄音秒數
- USB/Wi-Fi
- Windows Bridge IP
- Windows Bridge Port
- 自動貼上
- 自動換行
- 語音命令
- 顯示辨識結果時間

## 10.5 Macro Pad

- 預設 Profile
- USB HID
- Bluetooth HID
- 按鍵重複
- 巨集執行確認
- 設定檔來源
- Reload Config

## 10.6 Bit Pirate

- 預設腳位
- I²C 頻率
- UART Baud
- 顯示格式
- 安全警告
- 離開時自動 Hi-Z

## 10.7 Storage

- LittleFS 使用量
- SD 卡狀態
- 匯入設定
- 匯出設定
- 恢復預設設定

## 10.8 System

- 韌體版本
- Board 型號
- Reset
- Factory Reset
- Diagnostics
- About

---

# 11. 設定檔

主設定檔建議：

```json
{
  "version": 1,
  "device": {
    "name": "Cardputer Multi-Tool"
  },
  "display": {
    "brightness": 128,
    "sleep_seconds": 120
  },
  "audio": {
    "mic_gain": 1.0,
    "beep_enabled": true
  },
  "voice_tnt": {
    "record_key": "SPACE",
    "connection": "usb",
    "language": "zh-TW",
    "max_record_seconds": 30,
    "sample_rate": 16000,
    "auto_paste": true,
    "auto_enter": false,
    "voice_command_enabled": true,
    "bridge_host": "192.168.1.100",
    "bridge_port": 8765,
    "timeout_seconds": 60
  },
  "macro_pad": {
    "default_profile": "codex",
    "config_source": "sd",
    "usb_hid_enabled": true,
    "bluetooth_hid_enabled": false
  },
  "bit_pirate": {
    "auto_hiz_on_exit": true,
    "i2c_speed": 100000,
    "uart_baud": 115200
  }
}
```

設定載入順序：

1. SD 卡設定
2. LittleFS 設定
3. 編譯時預設值

若 JSON 格式錯誤：

- 不可造成程式崩潰
- 顯示錯誤
- 使用預設設定
- 保留錯誤檔案
- 不可直接覆蓋使用者原始檔

---

# 12. Windows Bridge 規格

## 12.1 執行方式

```bash
python -m cardputer_bridge
```

或：

```bash
python app.py
```

## 12.2 啟動畫面

Windows Bridge 啟動後顯示：

```text
Cardputer Windows Bridge
Version: 0.1.0

Serial: COM5
Status: Waiting for Cardputer
Speech Model: faster-whisper small
Language: zh-TW
Output Mode: Clipboard Paste
```

## 12.3 命令列參數

至少支援：

```bash
--serial COM5
--baud 921600
--model small
--language zh
--device cpu
--compute-type int8
--output-mode clipboard_paste
--port 8765
--debug
```

## 12.4 Windows Bridge 模組

建議拆分：

```text
cardputer_bridge/
├─ __init__.py
├─ main.py
├─ config.py
├─ serial_transport.py
├─ websocket_transport.py
├─ protocol.py
├─ audio_receiver.py
├─ speech_engine.py
├─ text_output.py
├─ command_parser.py
├─ macro_executor.py
├─ active_window.py
├─ logger.py
└─ models/
```

## 12.5 Speech Engine 介面

```python
class SpeechEngine:
    def transcribe(
        self,
        wav_path: str,
        language: str | None = None
    ) -> str:
        ...
```

應能替換成：

- faster-whisper
- OpenAI Whisper API
- Windows Speech
- 其他本地模型

第一版實作 faster-whisper。

## 12.6 Text Output 介面

```python
class TextOutput:
    def send_text(self, text: str) -> None:
        ...

    def send_hotkey(self, keys: list[str]) -> None:
        ...

    def send_key(self, key: str) -> None:
        ...
```

## 12.7 Windows 系統匣

第二階段可加入：

- 系統匣圖示
- 連線狀態
- 開啟設定
- 啟用/停用語音輸入
- 離開程式

第一版可先使用命令列。

---

# 13. Cardputer 韌體架構

建議目錄：

```text
cardputer-multitool/
├─ platformio.ini
├─ README.md
├─ LICENSE
├─ docs/
│  ├─ protocol.md
│  ├─ pinout.md
│  └─ architecture.md
├─ data/
│  ├─ config.json
│  └─ macros.json
├─ include/
│  ├─ app_config.h
│  ├─ board_pins.h
│  ├─ version.h
│  └─ protocol_types.h
├─ src/
│  ├─ main.cpp
│  ├─ core/
│  │  ├─ app.cpp
│  │  ├─ app.h
│  │  ├─ event_bus.cpp
│  │  ├─ event_bus.h
│  │  ├─ state_manager.cpp
│  │  ├─ state_manager.h
│  │  ├─ storage_manager.cpp
│  │  ├─ storage_manager.h
│  │  ├─ config_manager.cpp
│  │  └─ config_manager.h
│  ├─ ui/
│  │  ├─ screen.h
│  │  ├─ screen_manager.cpp
│  │  ├─ screen_manager.h
│  │  ├─ main_menu_screen.cpp
│  │  ├─ main_menu_screen.h
│  │  ├─ settings_screen.cpp
│  │  ├─ settings_screen.h
│  │  ├─ about_screen.cpp
│  │  └─ about_screen.h
│  ├─ input/
│  │  ├─ keyboard_manager.cpp
│  │  └─ keyboard_manager.h
│  ├─ voice_tnt/
│  │  ├─ voice_tnt_screen.cpp
│  │  ├─ voice_tnt_screen.h
│  │  ├─ audio_recorder.cpp
│  │  ├─ audio_recorder.h
│  │  ├─ audio_buffer.cpp
│  │  ├─ audio_buffer.h
│  │  ├─ voice_client.cpp
│  │  └─ voice_client.h
│  ├─ transport/
│  │  ├─ transport.h
│  │  ├─ usb_serial_transport.cpp
│  │  ├─ usb_serial_transport.h
│  │  ├─ websocket_transport.cpp
│  │  └─ websocket_transport.h
│  ├─ macro_pad/
│  │  ├─ macro_pad_screen.cpp
│  │  ├─ macro_pad_screen.h
│  │  ├─ macro_engine.cpp
│  │  ├─ macro_engine.h
│  │  ├─ macro_config.cpp
│  │  └─ macro_config.h
│  ├─ bit_pirate/
│  │  ├─ bit_pirate_menu.cpp
│  │  ├─ bit_pirate_menu.h
│  │  ├─ pin_manager.cpp
│  │  ├─ pin_manager.h
│  │  ├─ gpio_tool.cpp
│  │  ├─ gpio_tool.h
│  │  ├─ i2c_tool.cpp
│  │  ├─ i2c_tool.h
│  │  ├─ uart_tool.cpp
│  │  ├─ uart_tool.h
│  │  ├─ pwm_tool.cpp
│  │  ├─ pwm_tool.h
│  │  ├─ ir_tool.cpp
│  │  └─ ir_tool.h
│  └─ diagnostics/
│     ├─ diagnostics.cpp
│     └─ diagnostics.h
└─ windows_bridge/
   ├─ pyproject.toml
   ├─ requirements.txt
   ├─ README.md
   ├─ app.py
   └─ cardputer_bridge/
```

---

# 14. 程式設計要求

## 14.1 非阻塞設計

禁止在 UI 主迴圈使用長時間 blocking delay。

應使用：

- 狀態機
- millis timer
- FreeRTOS task
- Queue
- Event
- 非同步傳輸

## 14.2 任務建議

```text
UI Task
Keyboard Task
Audio Capture Task
Transport Task
Macro Task
Hardware Tool Task
System Monitor Task
```

Audio Capture 與 USB 傳輸不可阻塞 UI。

## 14.3 記憶體管理

- 避免大量動態配置
- 避免 String 長期反覆拼接
- 音訊使用固定大小 buffer
- chunk 傳輸
- 所有 buffer 必須檢查邊界
- 顯示剩餘 heap
- 發生記憶體不足時停止錄音並顯示錯誤

## 14.4 錯誤處理

所有模組應返回明確錯誤碼。

建議：

```cpp
enum class AppError {
    None,
    InvalidConfig,
    StorageUnavailable,
    SdCardUnavailable,
    AudioInitFailed,
    AudioBufferFull,
    TransportDisconnected,
    TransportTimeout,
    ProtocolError,
    SpeechRecognitionFailed,
    HidInitFailed,
    InvalidPin,
    HardwareBusy,
    UnsupportedOperation
};
```

## 14.5 Log

Log 等級：

```text
ERROR
WARN
INFO
DEBUG
TRACE
```

注意：

- USB Serial 同時作為 Voice TNT 傳輸時，不可將一般 Log 混入二進位協定
- 可使用第二介面、CDC channel 或關閉傳輸期間 Log
- Debug 模式才顯示詳細 Log

---

# 15. Pin 管理

必須建立集中式 PinManager。

每個腳位需標記：

```text
FREE
RESERVED_SYSTEM
RESERVED_DISPLAY
RESERVED_KEYBOARD
RESERVED_AUDIO
RESERVED_SD
RESERVED_USB
USER_GPIO
GROVE
UNSAFE
```

所有 Bit Pirate 工具必須透過 PinManager 申請腳位。

禁止直接在工具模組內任意 `pinMode()`。

PinManager 應負責：

- 檢查腳位是否合法
- 檢查是否被占用
- 申請
- 釋放
- 回復 Hi-Z
- 顯示腳位用途
- 避免兩個工具同時使用同一腳位

---

# 16. About 畫面

顯示：

```text
Cardputer Multi-Tool

Firmware: 0.1.0
Board: M5Stack Cardputer
Build: YYYY-MM-DD

Voice TNT
Macro Pad
Bit Pirate Tools

GitHub: <project-url>
```

---

# 17. 第一版開發里程碑

## Milestone 1：基礎框架

完成：

- PlatformIO 專案
- Cardputer 初始化
- LCD 顯示
- 鍵盤讀取
- 主選單
- ScreenManager
- Esc 返回
- 設定讀取
- About 畫面

驗收：

- 開機穩定
- 可在各個 placeholder 頁面切換
- 連續操作 30 分鐘不當機

## Milestone 2：Macro Pad

完成：

- USB HID
- 單鍵
- Hotkey
- Text
- Sequence
- Profile 切換
- JSON 設定

驗收：

- Windows 將 Cardputer 辨識為鍵盤
- 可在記事本貼上文字
- 可執行 Ctrl+C、Ctrl+V
- 可切換至少兩組 Profile
- 錯誤 JSON 不會造成當機

## Milestone 3：Voice TNT Cardputer 端

完成：

- I2S 麥克風
- 按住錄音
- 放開停止
- WAV 產生
- 狀態畫面
- USB Serial 分段傳輸

驗收：

- 可錄製 10 秒音訊
- Windows 可重建正常 WAV
- 不爆音或嚴重失真
- 錄音時 UI 仍可更新
- Esc 可取消

## Milestone 4：Windows Bridge

完成：

- Serial 連線
- 協定解析
- 音訊接收
- WAV 儲存
- faster-whisper
- Clipboard paste
- 結果回傳

驗收：

- 中文語音能輸入記事本
- Word、PowerPoint、Excel 可貼上
- 連續測試 20 次不崩潰
- Cardputer 能顯示成功與錯誤狀態

## Milestone 5：Bit Pirate 第一版

完成：

- Hi-Z
- GPIO
- I²C Scanner
- I²C Register
- UART Terminal
- PWM
- IR NEC TX

驗收：

- I²C 可找到已知裝置
- UART 可收發
- PWM 可由示波器量到
- 離開工具後輸出停止
- 不會操作保留腳位

## Milestone 6：整合與穩定性

完成：

- 三模式共存
- 全域設定
- 錯誤處理
- Diagnostics
- README
- 安裝說明
- 使用說明

驗收：

- 三模式可反覆切換
- 使用一小時不重啟
- Windows Bridge 斷線後可恢復
- 設定損壞時可回復預設
- 所有硬體輸出離開時回到安全狀態

---

# 18. 驗收標準

## 18.1 Voice TNT

- 按住 Space 能錄音
- 放開 Space 能送出
- Windows 能收到 WAV
- 語音能轉成文字
- 文字能輸入目前視窗
- Cardputer 顯示成功或失敗
- Windows Bridge 不存在時不當機
- 傳輸中斷時可返回主選單
- 最長錄音限制有效

## 18.2 Macro Pad

- Windows 能辨識為 USB Keyboard
- Hotkey 正確
- Text 正確
- Sequence 正確
- Profile 可切換
- Esc 可停止長巨集
- JSON 設定可重新載入

## 18.3 Bit Pirate

- 進入時為 Hi-Z
- 離開時回到 Hi-Z
- 不允許選擇系統保留腳位
- I²C Scanner 正常
- UART 正常
- PWM 正常
- IR TX 正常
- 錯誤接腳不造成韌體崩潰

---

# 19. 測試需求

## 19.1 單元測試

Windows Bridge：

- Protocol encoder/decoder
- CRC32
- WAV builder
- Command parser
- Macro parser
- Config loader
- Text output mock

Cardputer 端：

- Config parser
- Macro parser
- State transition
- Packet header
- Pin allocation
- Key mapping

## 19.2 整合測試

- 5 秒中文語音
- 15 秒中文語音
- 中英混合語音
- 無聲錄音
- Windows Bridge 中途關閉
- USB 中途拔除
- 錯誤 CRC
- 重複 request ID
- 巨集執行中取消
- SD 卡拔除
- JSON 損壞
- I²C 無裝置
- UART 無資料
- PWM 離開頁面

## 19.3 長時間測試

- 主選單 idle 8 小時
- Voice TNT 連續 100 次
- Macro 連續 500 次
- I²C 掃描 100 次
- 三模式切換 200 次

---

# 20. README 必須包含

- 專案介紹
- 功能畫面
- 硬體需求
- Cardputer 燒錄方式
- PlatformIO 安裝方式
- Windows Bridge 安裝方式
- Whisper 模型安裝方式
- USB Serial 設定
- USB HID 使用方式
- 巨集設定檔格式
- Voice TNT 操作方式
- Bit Pirate 接腳安全警告
- 已知限制
- Roadmap
- License
- 第三方專案聲明

---

# 21. 第三方程式與授權

若參考或移植 ESP32 Bit Pirate：

- 必須確認其 License
- 保留原作者版權聲明
- 清楚標示修改內容
- 不可直接複製不相容授權程式碼
- 優先參考架構與功能，第一版自行實作精簡模組
- README 中加入原始專案來源

若使用：

- M5Unified
- M5Cardputer
- ArduinoJson
- faster-whisper
- pyserial
- pynput
- pywin32

都需在 README 或 THIRD_PARTY_NOTICES 中列出。

---

# 22. 已知限制

- 目前 Original／ADV 通用安全層只開放 Grove G1/G2；ADV EXT bus 尚未納入
- 完整 ESP32 Bit Pirate 功能無法全部直接移植
- USB HID 與 USB Serial 同時使用可能需 TinyUSB Composite Device
- 中文文字不適合直接使用 HID 逐字輸入，建議由 Windows Bridge 使用剪貼簿貼上
- 語音辨識速度受 Windows CPU/GPU 影響
- Windows Bridge 必須保持執行
- Office 深度控制第一版不實作
- Wi-Fi Voice TNT 第一版不要求
- Bluetooth HID 第一版不要求
- Cardputer 內建麥克風品質可能需要調整增益與濾波
- Bit Pirate 工具僅適合 3.3V 邏輯，接 5V 裝置前需電平轉換

---

# 23. 安全要求

- Cardputer GPIO 為 3.3V，不可直接輸入 5V
- Bit Pirate 工具啟動與離開時預設 Hi-Z
- 不可操作系統保留腳位
- PWM、UART、GPIO 輸出離開頁面時必須停止
- I²C 外接裝置需共地
- 對未知電路操作前需先確認電壓
- IR、RF、網路工具僅限本人或已授權設備
- Windows Bridge shell 功能預設關閉
- 不在 Log 中記錄敏感語音內容
- 音訊預設辨識完成後刪除
- 提供 `keep_audio_files` 設定，預設 false

---

# 24. 預設決策

在使用者沒有另外指定前，開發 Agent 應採用以下決策：

```text
Target Board: M5Stack Cardputer ADV (validated) + Original (compatible target)
Firmware Framework: PlatformIO + Arduino
Language: C++17
Windows Bridge: Python 3.11
Speech Engine: faster-whisper
Default Model: small
Default Language: zh-TW
Voice Transport: USB Serial
Audio Format: WAV PCM 16 kHz 16-bit mono
Text Output: Clipboard + Ctrl+V
Macro Transport: USB HID
Macro Config: JSON
Local Storage: LittleFS
Optional Storage: microSD
Bit Pirate Scope: GPIO + I2C + UART + PWM + IR
UI Language: English first
```

---

# 25. Agent 執行要求

開發 Agent 應遵守：

1. 不要一次產生大量不可編譯的 placeholder。
2. 每個 Milestone 都必須保持專案可編譯。
3. 先完成最小可運行版本，再逐步加入功能。
4. 每次新增模組後更新 README。
5. 所有硬體接腳都集中管理。
6. 所有設定都提供預設值。
7. 不可因 SD 卡不存在而停止開機。
8. 不可因 Windows Bridge 不在線而停止其他功能。
9. 三種模式必須彼此解耦。
10. 不可在主 UI loop 中執行長時間阻塞操作。
11. 程式碼需有清楚註解，但不要過度註解顯而易見內容。
12. 使用明確命名，不使用大量單字母變數。
13. 所有公開類別與函式應有用途說明。
14. 產生 `docs/protocol.md` 說明 USB Serial 協定。
15. 產生 `docs/pinout.md` 說明可用與禁用腳位。
16. 產生 Windows Bridge `requirements.txt`。
17. 提供完整安裝、編譯、燒錄與執行命令。
18. 提供至少一組可直接使用的 Codex 巨集設定檔。
19. 提供基本自動化測試。
20. 每一階段完成後列出：
    - 新增檔案
    - 修改檔案
    - 編譯方式
    - 測試方式
    - 已知問題

---

# 26. 第一個可交付版本

第一個可交付版本必須至少包含：

```text
Cardputer 端
- 開機主選單
- Voice TNT 畫面
- 按住 Space 錄音
- WAV 音訊
- USB Serial 傳輸
- Macro Pad USB HID
- JSON 巨集
- GPIO 工具
- I2C Scanner
- UART Terminal
- Settings
- About

Windows 端
- Serial 連線
- 音訊接收
- WAV 重建
- faster-whisper
- Clipboard Paste
- 回傳辨識結果
- 設定檔
- Log
- README
```

不應將以下功能列為第一版完成條件：

```text
Bluetooth HID
Wi-Fi Voice TNT
完整 Office COM Automation
完整 ESP32 Bit Pirate
JTAG
CAN
RFID
Sub-GHz
SPI Flash Programmer
IR Learning
GUI Windows App
```

---

# 27. 最終使用流程

## Voice TNT

```text
1. Windows 啟動 Cardputer Bridge
2. USB 連接 Cardputer
3. Cardputer 進入 Voice TNT
4. 使用者在 Word 或其他軟體點選輸入位置
5. 按住 Space 說話
6. 放開 Space
7. Windows 辨識語音
8. 文字自動貼上
9. Cardputer 顯示結果
```

## Macro Pad

```text
1. USB 連接 Cardputer
2. 進入 Macro Pad
3. 選擇 Profile
4. 按下對應按鍵
5. Windows 收到 HID 快捷鍵或文字
```

## Bit Pirate

```text
1. 進入 Bit Pirate
2. 系統先進入 Hi-Z
3. 選擇 GPIO、I2C、UART、PWM 或 IR
4. 選擇安全腳位
5. 執行測試
6. 離開工具
7. 系統釋放腳位並回復 Hi-Z
```

---

# 28. 專案摘要

Cardputer Multi-Tool 是一套將 M5Stack Cardputer 整合為語音輸入終端、巨集鍵盤與嵌入式硬體工具的多功能韌體。

其中 Voice TNT 是核心特色：使用者按住 Cardputer 按鍵錄音，Windows Bridge 進行語音辨識，再把結果輸入目前作用中的 Windows 軟體。Macro Pad 提供 Codex 與一般 Windows 工作流程快捷控制。Bit Pirate Tools 則提供常用的 GPIO、I²C、UART、PWM 與紅外線功能。

專案必須採模組化、可持續擴充、非阻塞及安全優先的設計，並以可編譯、可測試、可實際操作為主要交付標準。

---

# 29. 目前實作狀態（0.2.2）

本節記錄實際韌體與 Windows Bridge 完成範圍；前面各章仍保留原始需求與第一版里程碑。0.2.2 已完成全模組解耦、介面與設定體驗強化，並將 Cardputer Original／ADV 本身可用或只需 G1/G2 與簡單收發器即可使用的 Bit Pirate 能力全數拆為獨立狀態類別納入同一套資源管理：

```text
核心系統與介面
- 主選單、Bit Pirate 分頁選單與 Settings 統一支援 Fn+方向鍵（與 ; / . 輔助鍵）、Fn+Enter/Tab 操作
- 互動式 Settings：本機直接調整並保存螢幕亮度、Voice 最長錄音秒數、I2C 預設頻率、UART 預設鮑率與巨集來源
- About 動態偵測並顯示 M5Stack Cardputer Original 或 Cardputer ADV
- 發佈檢查自動同步韌體 version.h、網頁燒錄器 manifest.json/index.html 與 Windows Bridge 版號

Voice TNT 與 Windows Bridge
- 放開空白鍵時排空非同步佇列最後 1–2 個音訊 chunk（約 40 ms 尾音），並具備等待辨識逾時保護與連線過期偵測
- Windows Bridge 支援啟動等待裝置與 USB 拔插／COM 變更自動重連
- 自動貼上後自動還原使用者原本的剪貼簿文字（可設定開關）
- 內建繁中／英文精確匹配單句語音指令（換行、退格、刪除、全選、複製、貼上、剪下、復原、重做、儲存、清空本行）

Macro Pad
- 自動記憶上次切換的 Profile 至 LittleFS config.json
- 支援優先從 microSD (/macros.json) 短暫掛載載入外部巨集（讀畢立即釋放 SD 腳位回 Hi-Z），無卡自動回退 LittleFS，並支援 Fn+R 即時重載

Bit Pirate 獨立工具模組
- GPIO / DIO（Input、Pull-up、Pull-down、Output、即時電位偵測、ADC、頻率 Hz / 佔空比 % / 脈寬 us 量測）
- I2C Scanner（含常見晶片型號自動辨識與 N 鍵快速跳轉）+ Register Read/Write
- UART Terminal 與 Half-duplex UART（支援 ASCII / HEX 雙模式收發、退格編輯與 G1 Auto-baud 自動測速）
- PWM / Servo
- Built-in Infrared TX（手動 NEC/Sony/Samsung/RC5/RC6 + microSD 載入 Flipper .ir 遙控檔與 Raw 脈波發射）
- 1-Wire ROM Scan + DS18x20 Temperature
- Passive 2-Wire Clock/Data Monitor
- Passive Wi-Fi Scan 與 Passive BLE Advertisement Scan
- Built-in Microphone / Speaker / RGB Diagnostics
- Read-only microSD Inspection
- CAN / TWAI（需外接 3.3V CAN transceiver）
- Pin Information（G1/G2 與受保護內建腳位）
```

所有使用 G1/G2 的模式皆為互斥，離開時自動停止 peripheral 並回復 Hi-Z。2-Wire
只做不驅動匯流排的 raw edge monitor；CAN 預設 Listen-only；Wi-Fi/BLE 只做被動
掃描；microSD 只做唯讀資訊與根目錄檢視。Half-duplex UART 等待接收時不掛接 TX，
只有送出資料期間暫時驅動 G1，送完自動恢復 RX/Hi-Z。

下列 ESP32 Bit Pirate 上游類別未放入 Cardputer Original／ADV 通用韌體：

- SPI、3-Wire、JTAG、logic analyzer：目前安全層只開放共同的 Grove G1/G2；ADV EXT bus 尚未開放，無法安全配置足夠獨占腳位。
- CC1101、NRF24、RFID、LoRa、Ethernet、FM、CELL、Expander 等：需要 Cardputer 原機沒有的外接模組，且多數還需要更多訊號腳位。
- USB flash programmer、mass-storage 與其他動態 USB adapter：會與現有 USB CDC + HID composite 架構衝突。
- Wi-Fi/BLE 干擾、欺騙、sniffing 或其他未授權測試功能：不屬於本專案安全範圍。
- IR learning：Cardputer 只有內建 IR 發射功能，沒有對應的內建接收器。

Wi-Fi Voice TNT 與 Bluetooth HID 仍未實作；Voice TNT 使用 USB Serial，Macro Pad
使用 USB HID。0.2.1 已在 Cardputer ADV 完成編譯、燒錄、USB、Voice TNT，以及 Bit
Pirate 選單上下操作、換頁與防閃爍實機驗證；需要 I²C/UART/CAN 等外設的功能仍須
逐項完成硬體驗收。
