#define UNICODE
#define _UNICODE
#include <windows.h>
#include <psapi.h>
#include <commdlg.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#include "header.h"
#include "menu.h"
typedef unsigned long long U;
#define MAX_PICK 100
static WCHAR picked[MAX_PICK][260],caption[600];
static int pickCount;
static int input_version;
static FtzHeader meta;
#define DONE (WM_APP+2)
enum { ZIP, SEVEN, FT_A, FT_B, FT_C, FT_D, NUM_FORMATS };
static LPCWSTR opts[]={L"-tzip -mx=5",L"-t7z -mx=5",L"A",L"B",L"C",L"D"};
static LPCWSTR ext[]={L"zip",L"7z",L"ftz",L"ftz",L"ftz",L"ftz"};
static WCHAR file[300],dir[300],status[600],result[600];
static HWND win,buttons[5],menuButton;
static HFONT font[3];
static int busy,action,sel=ZIP,folder;
static U total;
static const COLORREF bg=RGB(255,255,255),white=RGB(32,48,68);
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
static int launch(int kind,LPCWSTR cwd,LPCWSTR args){
 WCHAR exe[400],cmd[32000];
 swprintf(exe,400,L"%ls\\%ls.exe",dir,kind==2?L"7zG":kind?L"ftz":L"7z");
 swprintf(cmd,32000,L"\"%ls\" %ls",exe,args);
 STARTUPINFOW si={0};si.cb=sizeof si;PROCESS_INFORMATION pi={0};
 if(!CreateProcessW(exe,cmd,NULL,NULL,FALSE,kind==2?0:CREATE_NO_WINDOW,NULL,cwd,&si,&pi))return 0;
 CloseHandle(pi.hThread);
 DWORD rc=1;
 if(WaitForSingleObject(pi.hProcess,INFINITE)==WAIT_OBJECT_0)GetExitCodeProcess(pi.hProcess,&rc);
 CloseHandle(pi.hProcess);return rc==0;
}
static int pack(LPCWSTR parent,LPCWSTR dest){
 WCHAR args[28000];int native=sel>=FT_A;
 if(native&&!folder){
  swprintf(args,28000,L"a \"%ls\" \"%ls\" %ls",file,dest,opts[sel]);
  return launch(1,parent,args);
 }
 if(native)swprintf(args,28000,L"m \"%ls\" %ls",dest,opts[sel]);
 else swprintf(args,28000,L"a -y -mmt=2 %ls -- \"%ls\"",opts[sel],dest);
 for(int i=0;i<pickCount;i++){
  LPCWSTR name=native?picked[i]:wcsrchr(picked[i],L'\\')+1;
  if(wcslen(args)+wcslen(name)+4>=28000)return 0;
  wcscat(args,L" \"");wcscat(args,name);wcscat(args,L"\"");
 }
 return launch(native,parent,args);
}
static int restoreFTZ(LPCWSTR parent,LPCWSTR dest){
 WCHAR args[1700];swprintf(args,1700,L"x \"%ls\" \"%ls\"",file,dest);
 return launch(1,parent,args);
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
 if(action==4){
 swprintf(args,1700,L"a -ad -- \"%ls.7z\" \"%ls\"",file,base);
 if(launch(2,parent,args))wcscpy(result,L"進階壓縮完成，請查看指定的輸出位置。");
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
 ok=pack(parent,dest);
 }else if(input_version==3){
 ok=restoreFTZ(parent,dest);
 }else{
 if(!CreateDirectoryW(dest,NULL))break;
 if(custom){
 size_t bl=wcslen(base);
 if(bl>4&&!_wcsicmp(base+bl-4,L".ftz"))base[bl-4]=0;
 else wcscpy(base,L"restored.bin");
 if(!*base||base[wcslen(base)-1]==L'.'||base[wcslen(base)-1]==L' '||wcslen(base)+wcslen(dest)+2>=259)wcscpy(base,L"restored.bin");
 WCHAR path[600];swprintf(path,600,L"%ls\\%ls",dest,base);
 if(wcslen(path)<259)ok=restoreFTZ(parent,path);
 }else{
 swprintf(args,1700,L"x -aou -o\"%ls\" -- \"%ls\"",dest,file);
 ok=launch(2,parent,args);}
 }
 if(ok)swprintf(result,600,L"%ls完成   ·   %ls",action==2?L"壓縮":L"解壓縮",dest);
 else if(action==2&&folder&&sel>=FT_A)wcscpy(result,L"無法封裝。請檢查空間、路徑、同名項目或連結，並關閉使用中的檔案。");
 else wcscpy(result,L"未完成，可能留下部分輸出。請檢查可用空間、格式、路徑及密碼。");
 break;
 }}
 PostMessageW(win,DONE,0,0);return 0;
}
static void enableBrowser(void);
static int archiveSelected(void){
 if(!pickCount||folder||input_version<0)return 0;
 if(input_version>0)return 1;
 LPCWSTR dot=wcsrchr(file,L'.');
 if(!dot)return 0;
 static LPCWSTR formats[]={L".zip",L".7z",L".rar",L".tar",L".gz",L".bz2",L".xz",L".zst",L".tgz",L".cab",L".iso",L".jar",L".zipx",L".001",L".apk",L".txz",L".tbz2",L".lzma"};
 for(size_t i=0;i<sizeof formats/sizeof *formats;i++)if(!_wcsicmp(dot,formats[i]))return 1;
 return 0;
}
static void refresh(void){
 enableBrowser();
 EnableWindow(menuButton,!busy);
 EnableWindow(buttons[0],!busy);
 EnableWindow(buttons[2],!busy&&pickCount);
 EnableWindow(buttons[3],!busy&&archiveSelected());
 EnableWindow(buttons[4],!busy&&pickCount==1);
 InvalidateRect(buttons[2],NULL,FALSE);InvalidateRect(buttons[3],NULL,FALSE);
 InvalidateRect(win,NULL,FALSE);
}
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
 wcscpy(file,path);folder=count>1||!!(a&FILE_ATTRIBUTE_DIRECTORY);
 if(count>1)swprintf(caption,600,L"已選 %d 項   ·   %ls 等",count,wcsrchr(path,L'\\')+1);
 else wcscpy(caption,file);
 total=folder?0:sizeOf(file);
 input_version=0;
 if(!folder){
  FILE *f=_wfopen(file,L"rb");
  if(f){input_version=read_header(f,&meta);fclose(f);}
  if(!input_version && !_wcsicmp(path+n-4,L".ftz"))input_version=-1;
 }
 if(input_version>=2)swprintf(status,600,L"FTZ%d   /   %lc   ·   原始大小 %llu B   ·   可直接解壓縮",input_version,(WCHAR)meta.profile,(U)meta.size);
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
#include "explorer.h"
#include "format.h"
static void paint(HWND h){
 PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
 box(dc,(RECT){0,0,width,height},bg);
 box(dc,(RECT){0,62,width,114},WASH);
 WCHAR summary[680],count[100];
 if(busy)wcscpy(summary,action==3?L"正在解壓縮…":L"正在壓縮…");
 else if(!pickCount)wcscpy(summary,L"選取或拖入檔案與資料夾");
 else if(archiveSelected())wcscpy(summary,L"解壓縮會在原檔旁建立新資料夾");
 else if(pickCount>1)swprintf(summary,680,L"已選取 %d 個項目，按「壓縮」打包成一個檔案",pickCount);
 else swprintf(summary,680,L"%ls",wcsrchr(file,L'\\')+1);
 symbol(dc,34,88,archiveSelected()?L"\xe898":L"\xe7b8",BLUE);
 label(dc,(RECT){58,64,width-255,112},summary,0,RGB(23,86,133),DT_END_ELLIPSIS);
 box(dc,(RECT){0,height-FOOT,width,height},SOFT);
 box(dc,(RECT){0,height-FOOT,width,height-FOOT+1},LINE);
 swprintf(count,100,L"%d 個項目    ·    已選 %d 項",nShown,pickCount);
 label(dc,(RECT){18,height-FOOT,239,height},count,0,GREY,DT_END_ELLIPSIS);
 box(dc,(RECT){234,height-30,235,height-12},LINE);
 label(dc,(RECT){251,height-FOOT,width-16,height},status,0,busy?BLUE:GREY,DT_PATH_ELLIPSIS);
 {
  int search=width>=1000?244:172;
  pill(dc,(RECT){width-search-64,12,width-64,50},PAPER,LINE,14);
  symbol(dc,width-search-45,31,L"\xe721",GREY);
  pill(dc,(RECT){298,121,width-15,155},PAPER,LINE,10);
  box(dc,(RECT){0,162,width,198},SOFT);
  box(dc,(RECT){0,161,width,162},LINE);
  EndPaint(h,&ps);return;
 }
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
 case WM_COMMAND:{
 if(LOWORD(w)==FILTER&&HIWORD(w)==EN_CHANGE&&ready&&!changing&&!busy){fillList(0);return 0;}
 if((LOWORD(w)==PLACES||(LOWORD(w)>=ALL&&LOWORD(w)<=HEAD3))&&HIWORD(w)==BN_CLICKED&&ready){topMenu(LOWORD(w));return 0;}
 if(LOWORD(w)>=GO_BACK&&LOWORD(w)<=RELOAD&&HIWORD(w)==BN_CLICKED){browse(LOWORD(w));return 0;}
 if(selectionPending&&!busy)syncSelected();
 if(LOWORD(w)==21&&!busy&&HIWORD(w)==BN_CLICKED){menuDialog(win);return 0;}
 if(busy||HIWORD(w)!=BN_CLICKED)return 0;
 int k=LOWORD(w)-10;
 if(k<0||k>4||!buttons[k]||!IsWindowEnabled(buttons[k]))return 0;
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
 if(k==2&&!chooseFormat())return 0;
 if(k==3&&input_version>=2&&meta.size>=(1ULL<<30)&&meta.size/100>total){
  WCHAR warn[260];swprintf(warn,260,L"此壓縮檔標示還原後約 %.2f GiB，超過壓縮檔的 100 倍。要繼續嗎？",meta.size/1073741824.0);
  if(MessageBoxW(win,warn,L"FT Compress",MB_ICONWARNING|MB_YESNO|MB_DEFBUTTON2)!=IDYES)return 0;
 }
 action=k;busy=1;wcscpy(status,L"正在處理，請稍候…");refresh();
 HANDLE t=CreateThread(NULL,0,worker,NULL,0,NULL);
 if(t)CloseHandle(t);else{busy=0;wcscpy(status,L"無法啟動工作。");refresh();}return 0;}
 case DONE:busy=0;
 if((action==2||action==3)&&*here)visit(here,0,1);
 wcscpy(status,result);refresh();return 0;
 case WM_DRAWITEM:{
 DRAWITEMSTRUCT *di=(void*)l;
 if(di->CtlID==DETAILS)drawRow(di);
 else drawButton(di);
 return TRUE;}
 case WM_PAINT:paint(h);return 0;
 case WM_CLOSE:if(busy){MessageBoxW(h,L"請等候工作完成再關閉視窗。",L"FT",0);return 0;}break;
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
 win=CreateWindowW(wc.lpszClassName,L"FT Compress    0.4.3",style,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,NULL,NULL,inst,NULL);
 if(!win)return 1000+GetLastError();
 for(int i=0;i<3;i++)font[i]=CreateFontW(i==2?-23:i?-15:-15,0,0,0,i?700:400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft JhengHei UI");
 glyph=CreateFontW(-16,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe MDL2 Assets");
 LPCWSTR titles[]={L"新增檔案",NULL,L"壓縮",L"解壓縮",L"進階壓縮"};
 for(int i=0;i<5;i++)if(titles[i])buttons[i]=widget(L"BUTTON",titles[i],BS_OWNERDRAW,10+i);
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
