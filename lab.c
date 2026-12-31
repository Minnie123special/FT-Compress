#define UNICODE
#define _UNICODE
#include <windows.h>
#include <psapi.h>
#include <commdlg.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#include "header.h"
#define N 9
#define MAX_PICK 100
static WCHAR picked[MAX_PICK][260],caption[600];
static int pickCount;
static int input_version;
static FtzHeader meta;
#define MSGROW (WM_APP+1)
#define DONE (WM_APP+2)
typedef unsigned long long U;
typedef struct{U size;double a,x,cpu,ram;int ok;} Row;
static Row rows[N];
static WCHAR *names[]={L"ZIP   快速",L"ZIP   極限",L"7z   快速",L"7z   極限",L"7z   PPMd",L"FTZ A   體積優先",L"FTZ B   快速壓縮",L"FTZ C   快速還原",L"FTZ D   影音無損"};
static WCHAR *opts[]={L"-tzip -mx=1",L"-tzip -mx=9",L"-t7z -mx=1",L"-t7z -mx=9 -md=32m",L"-t7z -m0=PPMd -mmem=32m",L"A",L"B",L"C",L"D"};
static WCHAR *ext[]={L"zip",L"zip",L"7z",L"7z",L"7z",L"ftz",L"ftz",L"ftz",L"ftz"};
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
 WCHAR exe[400],cmd[32000];swprintf(exe,400,L"%ls\\%ls.exe",dir,kind==2?L"7zG":kind?L"ftz":L"7z");
 swprintf(cmd,32000,L"\"%ls\" %ls",exe,args);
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
 if(i>=5)swprintf(args,1800,L"%lc \"%ls\" \"%ls\" %ls",pack?L'a':L'x',src,dest,pack?opts[i]:L"");
 else if(pack)swprintf(args,1800,L"a -y -mmt=2 %ls -- \"%ls\" \"%ls\"",opts[i],dest,src);
 else swprintf(args,1800,L"x -y -o\"%ls\" -- \"%ls\"",dest,src);
 return launch(i>=5,cwd,args,r,r?(pack?&r->a:&r->x):NULL);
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
 if(run(i,1,tmp,src,arc,&r)&&run(i,0,tmp,arc,i>=5?back:out,&r)&&same(src,back)){
 r.size=sizeOf(arc);r.ok=r.size!=~0ULL;count+=r.ok;}
 DeleteFileW(back);DeleteFileW(arc);
 SendMessageW(win,MSGROW,i,(LPARAM)&r);
 }
 swprintf(result,600,L"%d / 9 通過逐位元組驗證   ·   測試量 %.2f MiB   ·   %ls",count,n/1048576.0,n?L"點選表格切換模式，負值表示檔案變大。":L"空檔沒有節省率。");
 RemoveDirectoryW(out);
 }
 DeleteFileW(src);RemoveDirectoryW(tmp);
}
static int multiPack(WCHAR *parent,WCHAR *dest){
 WCHAR args[28000];
 if(sel>=5)swprintf(args,28000,L"m \"%ls\" %ls",dest,opts[sel]);
 else swprintf(args,28000,L"a -y -mmt=2 %ls -- \"%ls\"",opts[sel],dest);
 for(int i=0;i<pickCount;i++){
  WCHAR *name=wcsrchr(picked[i],L'\\')+1;
  wcscat(args,L" \"");wcscat(args,sel>=5?picked[i]:name);wcscat(args,L"\"");
 }
 return launch(sel>=5,parent,args,NULL,NULL);
}
static DWORD WINAPI worker(void*unused){
 WCHAR parent[300],dest[500],args[1700],base[300];wcscpy(parent,file);
 WCHAR*s=wcsrchr(parent,L'\\');wcscpy(base,s+1);if(s==parent+2)s[1]=0;else *s=0;
 wcscpy(result,L"操作失敗或取消，請檢查引擎、權限、空間與檔案格式。");
 ULARGE_INTEGER space;
 if(action==3&&input_version>=2&&GetDiskFreeSpaceExW(parent,&space,NULL,NULL)&&space.QuadPart<meta.size){
  wcscpy(result,L"磁碟可用空間少於 FTZ 標示的還原大小。請移至空間足夠的磁碟。");
  PostMessageW(win,DONE,0,0);return 0;
 }
 if(action==1)bench();
 else if(action==5){
 swprintf(args,1700,L"t \"%ls\"",file);
 int ok=launch(1,parent,args,NULL,NULL);
 wcscpy(result,ok?L"FTZ 完整性檢查通過，未寫出還原檔。":L"檢查失敗，壓縮檔可能不完整或引擎無法執行。");
 }else if(action==4){
 swprintf(args,1700,L"a -ad -- \"%ls.7z\" \"%ls\"",file,base);
 if(launch(2,parent,args,NULL,NULL))wcscpy(result,L"進階壓縮完成，請查看指定的輸出位置。");
 }else{
 int custom=action==3&&input_version>0;
 for(int i=1;i<=9999;i++){
 WCHAR suffix[32]=L"";
 if(i>1)swprintf(suffix,32,L" (%d)",i);
 if(pickCount>1)swprintf(dest,500,L"%ls%lsFT-Pack%ls.%ls",parent,parent[wcslen(parent)-1]==L'\\'?L"":L"\\",suffix,ext[sel]);
 else swprintf(dest,500,L"%ls%ls.%ls",file,suffix,action==2?ext[sel]:L"unpacked");
 if(wcslen(dest)>240){wcscpy(result,L"路徑太長，請移至較短的位置。");break;}
 if(GetFileAttributesW(dest)!=INVALID_FILE_ATTRIBUTES)continue;
 int ok=0;
 if(action==2){
 if(GetLastError()!=ERROR_FILE_NOT_FOUND)break;
 ok=folder?multiPack(parent,dest):run(sel,1,parent,base,dest,NULL);
 }else if(input_version==3){
 ok=run(5,0,parent,file,dest,NULL);
 }else{
 if(!CreateDirectoryW(dest,NULL))break;
 if(custom){
 size_t bl=wcslen(base);
 if(bl>4&&!_wcsicmp(base+bl-4,L".ftz"))base[bl-4]=0;
 else wcscpy(base,L"restored.bin");
 if(!*base||base[wcslen(base)-1]==L'.'||base[wcslen(base)-1]==L' '||wcslen(base)+wcslen(dest)+2>=259)wcscpy(base,L"restored.bin");
 WCHAR path[600];swprintf(path,600,L"%ls\\%ls",dest,base);
 if(wcslen(path)<259)ok=run(5,0,parent,file,path,NULL);
 }else{
 swprintf(args,1700,L"x -aou -o\"%ls\" -- \"%ls\"",dest,file);
 ok=launch(2,parent,args,NULL,NULL);}
 }
 if(ok&&action==2&&sel>=5){
  FtzHeader h={0};FILE *arc=_wfopen(dest,L"rb");
  if(arc){read_header(arc,&h);fclose(arc);}
  if(h.size)swprintf(result,600,L"FTZ%d %ls   ·   節省 %.2f%%   ·   %ls",h.version,opts[sel],100-100.0*sizeOf(dest)/h.size,dest);
  else swprintf(result,600,L"完成   ·   %ls",dest);
 }
 else if(ok)swprintf(result,600,L"完成   ·   %ls",dest);
 else if(action==2&&folder&&sel>=5)wcscpy(result,L"無法封裝。請檢查空間、路徑、同名項目或連結，並關閉使用中的檔案。");
 else wcscpy(result,L"未完成，可能留下部分輸出。請檢查可用空間、格式、路徑及密碼。");
 break;
 }}
 PostMessageW(win,DONE,0,0);return 0;
}
static void refresh(void){
 for(int i=0;i<7;i++){
 int on=!busy&&(i==0||(*file&&(!folder||i==2||(i==4&&pickCount==1))));
 if(i==3&&input_version<0)on=0;
 if(i==5){
 on=busy?(action==1&&!stop):input_version>0;
 SetWindowTextW(buttons[i],busy&&action==1?L"停止比較":L"驗證 FTZ");
 }
 if(i==6)on=!busy&&best>=0;
 EnableWindow(buttons[i],on);}
 InvalidateRect(win,NULL,FALSE);
}
static void reset(void){memset(rows,0,sizeof rows);best=fast=-1;}
static void chooseMany(WCHAR **paths,int count){
 if(count<1||count>MAX_PICK){MessageBoxW(win,L"一次最多選 100 個項目。大量檔案請拖入整個資料夾。",L"FT",0);return;}
 WCHAR temp[MAX_PICK][260];
 for(int i=0;i<count;i++){
  DWORD n=GetFullPathNameW(paths[i],260,temp[i],NULL);
  if(n<4||n>=230||!wcsrchr(temp[i],L'\\')||temp[i][n-1]==L'\\'||GetFileAttributesW(temp[i])==INVALID_FILE_ATTRIBUTES){
   MessageBoxW(win,L"請選擇存在的檔案或資料夾，路徑須短於 230 字元。",L"FT",0);return;
  }
  size_t prefix=wcsrchr(temp[0],L'\\')-temp[0]+1;
  if(i&&((size_t)(wcsrchr(temp[i],L'\\')-temp[i]+1)!=prefix||_wcsnicmp(temp[0],temp[i],prefix))){
   MessageBoxW(win,L"多選時請選同一個目錄下的項目。",L"FT",0);return;
  }
 }
 WCHAR *p=temp[0];
 WCHAR path[300];DWORD n=GetFullPathNameW(p,300,path,NULL);
 DWORD a=n&&n<230?GetFileAttributesW(path):INVALID_FILE_ATTRIBUTES;
 if(a==INVALID_FILE_ATTRIBUTES||n<4||!wcsrchr(path,L'\\')||!path[n-1]||path[n-1]==L'\\'){
 MessageBoxW(win,L"請選取路徑短於 230 字元的檔案或資料夾。",L"FT Compress",0);return;}
 pickCount=count;
 for(int j=0;j<count;j++)wcscpy(picked[j],temp[j]);
 wcscpy(file,path);folder=count>1||!!(a&FILE_ATTRIBUTE_DIRECTORY);reset();
 if(count>1)swprintf(caption,600,L"已選 %d 項   ·   %ls 等",count,wcsrchr(path,L'\\')+1);
 else wcscpy(caption,file);
 if(folder&&sel<5)sel=5;
 total=folder?0:sizeOf(file);
 input_version=0;
 if(!folder){
  FILE *f=_wfopen(file,L"rb");
  if(f){input_version=read_header(f,&meta);fclose(f);}
  if(!input_version && !_wcsicmp(path+n-4,L".ftz"))input_version=-1;
 }
 if(input_version>=2)swprintf(status,600,L"FTZ%d   /   %ls   ·   原始大小 %llu B   ·   可直接驗證或解壓縮",input_version,names[meta.profile-'A'+5],(U)meta.size);
 else if(input_version==1)wcscpy(status,L"FTZ1 舊版檔案   ·   按解壓縮即可自動還原，舊版未記錄偏好。");
 else if(input_version<0)wcscpy(status,L"FTZ 檔頭損壞或版本不支援，已停用解壓縮。");
 else wcscpy(status,folder?L"FTZ A–D 自動去重並保留目錄，也可選 ZIP 或 7z。多選時輸出到同一目錄。":L"點選下方 FTZ A–D 再按壓縮，或按「開始比較」實測九種設定。");refresh();
}
static void save(void){
 WCHAR p[260]=L"FT-results.csv";OPENFILENAMEW of={0};of.lStructSize=sizeof of;of.hwndOwner=win;
 of.lpstrFile=p;of.nMaxFile=260;of.lpstrFilter=L"CSV\0*.csv\0";of.lpstrDefExt=L"csv";of.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR;
 if(!GetSaveFileNameW(&of))return;
 if(!_wcsicmp(file,p))return;
 FILE*f=_wfopen(p,L"wb");if(!f){MessageBoxW(win,L"無法寫入檔案。",L"CSV",0);return;}
 fprintf(f,"method,input_bytes,sample_bytes,packed_bytes,pack_ms,unpack_ms,cpu_ms,peak_MiB,verified\r\n");
 char*id[]={"zip1","zip9","7z1","7z9","ppmd32","ftz2_A","ftz2_B","ftz2_C","ftz2_D"};
 for(int i=0;i<N;i++){Row r=rows[i];fprintf(f,"%s,%llu,%llu,%llu,%.3f,%.3f,%.3f,%.3f,%d\r\n",id[i],total,total>16777216?16777216:total,r.size,r.a,r.x,r.cpu,r.ram/1048576,r.ok==1);}
 if(fclose(f))MessageBoxW(win,L"寫入失敗。",L"CSV",0);
}
static void paint(HWND h){
 PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
 box(dc,(RECT){0,0,820,630},bg);
 label(dc,(RECT){24,7,430,62},L"FT Compress",2,white,0);
 label(dc,(RECT){430,9,796,62},L"實驗室    /    LAB   03     •     離線",0,mint,DT_RIGHT);
 box(dc,(RECT){24,66,660,122},panel);
 label(dc,(RECT){40,66,644,122},*file?caption:L"拖入檔案或整個資料夾，支援多選",1,white,DT_PATH_ELLIPSIS);
 label(dc,(RECT){24,130,796,165},status,0,mint,DT_PATH_ELLIPSIS);
 WCHAR*headers[]={L"壓縮設定",L"節省",L"壓縮 ms",L"解壓 ms",L"CPU ms",L"RAM MiB",L"驗證"};
 int x[]={34,186,295,392,489,590,693,786};
 for(int j=0;j<7;j++)label(dc,(RECT){x[j],166,x[j+1]-6,196},headers[j],0,muted,j?DT_RIGHT:0);
 for(int i=0;i<N;i++){
 int y=198+32*i;Row r=rows[i];WCHAR v[7][60]={0};
 box(dc,(RECT){24,y,796,y+30},i==sel?0x493d1d:i%2?bg:panel);
 if(i==sel)box(dc,(RECT){24,y,28,y+30},mint);
 wcscpy(v[0],names[i]);for(int j=1;j<7;j++)wcscpy(v[j],L"—");
 if(r.ok==1){
 if(total)swprintf(v[1],60,L"%.2f%%",100-100.0*r.size/(total>16777216?16777216:total));
 swprintf(v[2],60,L"%.1f",r.a);swprintf(v[3],60,L"%.1f",r.x);swprintf(v[4],60,L"%.1f",r.cpu);
 if(r.ram)swprintf(v[5],60,L"%.1f",r.ram/1048576);
 wcscpy(v[6],L"通過");}
 else if(r.ok<0)wcscpy(v[6],r.ok==-2?L"執行中":L"失敗");
 for(int j=0;j<7;j++)label(dc,(RECT){x[j],y,x[j+1]-6,y+30},v[j],0,(j==0&&sel==i)||(j==1&&best==i)||(j==2&&fast==i)||(j==6&&r.ok==1)?mint:white,j?DT_RIGHT:0);
 }
 WCHAR info[300];
 if(input_version>0&&best<0){
  wcscpy(info,L"還原模式由檔頭決定。上方表格僅用於重新壓縮或比較。");
 }else if(sel>=5&&best<0){
  const WCHAR *tips[]={L"A   比較原始資料和四種差分，逐區塊選最小結果。",L"B   只跑一次 LZ，優先減少壓縮時間。",L"C   直接儲存或填滿單一值，方便快速還原，通常較大。",L"D   先抽樣，已壓縮的影音可略過耗時搜尋。保留原始畫質與音質。"};
  wcscpy(info,tips[sel-5]);
 }else if(best>=0)swprintf(info,300,L"最小   %ls       /       壓縮最快   %ls       /       已選   %ls",names[best],names[fast],names[sel]);
 else swprintf(info,300,L"已選   %ls     ·     點選表格切換模式，壓縮與解壓會處理完整檔案。",names[sel]);
 label(dc,(RECT){24,490,796,527},info,0,white,0);
 label(dc,(RECT){24,582,796,620},L"單檔使用 FTZ2   ·   多檔與資料夾使用 FTZ3 自動去重   ·   按 A–D 切換偏好",0,muted,0);
 EndPaint(h,&ps);
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_DROPFILES:{
 HDROP d=(HDROP)w;WCHAR list[MAX_PICK][260],*paths[MAX_PICK];
 UINT count=DragQueryFileW(d,0xffffffff,NULL,0);
 if(!busy){
  if(count<=MAX_PICK)for(UINT i=0;i<count;i++){
   paths[i]=list[i];list[i][0]=0;
   if(DragQueryFileW(d,i,NULL,0)<260)DragQueryFileW(d,i,list[i],260);
  }
  chooseMany(paths,(int)count);
 }
 DragFinish(d);return 0;}
 case WM_KEYDOWN:
 if(!busy && w>='A' && w<='D'){sel=5+(int)w-'A';refresh();return 0;}break;
 case WM_LBUTTONDOWN:{
 int y=HIWORD(l);if(!busy&&y>=198&&y<486&&LOWORD(l)>=24&&LOWORD(l)<796){int clicked=(y-198)/32;sel=clicked;refresh();}return 0;}
 case WM_COMMAND:{
 int k=LOWORD(w)-10;if(k<0||k>6||HIWORD(w)!=BN_CLICKED||!IsWindowEnabled(buttons[k]))return 0;
 if(k==5&&busy){InterlockedExchange(&stop,1);wcscpy(status,L"正在停止測試…");refresh();return 0;}
 if(busy)return 0;
 if(!k){
 static WCHAR p[32768];memset(p,0,sizeof p);OPENFILENAMEW of={0};of.lStructSize=sizeof of;of.hwndOwner=h;
 of.lpstrFile=p;of.nMaxFile=32768;of.lpstrFilter=L"所有檔案\0*.*\0";of.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER|OFN_ALLOWMULTISELECT;
 if(GetOpenFileNameW(&of)){
 WCHAR *q=p+wcslen(p)+1,*paths[MAX_PICK],list[MAX_PICK][260];int count=0;
 if(!*q)paths[count++]=p;
 else while(*q){
  if(count==MAX_PICK){count++;break;}
  if(wcslen(p)+wcslen(q)+2>=260){MessageBoxW(win,L"路徑太長。",L"FT",0);return 0;}
  swprintf(list[count],260,L"%ls%ls%ls",p,p[wcslen(p)-1]==L'\\'?L"":L"\\",q);
  paths[count]=list[count];count++;q+=wcslen(q)+1;
 }
 chooseMany(paths,count);
 }return 0;}
 if(k==6){save();return 0;}
 if(k==1){reset();total=sizeOf(file);}
 if(k==3&&input_version>=2&&meta.size>=(1ULL<<30)&&meta.size/100>total){
  WCHAR warn[260];swprintf(warn,260,L"此壓縮檔標示還原後約 %.2f GiB，超過壓縮檔的 100 倍。要繼續嗎？",meta.size/1073741824.0);
  if(MessageBoxW(win,warn,L"FT Compress",MB_ICONWARNING|MB_YESNO|MB_DEFBUTTON2)!=IDYES)return 0;
 }
 action=k;busy=1;InterlockedExchange(&stop,0);wcscpy(status,k==1?L"準備測試資料…":k==5?L"驗證 FTZ 資料中，不會寫出還原檔…":L"處理中，請等候完成…");refresh();
 HANDLE t=CreateThread(NULL,0,worker,NULL,0,NULL);
 if(t)CloseHandle(t);else{busy=0;wcscpy(status,L"無法啟動工作。");refresh();}return 0;}
 case MSGROW:
 if(l){
 rows[w]=*(Row*)l;if(!rows[w].ok)rows[w].ok=-1;
 else{if(best<0||rows[w].size<rows[best].size)best=w;
 if(fast<0||rows[w].a<rows[fast].a)fast=w;}
 }else{rows[w].ok=-2;swprintf(status,600,L"比較中   %d / 9     ·     %ls",(int)w+1,names[w]);}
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
 RECT rect={0,0,820,630};AdjustWindowRect(&rect,style,FALSE);
 win=CreateWindowW(wc.lpszClassName,L"FT Compress 0.3   /   壓縮實驗室",style,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,NULL,NULL,inst,NULL);
 if(!win)return 1;
 for(int i=0;i<3;i++)font[i]=CreateFontW(i==2?-32:i?-17:-15,0,0,0,i?700:400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft JhengHei UI");
 LPCWSTR titles[]={L"選擇檔案",L"開始比較",L"壓縮",L"解壓縮",L"進階壓縮",L"停止比較",L"匯出 CSV"};
 for(int i=0;i<7;i++)buttons[i]=CreateWindowW(L"BUTTON",titles[i],WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,i?24+130*(i-1):672,i?530:66,i?122:124,i?48:56,win,(HMENU)(INT_PTR)(10+i),inst,NULL);
 DragAcceptFiles(win,TRUE);refresh();ShowWindow(win,show);
 int n;LPWSTR *av=CommandLineToArgvW(GetCommandLineW(),&n);if(av&&n>=2)chooseMany(av+1,n-1);LocalFree(av);
 MSG msg;while(GetMessageW(&msg,NULL,0,0)>0)if(msg.message==WM_KEYDOWN&&msg.wParam>='A'&&msg.wParam<='D'&&!(GetKeyState(VK_CONTROL)&0x8000))SendMessageW(win,WM_KEYDOWN,msg.wParam,0);else if(!IsDialogMessageW(win,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}return 0;
}
