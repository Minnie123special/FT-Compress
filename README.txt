FT Compress 0.4.3

Windows 10 / 11 x64 繁體中文免安裝版。先解開整個程式包，再開啟 FTCompress.exe，保留旁邊的 engine 資料夾。

壓縮

勾選檔案或資料夾，按「壓縮」。格式選單每次預選 ZIP，按 Enter 確認即可。也可改選 7z 或 FTZ A–D。按取消不會建立檔案。每次確認只執行選定的壓縮工作。

成品放在原檔旁。單一來源會附加副檔名，多選時預設為 FT-Pack.zip，已存在則加上編號。請保留原檔直到確認成品可用。

解壓縮

選取一個壓縮檔，按「解壓縮」。程式會直接還原到旁邊新的 .unpacked 資料夾。加密檔可能要求密碼。請勿執行來路不明的檔案。

右鍵選單

清單內按右鍵或點「⋯」即可操作。若要加入 Windows 檔案總管，請先固定程式位置，再到右上角「☰」→「Windows 右鍵選單」確認。若裝過舊版，先移除舊選單，再從新版加入。系統選單一次支援一個檔案或資料夾。

格式與限制

ZIP 為標準壓縮。7z 適合支援此格式的收件人。FTZ 為實驗格式，A 偏重體積、B 偏重速度、C 偏重還原、D 適合影音。FTZ 單檔使用 FTZ2，資料夾與多選使用 FTZ3，仍可讀取 FTZ1。FTZ 不支援加密。進階需求可在「☰」選擇「進階壓縮」。

操作提示
一次可選同一個資料夾中的 100 項。雙擊資料夾進入，按住 Ctrl 或 Shift 多選。Ctrl+L 輸入路徑，Ctrl+F 搜尋目前資料夾，F5 重新整理，Alt+左或右切換瀏覽紀錄。
Windows 11 若看不到右鍵選項，可用「顯示其他選項」。選單僅套用到目前帳號，移動或刪除程式前請移除。
FTZ3 保留目錄、空資料夾和內容，不保留權限及修改時間，不支援重解析點。

engine 內的 7-Zip 26.07 x64 元件 © Igor Pavlov，來自 https://www.7-zip.org/
隨附原始碼、License.txt、LGPL.txt。介面與 FTZ 原始碼在本目錄。
Build with Zig 0.13 from this directory
zig cc -target x86_64-windows-gnu lab.c -o FTCompress.exe -lcomdlg32 -lshell32 -lgdi32 -luser32 -lpsapi -ladvapi32 -lcomctl32 -lole32 -luuid -lshlwapi -O2 -s -Wl,--subsystem,windows
zig cc -target x86_64-windows-gnu ftz.c -municode -O2 -s -o engine/ftz.exe
Optional FTZ tests with Python 3
python test.py engine/ftz.exe
python test_tree.py engine/ftz.exe
python test_windows.py FTCompress.exe

FTZ command line examples
engine\ftz.exe a demo.log demo.log.ftz B
engine\ftz.exe m archive.ftz A folder1 folder2 sample.bin
engine\ftz.exe t archive.ftz
engine\ftz.exe x archive.ftz new_folder
單檔的 x 指令最後一項是輸出檔名。FTZ3 的 x 指令最後一項是尚未建立的資料夾名稱。
