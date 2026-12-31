# FT Compress Lab

Windows x64 繁中離線壓縮實驗室。支援 ZIP、7z 和單檔實驗格式 FTZ。可比較九組設定，逐位元組驗證還原結果並匯出 CSV。

## 0.2 版

選取單一檔案後按 A、B、C 或 D，再按「壓縮」。把產生的檔案拖回視窗即可看到版本、偏好和原始大小，按「解壓縮」自動還原。可讀舊版 FTZ1。

[檔頭及區塊規格](FORMAT.md) · [完整操作說明](README.txt)

## 建置與測試

- 使用 Zig 0.13 交叉編譯，指令詳見 README.txt。將 7-Zip x64 的 7z.exe、7zG.exe、7z.dll 放入 engine 目錄。Windows 發行包已附這些元件、授權及對應原始碼。
- 在 Linux 可用 `cc -O2 ftz.c -o ftz`，再執行 `python3 test.py ./ftz`。有 0.1 版執行檔時可加在最後測試跨版本還原。
- 在 Windows 執行 `python test.py engine/ftz.exe`。命令列壓縮範例為 `engine\ftz.exe a demo.log demo.log.ftz B`，還原使用 `engine\ftz.exe x demo.log.ftz restored.log`。
- FTZ 屬實驗性格式，請另留原檔。未在 Windows 桌面驗證介面。
