FT Compress   |   壓縮實驗室 0.1   |   Windows 10 / 11 x64

快速開始
1. 用 Windows「全部解壓縮」解到短路徑。保留 engine 資料夾，開啟 FTCompress.exe。
2. 把 demo.log 拖進視窗，按「開始比較」。等候六列完成。這是模擬遊戲日誌。
3. 程式會選取通過驗證且體積最小的一列。也可點選任一列，按「壓縮」處理完整原檔。
4. 把產生的壓縮檔拖入，按「解壓縮」。輸出在原檔旁的 .unpacked 資料夾。
5. 改用自己的 JAR、MP4、地圖檔或文字檔比較。每次更換檔案前可匯出 CSV。
   建議同一檔跑三次，保留中間值。所有節省率都小於等於零時，保留原檔最省空間。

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
FTZ1 是本版自訂單檔格式，分成 1 MiB 區塊。每區比較原樣、LZ 片段複製、逐位元組差分再做 LZ。
FTZ 使用累積 CRC 檢查意外損壞，不含加密、原檔名或時間戳。請保留 .ftz 副檔名及解碼器。
每次可拖入一個檔案或資料夾。資料夾可選 ZIP / 7z，效能比較及 FTZ 僅支援單檔。
進階壓縮呼叫 7-Zip 圖形介面，支援密碼及其他參數。請選擇新檔名，避免更新已有的壓縮檔。
一般解壓交由 7-Zip，包含 ZIP、7z、RAR 等。分卷請放在一起並選第一卷。FTZ 由專屬程式解開。
如果資料夾按鈕無法使用，請改選 ZIP 或 7z。超過 229 字元的輸入路徑請先縮短。
比較過程會在使用者暫存目錄寫入未加密樣本，結束後嘗試清除。中途強制關閉可能殘留資料。
僅比較作業支援主視窗停止按鈕。正式作業請等候完成，出錯後可能留有不完整輸出。
請預留足夠空間，勿直接執行不明來源檔案。本版未簽章，Windows 介面尚未實機驗證。

開發與測試
同版 Linux 7-Zip 與 Linux 編譯的 ftz.c 在四種樣本各六列還原比對通過。
FTZ 另做 135 個案例，含空檔、跨區塊、隨機資料、拒絕覆寫及損壞檢測。此為實驗版。
engine 內的 7-Zip 26.07 x64 元件 © Igor Pavlov，來自 https://www.7-zip.org/
隨附原始碼、License.txt、LGPL.txt。介面與 FTZ 原始碼在本目錄。
Build with Zig 0.13 from this directory
zig cc -target x86_64-windows-gnu lab.c -o FTCompress.exe -lcomdlg32 -lshell32 -lgdi32 -luser32 -lpsapi -O2 -s -Wl,--subsystem,windows
zig cc -target x86_64-windows-gnu ftz.c -municode -O2 -s -o engine/ftz.exe
Optional FTZ tests with Python 3
python test.py engine/ftz.exe
