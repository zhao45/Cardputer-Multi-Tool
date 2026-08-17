# M5Stack / Cardputer 工作區

這個工作區已依用途分類。日常開發與操作請從
[`cardputer-multitool`](cardputer-multitool) 開始。

## 資料夾

| 路徑 | 用途 | 日常是否需要 |
|---|---|---|
| [`cardputer-multitool`](cardputer-multitool) | 目前使用的 Cardputer Multi-Tool 韌體、操作文件與 Windows Voice TNT Bridge | 是 |
| [`docs`](docs) | 跨專案需求與設計規格 | 查規格時 |
| [`references`](references) | 第三方專案的外部連結，不保存其完整原始碼 | 開發參考時 |
| [`archives`](archives) | 原始 ZIP 與早期備份 | 通常不需要 |

`.git` 與 `.gitignore` 是版本控制設定，請保留在根目錄。本機的虛擬環境、
建置輸出與個人開發工具不會提交到 GitHub。

## 常用入口

- [網頁一鍵燒錄器](https://zhao45.github.io/Cardputer-Multi-Tool/)
- [實際操作說明](cardputer-multitool/docs/操作說明.md)
- [完整需求規格](docs/Cardputer_Multi_Tool_SPEC.md)
- [主專案 README](cardputer-multitool/README.md)
- [啟動 Voice TNT](cardputer-multitool/Start%20Voice%20TNT.cmd)

專案可放在任意資料夾。若移動專案，請重新執行 `Register Voice TNT Protocol.cmd`，
讓目前 Windows 使用者的 `voicetnt:` 協定更新到新位置。
