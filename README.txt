FT Compress   |   壓縮實驗室 0.3   |   Windows 10 / 11 x64

多檔與資料夾
完整解壓後開啟 FTCompress.exe。把資料夾拖入視窗，或在同一目錄中多選檔案拖入。
也能用「選擇檔案」配合 Ctrl 或 Shift 多選。一次可選 100 項，若更多請拖入整個資料夾。
按 A、B、C 或 D，再按「壓縮」。多選輸出為 FT-Pack.ftz，資料夾輸出為 資料夾名稱.ftz。
新檔在原檔旁，若已存在會自動編號。多檔也能選 ZIP、7z。進階壓縮限單一來源。
將壓縮檔拖回視窗，按「驗證 FTZ」可只檢查資料，按「解壓縮」會建立新的 .unpacked 資料夾。
一份 FTZ3 最多 10 萬項，含資料夾。保留名稱、目錄結構、空資料夾與檔案內容。
不收錄符號連結、接合點或其他重解析點。遇到時會中止。修改時間、存取權和額外串流不保存。
FTZ3 沒有加密。若要密碼，請用單個資料夾搭配進階壓縮建立受密碼保護的 7z。
FTZ3 與舊版不相容，0.3 可讀 FTZ1、FTZ2、FTZ3。重要資料請先保留原檔。
FTZ3 以 1 MiB 為單位自動去重，最後不足一塊也可比對。適合重複模組、版本備份及複製檔。
驗證通過表示內容符合內部檢查值，不能判定來源或內容安全。請勿直接執行陌生檔案。

單檔快速開始
1. 用 Windows「全部解壓縮」解到短路徑。保留 engine 資料夾，開啟 FTCompress.exe。
2. 把 demo.log 拖進視窗，按「開始比較」。等候九列完成。這是模擬遊戲日誌。
3. 程式會選取通過驗證且體積最小的一列。也可點選任一列，按「壓縮」處理完整原檔。
4. 把產生的壓縮檔拖入，按「解壓縮」。輸出在原檔旁的 .unpacked 資料夾。
5. 改用自己的 JAR、MP4、地圖檔或文字檔比較。每次更換檔案前可匯出 CSV。
   建議同一檔跑三次，保留中間值。所有節省率都小於等於零時，保留原檔最省空間。

直接指定 FTZ 檔頭模式
拖入單一檔案，按鍵盤 A、B、C、D 或點選相對應的列，再按「壓縮」。可以跳過比較。
A 體積優先，逐區塊挑選較小的結果。
B 快速壓縮，單次 LZ 搜尋。
C 快速還原，大多直接存放原資料，只有整個區塊同值時會特別壓縮。
D 影音無損，先抽樣以減少無效的搜尋。保留每個位元組，不會轉檔或降低畫質。
按「開始比較」會重選驗證成功且最小的一列。若要保留指定模式，請在比較完成後再選。
把 FTZ2 檔拖回視窗，可看見版本、模式和原始大小，解壓時不必手選。若改了副檔名會還原成 restored.bin。
0.2 能讀舊 FTZ1，0.1 不能讀新 FTZ2。ZIP 和 7z 沿用標準格式。「進階壓縮」開啟 7-Zip。
詳細規格見 FORMAT.md。若收到檔頭損壞提示，請重新取得檔案。

怎麼讀表格
節省率為 100 × (1 − 壓縮後位元組數 / 測試位元組數)。含封裝成本，負值表示變大。
壓縮和解壓時間為毫秒，包含啟動子程序、讀寫暫存檔，未計入逐位元組比對時間。
CPU ms 為兩個子程序的核心與使用者 CPU 時間合計，多執行緒可超過實際經過時間。
RAM 為兩個子程序的最高工作集取較大值，非系統總記憶體。無法讀取時顯示橫線。
CSV 的 verified=1 表示解壓後與測試輸入逐位元組相同。忽略 verified=0 的數值。
每次比較每一列跑一次，最多取 16 MiB。大檔從頭、約三分之一、約三分之二和尾端各取 4 MiB。
驗證僅涵蓋測試樣本。比較使用固定檔名 sample.bin，實際成品會受到原檔名及完整內容影響。
正式壓縮不會自動再做比對。請先試解壓，重要資料務必另外備份。

支援範圍
ZIP 1 / 9，7z 1 / 9（9 的字典 32 MiB），7z PPMd 32 MiB。7-Zip 指定最多 2 執行緒。
FTZ2 是自訂單檔格式，檔頭 20 bytes，以 1 MiB 分塊，最後一塊可較小。
FTZ 使用累積 CRC 檢查意外損壞，不含加密、原檔名或時間戳。請保留 .ftz 副檔名及解碼器。
九種設定的效能比較僅支援單檔。
進階壓縮呼叫 7-Zip 圖形介面，支援密碼及其他參數。請選擇新檔名，避免更新已有的壓縮檔。
一般解壓交由 7-Zip，包含 ZIP、7z、RAR 等。分卷請放在一起並選第一卷。FTZ 由專屬程式解開。
超過 229 字元的輸入路徑請先縮短。
比較過程會在使用者暫存目錄寫入未加密樣本，結束後嘗試清除。中途強制關閉可能殘留資料。
僅比較作業支援主視窗停止按鈕。正式作業請等候完成，出錯後可能留有不完整輸出。
請預留足夠空間，勿直接執行不明來源檔案。本版未簽章，Windows 介面尚未實機驗證。

開發與測試
在 Linux 使用 B 模式打包三份相同的 3 MiB 隨機檔案，9 MiB 變成 3,145,885 bytes。
三份不同的 3 MiB 隨機檔案則為 9,437,365 bytes。兩組還原皆逐位元組相符。
FTZ3 四模式另測中文名稱、空目錄、重複和換序區塊，並拒絕 81 組異常輸入。
Windows 版已交叉編譯，尚未在 Windows 桌面操作。執行檔未簽章。
同版 Linux 7-Zip 與 Linux 編譯的 ftz.c 在四種樣本各九列還原比對通過。
FTZ2 四種設定各完成 140 組還原測試，另通過 140 組 FTZ1 還原測試並拒絕 592 個損壞輸入。此為實驗版。
engine 內的 7-Zip 26.07 x64 元件 © Igor Pavlov，來自 https://www.7-zip.org/
隨附原始碼、License.txt、LGPL.txt。介面與 FTZ 原始碼在本目錄。
Build with Zig 0.13 from this directory
zig cc -target x86_64-windows-gnu lab.c -o FTCompress.exe -lcomdlg32 -lshell32 -lgdi32 -luser32 -lpsapi -O2 -s -Wl,--subsystem,windows
zig cc -target x86_64-windows-gnu ftz.c -municode -O2 -s -o engine/ftz.exe
Optional FTZ tests with Python 3
python test.py engine/ftz.exe
python test_tree.py engine/ftz.exe

FTZ command line examples
engine\ftz.exe a demo.log demo.log.ftz B
engine\ftz.exe m archive.ftz A folder1 folder2 sample.bin
engine\ftz.exe t archive.ftz
engine\ftz.exe x archive.ftz new_folder
單檔的 x 指令最後一項是輸出檔名。FTZ3 的 x 指令最後一項是尚未建立的資料夾名稱。
