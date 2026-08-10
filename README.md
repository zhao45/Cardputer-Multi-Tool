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
| `.agents` | Cardputer 燒錄與除錯 Skill | Codex 使用 |

`.git`、`.gitignore`、`.codex` 是版本控制與本機工具設定，請保留在根目錄。

## 常用入口

- [實際操作說明](cardputer-multitool/docs/操作說明.md)
- [完整需求規格](docs/Cardputer_Multi_Tool_SPEC.md)
- [主專案 README](cardputer-multitool/README.md)
- [啟動 Voice TNT](cardputer-multitool/Start%20Voice%20TNT.cmd)

> 為了維持已註冊的 `voicetnt:` 路徑與既有燒錄指令，主專案仍固定放在
> `C:\Users\z3145\Desktop\m5stack\cardputer-multitool`。
