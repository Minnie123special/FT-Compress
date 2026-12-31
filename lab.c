#define UNICODE
#define _UNICODE
#include <windows.h>
#include <psapi.h>
#include <commdlg.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#define N 6
#define MSGROW (WM_APP+1)
#define DONE (WM_APP+2)
typedef unsigned long long U;
typedef struct{U size;double a,x,cpu,ram;int ok;} Row;
static Row rows[N];
static WCHAR *names[]={L"ZIP   快速",L"ZIP   極限",L"7z   快速",L"7z   極限",L"7z   PPMd",L"FTZ   實驗"};
static WCHAR *opts[]={L"-tzip -mx=1",L"-tzip -mx=9",L"-t7z -mx=1",L"-t7z -mx=9 -md=32m",L"-t7z -m0=PPMd -mmem=32m",L""};
static WCHAR *ext[]={L"zip",L"zip",L"7z",L"7z",L"7z",L"ftz"};
static WCHAR file[300],dir[300],status[600]=L"拖入檔案，先試跑，再選擇適合的模式。",result[600];
static HWND win,buttons[7];
static HFONT font[3];
static int busy,action,sel=2,folder,best=-1,fast=-1;
static U total;
static volatile LONG stop;
static const COLORREF bg=0x24180f, mint=0xcaf25a, white=0xfff7ef, muted=0xd1b9a4, panel=0x402c1d;
static void box(HDC dc,RECT r,COLORREF color){
 HBRUSH brush=CreateSolidBrush(color);FillRect(dc,&r,brush);DeleteObject(brush);
}
static void label(HDC dc,RECT r,LPCWSTR s,int f,COLORREF color,UINT flags){
 SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);SelectObject(dc,font[f]);
 DrawTextW(dc,s,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|flags);
}
static U sizeOf(WCHAR*p){
 WIN32_FILE_ATTRIBUTE_DATA d;
 if(!GetFileAttributesExW(p,GetFileExInfoStandard,&d))return ~0ULL;
 return ((U)d.nFileSizeHigh<<32)|d.nFileSizeLow;
}
static int same(WCHAR*p,WCHAR*q){
 FILE*a=_wfopen(p,L"rb"),*b=_wfopen(q,L"rb");int ok=0;
 static char x[65536],y[65536];
 if(a&&b)while(!stop){
 size_t n=fread(x,1,sizeof x,a);
 if(n!=fread(y,1,sizeof y,b)||memcmp(x,y,n))break;
 if(!n){ok=!ferror(a)&&!ferror(b);break;}}
 if(a)fclose(a);if(b)fclose(b);return ok;
}
static U ticks(FILETIME t){return ((U)t.dwHighDateTime<<32)|t.dwLowDateTime;}
static int launch(int kind,WCHAR*cwd,WCHAR*args,Row*r,double*ms){
 WCHAR exe[400],cmd[2200];swprintf(exe,400,L"%ls\\%ls.exe",dir,kind==2?L"7zG":kind?L"ftz":L"7z");
 swprintf(cmd,2200,L"\"%ls\" %ls",exe,args);
 STARTUPINFOW si={0};si.cb=sizeof si;PROCESS_INFORMATION pi={0};
 LARGE_INTEGER f,t,u;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&t);
 if(stop||!CreateProcessW(exe,cmd,NULL,NULL,FALSE,kind==2?0:CREATE_NO_WINDOW,NULL,cwd,&si,&pi))return 0;
 CloseHandle(pi.hThread);
 while(WaitForSingleObject(pi.hProcess,40)==WAIT_TIMEOUT)if(stop&&kind!=2){
 TerminateProcess(pi.hProcess,255);WaitForSingleObject(pi.hProcess,INFINITE);break;}
 QueryPerformanceCounter(&u);
 if(r){
 *ms=(u.QuadPart-t.QuadPart)*1000.0/f.QuadPart;
 PROCESS_MEMORY_COUNTERS m={0};m.cb=sizeof m;
 if(GetProcessMemoryInfo(pi.hProcess,&m,sizeof m)&&m.PeakWorkingSetSize>r->ram)r->ram=(double)m.PeakWorkingSetSize;
 FILETIME a,b,c,d;if(GetProcessTimes(pi.hProcess,&a,&b,&c,&d))r->cpu+=(ticks(c)+ticks(d))/10000.0;}
 DWORD rc=1;GetExitCodeProcess(pi.hProcess,&rc);CloseHandle(pi.hProcess);return rc==0;
}
static int run(int i,int pack,WCHAR*cwd,WCHAR*src,WCHAR*dest,Row*r){
 WCHAR args[1800];
 if(i==5)swprintf(args,1800,L"%lc \"%ls\" \"%ls\"",pack?L'a':L'x',src,dest);
 else if(pack)swprintf(args,1800,L"a -y -mmt=2 %ls -- \"%ls\" \"%ls\"",opts[i],dest,src);
 else swprintf(args,1800,L"x -y -o\"%ls\" -- \"%ls\"",dest,src);
 return launch(i==5,cwd,args,r,r?(pack?&r->a:&r->x):NULL);
}
static int sample(WCHAR*p){
 FILE*a=_wfopen(file,L"rb"),*b=_wfopen(p,L"wb");int ok=0;
 static char buf[65536];
 if(a&&b){
 U sz=sizeOf(file);int parts=sz>16777216?4:1;ok=sz!=~0ULL;
 for(int i=0;i<parts&&ok;i++){
 U left=parts==1?sz:4194304;
 if(_fseeki64(a,parts==1?0:((sz-left)/3)*i,SEEK_SET))ok=0;
 while(left&&ok&&!stop){
 size_t n=left>sizeof buf?sizeof buf:(size_t)left;
 if(fread(buf,1,n,a)!=n||fwrite(buf,1,n,b)!=n)ok=0;
 left-=n;
 }}}
 if(a)fclose(a);if(b&&fclose(b))ok=0;return ok&&!stop;
}
static void bench(void){
 WCHAR root[300],tmp[400],src[500],arc[500],back[500],out[500];
 DWORD len=GetTempPathW(260,root);
 wcscpy(result,L"無法建立暫存檔，請檢查磁碟空間與路徑。");
 if(!len||len>190)return;
 swprintf(tmp,400,L"%lsFT-%lu-%llu",root,GetCurrentProcessId(),GetTickCount64());
 if(!CreateDirectoryW(tmp,NULL))return;
 swprintf(src,500,L"%ls\\sample.bin",tmp);
 swprintf(out,500,L"%ls\\restore",tmp);swprintf(back,500,L"%ls\\sample.bin",out);
 if(sample(src)&&CreateDirectoryW(out,NULL)){
 U n=sizeOf(src);int count=0;
 for(int i=0;i<N&&!stop;i++){
 Row r={0};SendMessageW(win,MSGROW,i,0);
 swprintf(arc,500,L"%ls\\test%d.%ls",tmp,i,ext[i]);
 if(run(i,1,tmp,src,arc,&r)&&run(i,0,tmp,arc,i==5?back:out,&r)&&same(src,back)){
 r.size=sizeOf(arc);r.ok=r.size!=~0ULL;count+=r.ok;}
 DeleteFileW(back);DeleteFileW(arc);
 SendMessageW(win,MSGROW,i,(LPARAM)&r);
 }
 swprintf(result,600,L"%d / 6 通過逐位元組驗證   ·   測試量 %.2f MiB   ·   %ls",count,n/1048576.0,n?L"點選表格切換模式，負值表示檔案變大。":L"空檔沒有節省率。");
 RemoveDirectoryW(out);
 }
 DeleteFileW(src);RemoveDirectoryW(tmp);
}
static DWORD WINAPI worker(void*unused){
 WCHAR parent[300],dest[500],args[1700],base[300];wcscpy(parent,file);
 WCHAR*s=wcsrchr(parent,L'\\');wcscpy(base,s+1);if(s==parent+2)s[1]=0;else *s=0;
 wcscpy(result,L"操作失敗或取消，請檢查引擎、權限、空間與檔案格式。");
 if(action==1)bench();
 else if(action==4){
 swprintf(args,1700,L"a -ad -- \"%ls.7z\" \"%ls\"",file,base);
 if(launch(2,parent,args,NULL,NULL))wcscpy(result,L"進階壓縮完成，請查看指定的輸出位置。");
 }else{
 int custom=action==3&&wcslen(base)>4&&!_wcsicmp(base+wcslen(base)-4,L".ftz");
 for(int i=1;i<=9999;i++){
 WCHAR suffix[32]=L"";
 if(i>1)swprintf(suffix,32,L" (%d)",i);
 swprintf(dest,500,L"%ls%ls.%ls",file,suffix,action==2?ext[sel]:L"unpacked");
 if(wcslen(dest)>240){wcscpy(result,L"路徑太長，請移至較短的位置。");break;}
 if(GetFileAttributesW(dest)!=INVALID_FILE_ATTRIBUTES)continue;
 int ok=0;
 if(action==2){
 if(GetLastError()!=ERROR_FILE_NOT_FOUND)break;
 ok=run(sel,1,parent,base,dest,NULL);
 }else{
 if(!CreateDirectoryW(dest,NULL))break;
 if(custom){
 base[wcslen(base)-4]=0;
 WCHAR path[600];swprintf(path,600,L"%ls\\%ls",dest,base);
 if(wcslen(path)<259)ok=run(5,0,parent,file,path,NULL);
 }else{
 swprintf(args,1700,L"x -aou -o\"%ls\" -- \"%ls\"",dest,file);
 ok=launch(2,parent,args,NULL,NULL);}
 }
 if(ok)swprintf(result,600,L"完成   ·   %ls",dest);
 else wcscpy(result,L"未完成，可能留下部分輸出。請檢查可用空間、格式、路徑及密碼。");
 break;
 }}
 PostMessageW(win,DONE,0,0);return 0;
}
static void refresh(void){
 for(int i=0;i<7;i++){
 int on=!busy&&(i==0||(*file&&(i==4||(!folder||(i==2&&sel!=5)))));
 if(i==5)on=busy&&action==1&&!stop;
 if(i==6)on=!busy&&best>=0;
 EnableWindow(buttons[i],on);}
 InvalidateRect(win,NULL,FALSE);
}
static void reset(void){memset(rows,0,sizeof rows);best=fast=-1;}
static void choose(WCHAR*p){
 WCHAR path[300];DWORD n=GetFullPathNameW(p,300,path,NULL);
 DWORD a=n&&n<230?GetFileAttributesW(path):INVALID_FILE_ATTRIBUTES;
 if(a==INVALID_FILE_ATTRIBUTES||n<4||!wcsrchr(path,L'\\')||!path[n-1]||path[n-1]==L'\\'){
 MessageBoxW(win,L"請選取路徑短於 230 字元的檔案或資料夾。",L"FT Compress",0);return;}
 wcscpy(file,path);folder=!!(a&FILE_ATTRIBUTE_DIRECTORY);reset();
 if(folder&&sel==5)sel=2;
 total=folder?0:sizeOf(file);
 wcscpy(status,folder?L"資料夾可直接壓縮。效能測試與 FTZ 限單一檔案。":L"開始比較會測試六種設定，超過 16 MiB 時從四個位置取樣。");refresh();
}
static void save(void){
 WCHAR p[260]=L"FT-results.csv";OPENFILENAMEW of={0};of.lStructSize=sizeof of;of.hwndOwner=win;
 of.lpstrFile=p;of.nMaxFile=260;of.lpstrFilter=L"CSV\0*.csv\0";of.lpstrDefExt=L"csv";of.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR;
 if(!GetSaveFileNameW(&of))return;
 if(!_wcsicmp(file,p))return;
 FILE*f=_wfopen(p,L"wb");if(!f){MessageBoxW(win,L"無法寫入檔案。",L"CSV",0);return;}
 fprintf(f,"method,input_bytes,sample_bytes,packed_bytes,pack_ms,unpack_ms,cpu_ms,peak_MiB,verified\r\n");
 char*id[]={"zip1","zip9","7z1","7z9","ppmd32","ftz1"};
 for(int i=0;i<N;i++){Row r=rows[i];fprintf(f,"%s,%llu,%llu,%llu,%.3f,%.3f,%.3f,%.3f,%d\r\n",id[i],total,total>16777216?16777216:total,r.size,r.a,r.x,r.cpu,r.ram/1048576,r.ok==1);}
 if(fclose(f))MessageBoxW(win,L"寫入失敗。",L"CSV",0);
}
static void paint(HWND h){
 PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
 box(dc,(RECT){0,0,820,602},bg);
 label(dc,(RECT){24,7,430,62},L"FT Compress",2,white,0);
 label(dc,(RECT){430,9,796,62},L"實驗室    /    LAB   01     •     離線",0,mint,DT_RIGHT);
 box(dc,(RECT){24,66,660,122},panel);
 label(dc,(RECT){40,66,644,122},*file?file:L"將檔案或資料夾拖到這裡",1,white,DT_PATH_ELLIPSIS);
 label(dc,(RECT){24,130,796,165},status,0,mint,DT_PATH_ELLIPSIS);
 WCHAR*headers[]={L"壓縮設定",L"節省",L"壓縮 ms",L"解壓 ms",L"CPU ms",L"RAM MiB",L"驗證"};
 int x[]={34,186,295,392,489,590,693,786};
 for(int j=0;j<7;j++)label(dc,(RECT){x[j],169,x[j+1]-6,201},headers[j],0,muted,j?DT_RIGHT:0);
 for(int i=0;i<N;i++){
 int y=202+40*i;Row r=rows[i];WCHAR v[7][60]={0};
 box(dc,(RECT){24,y,796,y+38},i==sel?0x493d1d:i%2?bg:panel);
 if(i==sel)box(dc,(RECT){24,y,28,y+38},mint);
 wcscpy(v[0],names[i]);for(int j=1;j<7;j++)wcscpy(v[j],L"—");
 if(r.ok==1){
 if(total)swprintf(v[1],60,L"%.2f%%",100-100.0*r.size/(total>16777216?16777216:total));
 swprintf(v[2],60,L"%.1f",r.a);swprintf(v[3],60,L"%.1f",r.x);swprintf(v[4],60,L"%.1f",r.cpu);
 if(r.ram)swprintf(v[5],60,L"%.1f",r.ram/1048576);
 wcscpy(v[6],L"通過");}
 else if(r.ok<0)wcscpy(v[6],r.ok==-2?L"執行中":L"失敗");
 for(int j=0;j<7;j++)label(dc,(RECT){x[j],y,x[j+1]-6,y+38},v[j],0,(j==0&&sel==i)||(j==1&&best==i)||(j==2&&fast==i)||(j==6&&r.ok==1)?mint:white,j?DT_RIGHT:0);
 }
 WCHAR info[300];if(best>=0)swprintf(info,300,L"最小   %ls       /       壓縮最快   %ls       /       已選   %ls",names[best],names[fast],names[sel]);
 else swprintf(info,300,L"已選   %ls     ·     點選表格切換模式，壓縮與解壓會處理完整檔案。",names[sel]);
 label(dc,(RECT){24,448,796,486},info,0,white,0);
 label(dc,(RECT){24,553,796,590},L"輸出至原檔旁  ·  密碼設定請用進階壓縮  ·  FTZ 為實驗格式，請保留原檔",0,muted,0);
 EndPaint(h,&ps);
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_DROPFILES:{
 HDROP d=(HDROP)w;WCHAR p[300];
 if(!busy&&DragQueryFileW(d,0xffffffff,NULL,0)==1&&DragQueryFileW(d,0,NULL,0)<300){
 DragQueryFileW(d,0,p,300);choose(p);}
 else MessageBoxW(h,L"請等候目前操作結束，每次拖入一個檔案或資料夾。",L"FT",0);
 DragFinish(d);return 0;}
 case WM_LBUTTONDOWN:{
 int y=HIWORD(l);if(!busy&&y>=202&&y<442&&LOWORD(l)>=24&&LOWORD(l)<796){sel=(y-202)/40;refresh();}return 0;}
 case WM_COMMAND:{
 int k=LOWORD(w)-10;if(k<0||k>6||HIWORD(w)!=BN_CLICKED||!IsWindowEnabled(buttons[k]))return 0;
 if(k==5){InterlockedExchange(&stop,1);wcscpy(status,L"正在停止測試…");refresh();return 0;}
 if(busy)return 0;
 if(!k){
 WCHAR p[260]={0};OPENFILENAMEW of={0};of.lStructSize=sizeof of;of.hwndOwner=h;
 of.lpstrFile=p;of.nMaxFile=260;of.lpstrFilter=L"所有檔案\0*.*\0";of.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
 if(GetOpenFileNameW(&of))choose(p);return 0;}
 if(k==6){save();return 0;}
 if(k==1){reset();total=sizeOf(file);}
 action=k;busy=1;InterlockedExchange(&stop,0);wcscpy(status,k==1?L"準備測試資料…":L"處理中，請等候完成…");refresh();
 HANDLE t=CreateThread(NULL,0,worker,NULL,0,NULL);
 if(t)CloseHandle(t);else{busy=0;wcscpy(status,L"無法啟動工作。");refresh();}return 0;}
 case MSGROW:
 if(l){
 rows[w]=*(Row*)l;if(!rows[w].ok)rows[w].ok=-1;
 else{if(best<0||rows[w].size<rows[best].size)best=w;
 if(fast<0||rows[w].a<rows[fast].a)fast=w;}
 }else{rows[w].ok=-2;swprintf(status,600,L"比較中   %d / 6     ·     %ls",(int)w+1,names[w]);}
 refresh();return 0;
 case DONE:busy=0;if(action==1&&best>=0)sel=best;
 wcscpy(status,stop?L"已停止，保留完成的測試結果。":result);refresh();return 0;
 case WM_DRAWITEM:{
 DRAWITEMSTRUCT *di=(void*)l;BOOL off=di->itemState&ODS_DISABLED;
 WCHAR name[80];GetWindowTextW(di->hwndItem,name,80);BOOL primary=di->CtlID==11&&!off;
 box(di->hDC,di->rcItem,di->itemState&ODS_SELECTED?muted:primary?mint:panel);
 label(di->hDC,di->rcItem,name,1,off?0x927865:primary?bg:white,DT_CENTER);
 if(di->itemState&ODS_FOCUS)DrawFocusRect(di->hDC,&di->rcItem);return TRUE;}
 case WM_PAINT:paint(h);return 0;
 case WM_CLOSE:if(busy){MessageBoxW(h,L"請先停止比較或等候工作完成。",L"FT",0);return 0;}break;
 case WM_DESTROY:PostQuitMessage(0);return 0;}
 return DefWindowProcW(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE prev,LPSTR args,int show){
 DWORD len=GetModuleFileNameW(NULL,dir,260);if(!len||len>=245)return 1;
 wcscpy(wcsrchr(dir,L'\\'),L"\\engine");
 WNDCLASSW wc={0};wc.hInstance=inst;wc.lpfnWndProc=proc;wc.lpszClassName=L"FTLab";wc.hCursor=LoadCursor(NULL,IDC_ARROW);RegisterClassW(&wc);
 DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
 RECT rect={0,0,820,602};AdjustWindowRect(&rect,style,FALSE);
 win=CreateWindowW(wc.lpszClassName,L"FT Compress   /   壓縮實驗室",style,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,NULL,NULL,inst,NULL);
 if(!win)return 1;
 for(int i=0;i<3;i++)font[i]=CreateFontW(i==2?-32:i?-17:-15,0,0,0,i?700:400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft JhengHei UI");
 LPCWSTR titles[]={L"選擇檔案",L"開始比較",L"壓縮",L"解壓縮",L"進階壓縮",L"停止比較",L"匯出 CSV"};
 for(int i=0;i<7;i++)buttons[i]=CreateWindowW(L"BUTTON",titles[i],WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,i?24+130*(i-1):672,i?496:66,i?122:124,i?48:56,win,(HMENU)(INT_PTR)(10+i),inst,NULL);
 DragAcceptFiles(win,TRUE);refresh();ShowWindow(win,show);
 int n;LPWSTR *av=CommandLineToArgvW(GetCommandLineW(),&n);if(av&&n==2)choose(av[1]);LocalFree(av);
 MSG msg;while(GetMessageW(&msg,NULL,0,0)>0)if(!IsDialogMessageW(win,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}return 0;
}
