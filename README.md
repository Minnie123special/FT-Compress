# FT Compress Lab 0.4.1

適用於 Windows 10 / 11 x64 的離線壓縮工具。主介面使用繁體中文。

## 檔案總管式介面

左側快速存取與磁碟機、路徑列、前進與返回、檔名篩選、欄位排序及多選。雙擊資料夾進入，雙擊檔案切到壓縮比較。按 Ctrl+Tab 切換頁面。

在清單按右鍵即可壓縮、解壓或驗證。若要在 Windows 檔案總管使用，請先固定程式位置，再按右上「右鍵選單」確認。再次點選可移除。Windows 11 可從「顯示其他選項」找到傳統選單。

## 先試一次

1. 將 Windows 發行包完整解壓，開啟 FTCompress.exe。
2. 拖入檔案或資料夾，按「自動壓縮」。預設 F＋G 會比較自研 FTZ、ZIP 和 7z 共九組設定，選出通過還原比對且樣本最小的一組。
3. 查看狀態列的成品位置。將產生的 .ftz、.zip 或 .7z 拖回視窗，按「解壓縮」。

「只比較」會保留測試結果供匯出。點選表格或按 A–D 可直接指定設定。按 F 或 G 可回到自動模式。每次換來源都重設為 F＋G。

試壓最多取 16 MiB，多檔最多抽取 64 個檔案。樣本大小相同時優先 FTZ，再比較壓縮時間。完整成品可能有不同的排名。自動模式會對成品做內部完整性檢查。

## 這版有哪些選項

- 單檔、多檔與資料夾可實測九組設定、驗證還原結果及匯出 CSV。FTZ 單檔沿用 FTZ2。
- 多檔與目錄支援 ZIP、7z 或 FTZ3。FTZ3 逐塊比對，將重複內容存為參照。
- A 體積優先、B 快速壓縮、C 快速還原、D 影音無損。FTZ 直接在檔頭記錄選項。
- 驗證功能讀取 FTZ1、FTZ2、FTZ3，無須寫出還原檔。
- FTZ 仍是實驗格式，重要檔案請保留原檔。

[操作說明與測試方法](README.txt) · [格式規格](FORMAT.md)

## 從原始碼測試

Linux 上可執行以下指令，Python 需 3.9 以上。Windows 建置和測試指令見操作說明。

```sh
cc -O2 ftz.c -o ftz
python3 test.py ./ftz
python3 test_tree.py ./ftz
cc -O2 test_fg.c -o /tmp/ft-picker
/tmp/ft-picker
python3 test_fg.py ./ftz "$(command -v 7zz)" /tmp/ft-picker
```

Git 版本紀錄包含介面、FTZ 核心、規格與測試。Windows 發行包另附 7-Zip 26.07 x64 元件、授權和對應原始碼。手動建置時，需另將 7z.exe、7zG.exe、7z.dll 放入 engine 目錄。
