# FT Compress Lab 0.3

適用於 Windows 10 / 11 x64 的離線壓縮工具。主介面使用繁體中文。

## 先試一次

1. 將 Windows 發行包完整解壓，開啟 FTCompress.exe。
2. 複製 demo.log 兩次，將三份檔案一起拖入。按 B，再按「壓縮」。
3. 將 FT-Pack.ftz 拖回視窗，按「驗證 FTZ」或「解壓縮」。還原後三份檔案各自獨立。

## 這版有哪些選項

- 單檔可實測九組設定、驗證還原結果及匯出 CSV。FTZ 單檔沿用 FTZ2。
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
```

Git 版本紀錄包含介面、FTZ 核心、規格與測試。Windows 發行包另附 7-Zip 26.07 x64 元件、授權和對應原始碼。手動建置時，需另將 7z.exe、7zG.exe、7z.dll 放入 engine 目錄。
