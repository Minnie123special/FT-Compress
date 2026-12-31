#define UNICODE
#define _UNICODE
#include <windows.h>
#include <psapi.h>
#include <commdlg.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#include "header.h"
#include "fg.h"
#include "menu.h"
#define MEASURE (WM_APP+3)
#define FINISH_COMPARE (WM_APP+4)
#define CHECK_OUTPUT (WM_APP+5)
#define MAX_PICK 100
static WCHAR picked[MAX_PICK][260],caption[600];
static int pickCount;
static int input_version;
static FtzHeader meta;
#define MSGROW (WM_APP+1)
#define DONE (WM_APP+2)

static Row rows[N];
static WCHAR *names[]={L"ZIP   快速",L"ZIP   極限",L"7z   快速",L"7z   極限",L"7z   PPMd",L"FTZ A   體積優先",L"FTZ B   快速壓縮",L"FTZ C   快速還原",L"FTZ D   影音無損"};
static WCHAR *opts[]={L"-tzip -mx=1",L"-tzip -mx=9",L"-t7z -mx=1",L"-t7z -mx=9 -md=32m",L"-t7z -m0=PPMd -mmem=32m",L"A",L"B",L"C",L"D"};
static WCHAR *ext[]={L"zip",L"zip",L"7z",L"7z",L"7z",L"ftz",L"ftz",L"ftz",L"ftz"};
static WCHAR file[300],dir[300],status[600]=L"預設 F＋G   ·   選好檔案按「壓縮」，自動比較並選用最小的合格樣本。",result[600];
static HWND win,buttons[7],autoButton,menuButton;
static HFONT font[3];
static int busy,action,sel=5,folder,best=-1,fast=-1;
static U total,sampled;
static int automatic=FG_DEFAULT,comparing;
static volatile LONG stop;
static const COLORREF bg=RGB(255,255,255),mint=RGB(0,112,202),white=RGB(32,48,68),muted=RGB(82,102,124),panel=RGB(245,248,251);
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
static void piece(WCHAR *p,const WCHAR *root,unsigned i){
 swprintf(p,500,L"%ls\\f%02u.bin",root,i);
}
static void clearPieces(WCHAR*path){
 WCHAR p[500];
 for(unsigned j=0;j<FG_MAX_FILES;j++){piece(p,path,j);DeleteFileW(p);}
 RemoveDirectoryW(path);
}
static int prepareTree(WCHAR *tmp,WCHAR *src,WCHAR *info,U *input,U *amount,unsigned *count){
 WCHAR args[28000],p[500];
 swprintf(args,28000,L"s \"%ls\" \"%ls\"",src,info);
 for(int i=0;i<pickCount;i++){
  wcscat(args,L" \"");wcscat(args,picked[i]);wcscat(args,L"\"");
 }
 if(!launch(1,tmp,args,NULL,NULL))return 0;
 FILE *f=_wfopen(info,L"rb");if(!f)return 0;
 int ok=fread(input,1,8,f)==8&&fread(count,1,4,f)==4&&*count<=FG_MAX_FILES;
 fclose(f);if(!ok)return 0;
 *amount=0;
 for(unsigned j=0;j<*count;j++){
  piece(p,src,j);U len=sizeOf(p);
  if(len>FG_LIMIT-*amount)return 0;
  *amount+=len;
 }
 return 1;
}
static int treeRoundTrip(int i,WCHAR *tmp,WCHAR *src,WCHAR *arc,WCHAR *out,WCHAR *back,unsigned count,Row *r){
 WCHAR args[1600],a[500],b[500];
 if(i>=5){
  swprintf(args,1600,L"m \"%ls\" %ls sample",arc,opts[i]);
  if(!launch(1,tmp,args,r,&r->a))return 0;
 }else if(!run(i,1,tmp,L"sample",arc,r))return 0;
 if(!run(i,0,tmp,arc,out,r))return 0;
 DWORD attr=GetFileAttributesW(back);
 if(attr==INVALID_FILE_ATTRIBUTES||!(attr&FILE_ATTRIBUTE_DIRECTORY))return 0;
 for(unsigned j=0;j<count;j++){
  piece(a,src,j);piece(b,back,j);
  if(!same(a,b))return 0;
 }
 return 1;
}
static void bench(void){
 WCHAR root[300],tmp[400],src[500],arc[500],back[500],out[500],info[500];
 DWORD len=GetTempPathW(260,root);
 wcscpy(result,L"取樣失敗。請檢查路徑、連結、磁碟空間及 engine 資料夾。");
 if(!len||len>185)return;
 swprintf(tmp,400,L"%lsFT-%lu-%llu",root,GetCurrentProcessId(),GetTickCount64());
 if(!CreateDirectoryW(tmp,NULL))return;
 swprintf(src,500,L"%ls\\%ls",tmp,folder?L"sample":L"sample.bin");
 swprintf(info,500,L"%ls\\meta.bin",tmp);
 swprintf(out,500,L"%ls\\restore",tmp);
 swprintf(back,500,L"%ls\\%ls",out,folder?L"sample":L"sample.bin");
 U sizes[2]={total,0};unsigned pieces=0;
 int ready=folder?prepareTree(tmp,src,info,&sizes[0],&sizes[1],&pieces):sample(src);
 if(!folder&&ready){sizes[1]=sizeOf(src);ready=sizes[1]<=FG_LIMIT;}
 if(ready){
  SendMessageW(win,MEASURE,0,(LPARAM)sizes);
  int count=0;
  for(int i=0;i<N&&!stop;i++){
   Row r={0};SendMessageW(win,MSGROW,i,0);
   swprintf(arc,500,L"%ls\\test%d.%ls",tmp,i,ext[i]);
   int pass;
   if(folder)pass=treeRoundTrip(i,tmp,src,arc,out,back,pieces,&r);
   else pass=CreateDirectoryW(out,NULL)&&run(i,1,tmp,src,arc,&r)&&run(i,0,tmp,arc,i>=5?back:out,&r)&&same(src,back);
   if(pass){r.size=sizeOf(arc);r.ok=r.size!=~0ULL;count+=r.ok;}
   if(folder)clearPieces(back);else DeleteFileW(back);
   RemoveDirectoryW(out);DeleteFileW(arc);
   SendMessageW(win,MSGROW,i,(LPARAM)&r);
  }
  if(count)swprintf(result,600,L"%d / 9 通過還原比對   ·   樣本 %.2f MiB   ·   可匯出 CSV",count,sizes[1]/1048576.0);
  else wcscpy(result,L"所有設定都未通過還原比對，未產生壓縮檔。請檢查 engine 元件。");
 }
 if(folder)clearPieces(src);else DeleteFileW(src);
 DeleteFileW(info);RemoveDirectoryW(tmp);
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
 if(action==2&&automatic){
  bench();
  if(!SendMessageW(win,FINISH_COMPARE,0,0)){
   PostMessageW(win,DONE,0,0);return 0;
  }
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
 if(ok&&action==2&&automatic){
  SendMessageW(win,CHECK_OUTPUT,0,0);
  swprintf(args,1700,L"t -- \"%ls\"",dest);
  if(sel>=5)swprintf(args,1700,L"t \"%ls\"",dest);
  if(!launch(sel>=5,parent,args,NULL,NULL)){
   swprintf(result,600,L"成品未通過驗證，請保留原檔並檢查   ·   %ls",dest);
  }else if(total)swprintf(result,600,L"F＋G   %ls   ·   驗證通過   ·   節省 %.2f%%   ·   %ls",names[sel],100-100.0*sizeOf(dest)/total,dest);
  else swprintf(result,600,L"F＋G   %ls   ·   驗證通過   ·   %ls",names[sel],dest);
 }
 else if(ok&&action==2&&sel>=5){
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
static void enableBrowser(void);
static void drawLayout(void);
static void refresh(void){
 static int wasBusy;
 if(wasBusy!=busy){wasBusy=busy;drawLayout();}
 enableBrowser();
 EnableWindow(menuButton,!busy);
 EnableWindow(autoButton,!busy);
 InvalidateRect(autoButton,NULL,FALSE);
 SetWindowTextW(autoButton,automatic?L"F＋G  自動":L"回到 F＋G");
 SetWindowTextW(buttons[2],automatic?L"自動壓縮":L"壓縮");
 for(int i=0;i<7;i++){
 int on=!busy&&(i==0||(*file&&(!folder||i==1||i==2||(i==4&&pickCount==1))));
 if(i==3&&input_version<0)on=0;
 if(i==5){
 on=busy?(comparing&&!stop):input_version>0;
 SetWindowTextW(buttons[i],busy&&comparing?L"停止比較":L"驗證 FTZ");
 }
 if(i==6)on=!busy&&best>=0;
 EnableWindow(buttons[i],on);}
 InvalidateRect(win,NULL,FALSE);
}
static void reset(void){memset(rows,0,sizeof rows);best=fast=-1;sampled=0;}
static void niceSize(U bytes,WCHAR *out);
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
 automatic=FG_DEFAULT;sel=5;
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
 else{
  U sum=0;int complete=1,hasDir=0;
  for(int i=0;i<count;i++){
   if(GetFileAttributesW(picked[i])&FILE_ATTRIBUTE_DIRECTORY){hasDir=1;break;}
   U value=sizeOf(picked[i]);if(value==~0ULL||value>~0ULL-sum){complete=0;break;}
   sum+=value;
  }
  if(hasDir)wcscpy(status,L"已包含資料夾，開始處理後會統計內容大小。");
  else if(!complete)wcscpy(status,L"讀取檔案大小失敗，請確認檔案仍可存取。");
  else{
   WCHAR value[50];niceSize(sum,value);
   swprintf(status,600,L"合計 %ls     ·     按右鍵或點選「⋯」查看更多操作",value);
  }
 }
 refresh();
}
static void save(void){
 WCHAR p[260]=L"FT-results.csv";OPENFILENAMEW of={0};of.lStructSize=sizeof of;of.hwndOwner=win;
 of.lpstrFile=p;of.nMaxFile=260;of.lpstrFilter=L"CSV\0*.csv\0";of.lpstrDefExt=L"csv";of.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR;
 if(!GetSaveFileNameW(&of))return;
 if(!_wcsicmp(file,p))return;
 FILE*f=_wfopen(p,L"wb");if(!f){MessageBoxW(win,L"無法寫入檔案。",L"CSV",0);return;}
 fprintf(f,"method,input_bytes,sample_bytes,packed_bytes,pack_ms,unpack_ms,cpu_ms,peak_MiB,verified,best_sample\r\n");
 char*treeid[]={"ftz3_A","ftz3_B","ftz3_C","ftz3_D"};
 char*id[]={"zip1","zip9","7z1","7z9","ppmd32","ftz2_A","ftz2_B","ftz2_C","ftz2_D"};
 for(int i=0;i<N;i++){Row r=rows[i];fprintf(f,"%s,%llu,%llu,%llu,%.3f,%.3f,%.3f,%.3f,%d,%d\r\n",folder&&i>=5?treeid[i-5]:id[i],total,sampled,r.size,r.a,r.x,r.cpu,r.ram/1048576,r.ok==1,i==best);}
 if(fclose(f))MessageBoxW(win,L"寫入失敗。",L"CSV",0);
}
#include "explorer.h"
static int compareStep(void){int n=(height-243)/9;return n>32?32:n<21?21:n;}
static void paint(HWND h){
 PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
 box(dc,(RECT){0,0,width,height},bg);
 box(dc,(RECT){0,62,width,114},WASH);
 WCHAR summary[680],count[100];
 if(automatic)wcscpy(summary,pickCount?L"自動比較 9 組設定，選用通過驗證的最小樣本":L"拖入檔案或資料夾，或從下方清單選取");
 else swprintf(summary,680,L"手動壓縮   /   %ls",names[sel]);
 if(busy)wcscpy(summary,status);
 label(dc,(RECT){164,64,width-336,112},summary,0,RGB(23,86,133),DT_END_ELLIPSIS);
 if(busy&&comparing){
  int complete=0;for(int i=0;i<N;i++)if(rows[i].ok==1||rows[i].ok==-1)complete++;
  box(dc,(RECT){0,111,width,114},RGB(195,226,251));
  box(dc,(RECT){0,111,width*complete/N,114},BLUE);
 }
 box(dc,(RECT){0,height-FOOT,width,height},SOFT);
 box(dc,(RECT){0,height-FOOT,width,height-FOOT+1},LINE);
 swprintf(count,100,L"%d 個項目    ·    已選 %d 項",nShown,pickCount);
 label(dc,(RECT){18,height-FOOT,239,height},count,0,GREY,DT_END_ELLIPSIS);
 box(dc,(RECT){234,height-30,235,height-12},LINE);
 label(dc,(RECT){251,height-FOOT,width-16,height},status,0,busy?BLUE:GREY,DT_PATH_ELLIPSIS);
 if(!view){
  int search=width>=1000?244:172;
  pill(dc,(RECT){width-search-64,12,width-64,50},PAPER,LINE,14);
  symbol(dc,width-search-45,31,L"\xe721",GREY);
  pill(dc,(RECT){298,121,width-15-(busy?220:0),155},PAPER,LINE,10);
  box(dc,(RECT){0,162,width,198},SOFT);
  box(dc,(RECT){0,161,width,162},LINE);
  EndPaint(h,&ps);return;
 }
 label(dc,(RECT){22,114,width-354,162},*file?caption:L"請先選擇要比較的檔案或資料夾",1,INK,DT_PATH_ELLIPSIS);
 box(dc,(RECT){0,162,width,196},SOFT);
 SetViewportOrgEx(dc,(width-820)/2,0,NULL);
 WCHAR*headers[]={L"壓縮設定",L"節省",L"壓縮 ms",L"解壓 ms",L"CPU ms",L"RAM MiB",L"驗證"};
 int x[]={34,186,295,392,489,590,693,786};
 for(int j=0;j<7;j++)label(dc,(RECT){x[j],166,x[j+1]-6,196},headers[j],0,muted,j?DT_RIGHT:0);
 for(int i=0;i<N;i++){
 int step=compareStep();int y=198+step*i;Row r=rows[i];WCHAR v[7][60]={0};
 box(dc,(RECT){24,y,796,y+step-1},i==(automatic?best:sel)?WASH:i%2?bg:panel);
 if(i==(automatic?best:sel))box(dc,(RECT){24,y,28,y+step-1},mint);
 wcscpy(v[0],names[i]);for(int j=1;j<7;j++)wcscpy(v[j],L"—");
 if(r.ok==1){
 if(sampled)swprintf(v[1],60,L"%.2f%%",100-100.0*r.size/sampled);
 swprintf(v[2],60,L"%.1f",r.a);swprintf(v[3],60,L"%.1f",r.x);swprintf(v[4],60,L"%.1f",r.cpu);
 if(r.ram)swprintf(v[5],60,L"%.1f",r.ram/1048576);
 wcscpy(v[6],L"通過");}
 else if(r.ok<0)wcscpy(v[6],r.ok==-2?L"執行中":L"失敗");
 for(int j=0;j<7;j++)label(dc,(RECT){x[j],y,x[j+1]-6,y+step-1},v[j],0,(j==0&&(automatic?best:sel)==i)||(j==1&&best==i)||(j==2&&fast==i)||(j==6&&r.ok==1)?mint:white,j?DT_RIGHT:0);
 }
 WCHAR info[300];
 if(input_version>0&&best<0){
  wcscpy(info,L"還原模式由檔頭決定。上方表格僅用於重新壓縮或比較。");
 }else if(automatic){
  if(best>=0)swprintf(info,300,L"F＋G   /   樣本最小   %ls       壓縮最快   %ls       樣本 %.2f MiB",names[best],names[fast],sampled/1048576.0);
  else wcscpy(info,L"F＋G   /   自研 FTZ 與 ZIP、7z 同場比較。還原正確才列入選擇。");
 }else if(sel>=5&&best<0){
  const WCHAR *tips[]={L"A   比較原始資料和四種差分，逐區塊選最小結果。",L"B   只跑一次 LZ，優先減少壓縮時間。",L"C   直接儲存或填滿單一值，方便快速還原，通常較大。",L"D   先抽樣，已壓縮的影音可略過耗時搜尋。保留原始畫質與音質。"};
  wcscpy(info,tips[sel-5]);
 }else if(best>=0)swprintf(info,300,L"最小   %ls       /       壓縮最快   %ls       /       已選   %ls",names[best],names[fast],names[sel]);
 else swprintf(info,300,L"已選   %ls     ·     點選表格切換模式，壓縮與解壓會處理完整檔案。",names[sel]);
 if(height>=572)label(dc,(RECT){24,490,796,527},info,0,white,0);
 if(height>=646)label(dc,(RECT){24,530,796,562},L"F 或 G 回到自動模式   ·   點選表格或按 A–D 手動指定   ·   樣本最多 16 MiB",0,muted,0);
 EndPaint(h,&ps);
}
static void setMode(int index){
 automatic=index<0;
 if(automatic)wcscpy(status,L"F＋G 已開啟。按「自動壓縮」會重新取樣並自動選擇。");
 else{sel=index;swprintf(status,600,L"手動指定   ·   %ls   ·   按「壓縮」直接處理完整內容。",names[sel]);}
 refresh();
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_SIZE:if(w!=SIZE_MINIMIZED)drawLayout();return 0;
 case WM_GETMINMAXINFO:{MINMAXINFO *mi=(MINMAXINFO*)l;
  RECT r={0,0,860,440};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
  mi->ptMinTrackSize.x=r.right-r.left;mi->ptMinTrackSize.y=r.bottom-r.top;return 0;}
 case WM_MEASUREITEM:if(w==DETAILS){((MEASUREITEMSTRUCT*)l)->itemHeight=ROW_HT;return TRUE;}break;
 case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:
  SetBkColor((HDC)w,PAPER);SetTextColor((HDC)w,white);return (LRESULT)editBrush;
 case WM_NOTIFY:detailsEvent((NMHDR*)l);return 0;
 case WM_CONTEXTMENU:if((HWND)w==details){browserMenu();return 0;}break;
 case PICK_CHANGE:if(selectionPending)syncSelected();return 0;
 case WM_DROPFILES:{
 HDROP d=(HDROP)w;WCHAR list[MAX_PICK][260],*paths[MAX_PICK];
 UINT count=DragQueryFileW(d,0xffffffff,NULL,0);
 if(!busy){
  if(count<=MAX_PICK)for(UINT i=0;i<count;i++){
   paths[i]=list[i];list[i][0]=0;
   if(DragQueryFileW(d,i,NULL,0)<260)DragQueryFileW(d,i,list[i],260);
  }
  chooseMany(paths,(int)count);parentOfChoice();
 }
 DragFinish(d);return 0;}
 case WM_KEYDOWN:
 if(!busy && w>='A' && w<='D'){setMode(5+(int)w-'A');return 0;}
 if(!busy&&(w=='F'||w=='G')){setMode(-1);return 0;}break;
 case WM_LBUTTONDOWN:{
 int y=HIWORD(l);if(view&&!busy&&y>=198&&y<198+compareStep()*9&&LOWORD(l)>=(width-820)/2+24&&LOWORD(l)<(width-820)/2+796){int clicked=(y-198)/compareStep();setMode(clicked);}return 0;}
 case WM_COMMAND:{
 if(LOWORD(w)==FILTER&&HIWORD(w)==EN_CHANGE&&ready&&!changing&&!busy){fillList(0);return 0;}
 if((LOWORD(w)==PLACES||(LOWORD(w)>=ALL&&LOWORD(w)<=HEAD3))&&HIWORD(w)==BN_CLICKED&&ready){topMenu(LOWORD(w));return 0;}
 if(LOWORD(w)>=TAB_FILES&&LOWORD(w)<=RELOAD&&HIWORD(w)==BN_CLICKED){browse(LOWORD(w));return 0;}
 if(selectionPending&&!busy)syncSelected();
 if(LOWORD(w)==21&&!busy&&HIWORD(w)==BN_CLICKED){menuDialog(win);return 0;}
 if(LOWORD(w)==20&&!busy&&HIWORD(w)==BN_CLICKED){setMode(-1);return 0;}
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
 chooseMany(paths,count);parentOfChoice();
 }return 0;}
 if(k==6){save();return 0;}
 comparing=k==1||(k==2&&automatic);
 if(comparing){reset();total=folder?0:sizeOf(file);changePage(1);}
 if(k==3&&input_version>=2&&meta.size>=(1ULL<<30)&&meta.size/100>total){
  WCHAR warn[260];swprintf(warn,260,L"此壓縮檔標示還原後約 %.2f GiB，超過壓縮檔的 100 倍。要繼續嗎？",meta.size/1073741824.0);
  if(MessageBoxW(win,warn,L"FT Compress",MB_ICONWARNING|MB_YESNO|MB_DEFBUTTON2)!=IDYES)return 0;
 }
 action=k;busy=1;InterlockedExchange(&stop,0);wcscpy(status,comparing?L"準備取樣，最多 16 MiB…":k==5?L"驗證 FTZ 資料中，不會寫出還原檔…":L"處理中，請等候完成…");refresh();
 HANDLE t=CreateThread(NULL,0,worker,NULL,0,NULL);
 if(t)CloseHandle(t);else{busy=0;wcscpy(status,L"無法啟動工作。");refresh();}return 0;}
 case MEASURE:{
 U *m=(U*)l;total=m[0];sampled=m[1];return 0;}
 case FINISH_COMPARE:
 comparing=0;
 if(stop||best<0)return 0;
 sel=best;
 swprintf(status,600,L"F＋G 選用 %ls   ·   正在壓縮完整資料…",names[sel]);refresh();return 1;
 case CHECK_OUTPUT:
 wcscpy(status,L"正在驗證整份壓縮檔…");refresh();return 0;
 case MSGROW:
 if(l){
 rows[w]=*(Row*)l;if(!rows[w].ok)rows[w].ok=-1;
 else{best=fg_winner(rows);
 if(fast<0||rows[w].a<rows[fast].a)fast=w;}
 }else{rows[w].ok=-2;swprintf(status,600,L"比較中   %d / 9     ·     %ls",(int)w+1,names[w]);}
 refresh();return 0;
 case DONE:busy=0;comparing=0;
 if((action==2||action==3)&&!stop&&*here)visit(here,0,1);
 wcscpy(status,stop?L"已停止，保留完成的測試結果。":result);refresh();return 0;
 case WM_DRAWITEM:{
 DRAWITEMSTRUCT *di=(void*)l;
 if(di->CtlID==DETAILS)drawRow(di);
 else drawButton(di);
 return TRUE;}
 case WM_PAINT:paint(h);return 0;
 case WM_CLOSE:if(busy){MessageBoxW(h,L"請先停止比較或等候工作完成。",L"FT",0);return 0;}break;
 case WM_DESTROY:ready=0;free(files);free(shown);DeleteObject(editBrush);DeleteObject(glyph);for(int i=0;i<3;i++)DeleteObject(font[i]);PostQuitMessage(0);return 0;}
 return DefWindowProcW(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE prev,LPSTR args,int show){
 module=inst;CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
 INITCOMMONCONTROLSEX ctrls={sizeof ctrls,ICC_LISTVIEW_CLASSES};
 if(!InitCommonControlsEx(&ctrls))return 11;
 DWORD len=GetModuleFileNameW(NULL,dir,260);if(!len||len>=245)return 12;
 wcscpy(wcsrchr(dir,L'\\'),L"\\engine");
 WNDCLASSW wc={0};wc.hInstance=inst;wc.lpfnWndProc=proc;wc.lpszClassName=L"FTLab";wc.hCursor=LoadCursor(NULL,IDC_ARROW);RegisterClassW(&wc);
 DWORD style=WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN;
 RECT rect={0,0,1120,558};AdjustWindowRect(&rect,style,FALSE);
 win=CreateWindowW(wc.lpszClassName,L"FT Compress    0.4.2",style,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,NULL,NULL,inst,NULL);
 if(!win)return 1000+GetLastError();
 for(int i=0;i<3;i++)font[i]=CreateFontW(i==2?-23:i?-15:-15,0,0,0,i?700:400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft JhengHei UI");
 glyph=CreateFontW(-16,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe MDL2 Assets");
 LPCWSTR titles[]={L"新增檔案",L"只比較",L"自動壓縮",L"解壓縮",L"進階壓縮",L"停止比較",L"匯出 CSV"};
 for(int i=0;i<7;i++)buttons[i]=CreateWindowW(L"BUTTON",titles[i],WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,i?24+130*(i-1):672,i?530:66,i?122:124,i?48:56,win,(HMENU)(INT_PTR)(10+i),inst,NULL);
 autoButton=CreateWindowW(L"BUTTON",L"F＋G  自動",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,524,66,136,56,win,(HMENU)(INT_PTR)20,inst,NULL);
 menuButton=CreateWindowW(L"BUTTON",L"右鍵選單",WS_CHILD|BS_OWNERDRAW,672,14,124,40,win,(HMENU)(INT_PTR)21,inst,NULL);
 createBrowser();DragAcceptFiles(win,TRUE);refresh();ShowWindow(win,show);
 int n;LPWSTR *av=CommandLineToArgvW(GetCommandLineW(),&n);if(av&&n>=2){
  int button=shellButton(av[1]);
  if(button&&n==3){
   chooseMany(av+2,1);parentOfChoice();
   if(pickCount==1){
    if(IsWindowEnabled(buttons[button-10]))PostMessageW(win,WM_COMMAND,MAKEWPARAM(button,BN_CLICKED),(LPARAM)buttons[button-10]);
    else MessageBoxW(win,L"無法執行此右鍵指令。請檢查檔案類型和檔頭。",L"FT Compress",MB_ICONWARNING);
   }
  }else if(!button){chooseMany(av+1,n-1);parentOfChoice();}
 }
 LocalFree(av);
 MSG msg;
 while(GetMessageW(&msg,NULL,0,0)>0){
  if(browserKey(&msg))continue;
  if(!IsDialogMessageW(win,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
 }
 CoUninitialize();return 0;
}
