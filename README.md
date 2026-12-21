# Cardputer Multi-Tool

這是 Cardputer Multi-Tool 的文件首頁。第一次使用請先看
[韌體與 Bridge 使用說明](cardputer-multitool/README.md)；要修改程式時，接著看
[開發、編譯與驗證](cardputer-multitool/docs/development.md)。

## 快速入口

- [網頁一鍵燒錄器](https://zhao45.github.io/Cardputer-Multi-Tool/)
- [繁體中文操作說明](cardputer-multitool/docs/操作說明.md)
- [開發流程與固定檢查](cardputer-multitool/docs/development.md)
- [系統架構與模組地圖](cardputer-multitool/docs/architecture.md)
- [驗證紀錄](cardputer-multitool/docs/verification.md)
- [完整需求規格](docs/Cardputer_Multi_Tool_SPEC.md)

## 資料夾

| 路徑 | 用途 | 日常是否需要 |
|---|---|---|
| [`cardputer-multitool`](cardputer-multitool) | 韌體、Windows Voice TNT Bridge、操作與開發文件 | 是 |
| [`docs`](docs) | 跨專案需求規格 | 查規格時 |
| [`references`](references) | 第三方專案的外部連結，不保存其完整原始碼 | 開發參考時 |
| [`archives`](archives) | 原始 ZIP 與早期備份 | 通常不需要 |

`.git` 與 `.gitignore` 是版本控制設定，請保留在根目錄。本機的虛擬環境、
建置輸出與個人開發工具不會提交到 GitHub。

專案可放在任意資料夾。若移動專案，請重新執行韌體目錄中的
`Register Voice TNT Protocol.cmd`，讓目前 Windows 使用者的 `voicetnt:` 協定更新到新位置。
