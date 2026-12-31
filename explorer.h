// FT Compress: Explorer-style file picker. Directory browsing never executes files.
#include <commctrl.h>
#include <shlwapi.h>
#include <windowsx.h>
#include <stdlib.h>
#include <stdint.h>
#define PICK_CHANGE (WM_APP+10)
#define MAX_NAV 48
#define MAX_HISTORY 40
enum {TAB_FILES=30,TAB_COMPARE,GO_BACK,GO_FORWARD,GO_UP,RELOAD,ADDRESS,FILTER,PLACES,DETAILS};
static HWND tabs[2],nav[4],address,filter,places,details;
static int view=0,ready,changing,selectionPending,sortBy,reverseSort;
static int width=1020,height=680,navCount,cursor=-1,histCount;
static WCHAR here[260],history[MAX_HISTORY][260],pinned[MAX_NAV][260],sideText[MAX_NAV][90];
static HBRUSH editBrush;
static HINSTANCE module;
static int pageTop=198;
typedef struct{ WCHAR name[260];U bytes;FILETIME time;int directory; } Item;
static Item *files;
static int *shown,nFiles,nShown;
static void drawLayout(void);
static void syncSelected(void);
static void clearChoice(void){
 pickCount=0;file[0]=caption[0]=0;
 input_version=folder=0;total=0;automatic=FG_DEFAULT;sel=5;reset();
}
static HWND widget(LPCWSTR cls,LPCWSTR title,DWORD style,int id){
 HWND h=CreateWindowExW(0,cls,title,WS_CHILD|WS_TABSTOP|style,0,0,0,0,win,(HMENU)(INT_PTR)id,module,NULL);
 SendMessageW(h,WM_SETFONT,(WPARAM)font[0],TRUE);return h;
}
static void placeControl(HWND h,int x,int y,int w,int dy,int show){
 SetWindowPos(h,NULL,x,y,w,dy,SWP_NOZORDER|SWP_NOACTIVATE|(show?SWP_SHOWWINDOW:SWP_HIDEWINDOW));
}
static int joinFile(WCHAR *dest,LPCWSTR parent,LPCWSTR leaf){
 size_t n=wcslen(parent);
 if(!n||n+wcslen(leaf)+2>520)return 0;
 swprintf(dest,520,L"%ls%ls%ls",parent,parent[n-1]==L'\\'?L"":L"\\",leaf);
 return 1;
}
static void niceSize(U bytes,WCHAR *out){
 static LPCWSTR units[]={L"B",L"KiB",L"MiB",L"GiB",L"TiB"};
 int i=0;double n=(double)bytes;
 while(n>=1024&&i<4){n/=1024;i++;}
 swprintf(out,50,i?L"%.1f %ls":L"%.0f %ls",n,units[i]);
}
static LPCWSTR extensionOf(Item *x){
 if(x->directory)return L"資料夾";
 LPCWSTR p=PathFindExtensionW(x->name);return p&&*p?p+1:L"檔案";
}
static int cmpItem(const void *u,const void *v){
 Item *a=files+*(const int*)u,*b=files+*(const int*)v;
 if(a->directory!=b->directory)return b->directory-a->directory;
 int d=0;
 if(sortBy==1)d=CompareFileTime(&a->time,&b->time);
 if(sortBy==2)d=_wcsicmp(extensionOf(a),extensionOf(b));
 if(sortBy==3)d=(a->bytes>b->bytes)-(a->bytes<b->bytes);
 if(!d)d=StrCmpLogicalW(a->name,b->name);
 return reverseSort?-d:d;
}
#include "light.h"
static void markColumn(void){
 for(int i=0;i<8;i++)InvalidateRect(bar[i],NULL,FALSE);
}
static void fillList(int keep){
 WCHAR q[260];GetWindowTextW(filter,q,260);
 changing++;selectionPending=0;
 ListView_SetItemState(details,-1,0,LVIS_FOCUSED|LVIS_SELECTED);
 ListView_SetItemCountEx(details,0,0);
 nShown=0;
 for(int i=0;i<nFiles;i++)if(matchesType(files+i)&&(!*q||StrStrIW(files[i].name,q)))shown[nShown++]=i;
 if(nShown>1)qsort(shown,nShown,sizeof(int),cmpItem);
 ListView_SetItemCountEx(details,nShown,0);
 if(keep&&pickCount){
  int first=-1;
  for(int j=0;j<pickCount;j++){
   LPCWSTR name=PathFindFileNameW(picked[j]);
   for(int i=0;i<nShown;i++)if(!wcscmp(name,files[shown[i]].name)){
    ListView_SetItemState(details,i,LVIS_SELECTED,LVIS_SELECTED);
    if(first<0)first=i;
    break;
   }
  }
  if(first>=0)ListView_EnsureVisible(details,first,FALSE);
 }else if(!keep){
  clearChoice();
  if(*q||typeFilter)swprintf(status,600,L"目前資料夾有 %d 個符合項目。可調整搜尋和類型篩選。",nShown);
  else wcscpy(status,L"雙擊資料夾進入，Ctrl 或 Shift 多選。選好後可直接按「自動壓縮」。");
 }
 changing--;markColumn();InvalidateRect(details,NULL,TRUE);refresh();
}
static void enableBrowser(void){
 if(!ready)return;
 for(int i=0;i<8;i++)EnableWindow(bar[i],!busy);
 InvalidateRect(bar[0],NULL,FALSE);
 for(int i=0;i<4;i++)EnableWindow(nav[i],!busy&&(i==0?cursor>0:i==1?cursor+1<histCount:i==2?(*here&&!PathIsRootW(here)):1));
 EnableWindow(details,!busy);EnableWindow(places,!busy);EnableWindow(address,!busy);EnableWindow(filter,!busy);
}
static int visit(LPCWSTR path,int record,int keep){
 if(!path||!*path||busy)return 0;
 WCHAR full[260],pattern[520];DWORD n=GetFullPathNameW(path,260,full,NULL);
 if(!n||n>=256||!PathIsDirectoryW(full))goto fail;
 PathRemoveBackslashW(full);
 if(!joinFile(pattern,full,L"*"))goto fail;
 WIN32_FIND_DATAW fd;HANDLE h=FindFirstFileW(pattern,&fd);
 if(h==INVALID_HANDLE_VALUE&&GetLastError()!=ERROR_FILE_NOT_FOUND)goto fail;
 Item *tmp=NULL;int count=0,cap=0,ok=1;
 if(h!=INVALID_HANDLE_VALUE){
  do{
   if(!wcscmp(fd.cFileName,L".")||!wcscmp(fd.cFileName,L"..")||
      (fd.dwFileAttributes&(FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_HIDDEN)))continue;
   if(count==cap){
    int next=cap?cap*2:128;
    if(next>1048576){ok=0;break;}
    Item *grow=realloc(tmp,sizeof(Item)*(size_t)next);
    if(!grow){ok=0;break;}
    tmp=grow;cap=next;
   }
   Item *x=tmp+count++;wcscpy(x->name,fd.cFileName);
   x->directory=!!(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY);
   x->bytes=((U)fd.nFileSizeHigh<<32)|fd.nFileSizeLow;x->time=fd.ftLastWriteTime;
  }while(FindNextFileW(h,&fd));
  if(GetLastError()!=ERROR_NO_MORE_FILES)ok=0;
  FindClose(h);
 }
 int *ids=count?malloc(sizeof(int)*(size_t)count):NULL;
 if(!ok||(count&&!ids)){free(ids);free(tmp);goto fail;}
 changing++;
 ListView_SetItemCountEx(details,0,0);free(files);free(shown);
 files=tmp;shown=ids;nFiles=count;nShown=0;
 if(record&&(cursor<0||_wcsicmp(history[cursor],full))){
  if(cursor+1>=MAX_HISTORY){
   memmove(history,history+1,sizeof(history[0])*(MAX_HISTORY-1));cursor--;
  }
  wcscpy(history[++cursor],full);histCount=cursor+1;
 }
 int moved=_wcsicmp(here,full)!=0;wcscpy(here,full);SetWindowTextW(address,here);
 if(record||moved){typeFilter=0;SetWindowTextW(filter,L"");}
 changing--;fillList(keep);
 return 1;
fail:
 SetWindowTextW(address,here);
 wcscpy(status,L"無法開啟此資料夾。請確認路徑、存取權或磁碟機。");
 refresh();return 0;
}
static void parentOfChoice(void){
 if(!pickCount)return;
 WCHAR path[260];wcscpy(path,file);
 if(PathRemoveFileSpecW(path))visit(path,1,1);
}
static void changePage(int page){
 if(!ready)return;
 view=page;drawLayout();InvalidateRect(win,NULL,TRUE);
 InvalidateRect(tabs[0],NULL,TRUE);InvalidateRect(tabs[1],NULL,TRUE);
}
static void browse(int id){
 if(id==TAB_FILES||id==TAB_COMPARE){changePage(id-TAB_FILES);return;}
 if(busy)return;
 if(id==RELOAD){visit(here,0,0);return;}
 if(id==GO_BACK||id==GO_FORWARD){
  int old=cursor,next=cursor+(id==GO_BACK?-1:1);
  if(next<0||next>=histCount)return;
  cursor=next;if(!visit(history[next],0,0))cursor=old;
  enableBrowser();return;
 }
 if(id==GO_UP){WCHAR s[260];wcscpy(s,here);if(PathRemoveFileSpecW(s))visit(s,1,0);return;}
 if(id==ADDRESS){
  WCHAR p[260],target[520];GetWindowTextW(address,p,260);PathUnquoteSpacesW(p);
  if(*p&&PathIsRelativeW(p)&&*here&&joinFile(target,here,p))visit(target,1,0);
  else visit(p,1,0);
  SetFocus(details);return;
 }
}
static void pin(LPCWSTR text,LPCWSTR path){
 if(navCount>=MAX_NAV||!*path||wcslen(path)>=260)return;
 wcscpy(pinned[navCount],path);wcscpy(sideText[navCount],text);
 navCount++;
}
static void populatePlaces(void){
 WCHAR p[260];
 if(SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_DESKTOPDIRECTORY,NULL,0,p)))pin(L"桌面",p);
 PWSTR download=NULL;
 if(SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_Downloads,0,NULL,&download))){
  pin(L"下載",download);CoTaskMemFree(download);
 }
 if(SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_PERSONAL,NULL,0,p)))pin(L"文件",p);
 if(SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_MYPICTURES,NULL,0,p)))pin(L"圖片",p);
 if(SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_MYVIDEO,NULL,0,p)))pin(L"影片",p);
 wcscpy(p,dir);PathRemoveFileSpecW(p);pin(L"程式資料夾",p);
 DWORD drives=GetLogicalDrives();
 for(int j=0;j<26;j++)if(drives&(1u<<j)){
  WCHAR root[]={L'A'+j,L':',L'\\',0},item[80];
  swprintf(item,80,L"磁碟機   %lc:",L'A'+j);pin(item,root);
 }
}
static void syncSelected(void){
 if(!ready||busy||changing)return;
 selectionPending=0;
 int count=(int)ListView_GetSelectedCount(details);
 clearChoice();
 if(count<1||count>MAX_PICK){
  wcscpy(status,count?L"一次最多選 100 項。要處理更多檔案，請選取整個資料夾。":L"按住 Ctrl 或 Shift 多選，雙擊可進入資料夾。");refresh();return;
 }
 WCHAR paths[MAX_PICK][520],*list[MAX_PICK];int i=-1,n=0;
 while((i=ListView_GetNextItem(details,i,LVNI_SELECTED))!=-1&&n<MAX_PICK){
  if(i>=nShown||!joinFile(paths[n],here,files[shown[i]].name)||wcslen(paths[n])>=230){
   wcscpy(status,L"壓縮來源路徑須短於 230 字元，請移至較短的位置。");refresh();return;
  }
  list[n]=paths[n];n++;
 }
 if(n==count)chooseMany(list,n);
}
static void activate(int index){
 if(index<0||index>=nShown||busy)return;
 Item *it=&files[shown[index]];
 if(it->directory){
  WCHAR path[520];if(joinFile(path,here,it->name))visit(path,1,0);
 }else{
  if(selectionPending)syncSelected();
  if(pickCount)changePage(1);
 }
}
static void browserMenu(void){
 if(busy)return;
 if(selectionPending)syncSelected();
 HMENU m=CreatePopupMenu();if(!m)return;
 POINT where;GetCursorPos(&where);
 int i=ListView_GetNextItem(details,-1,LVNI_SELECTED);
 if(pickCount==1&&i>=0&&i<nShown&&files[shown[i]].directory)
  AppendMenuW(m,MF_STRING,90,L"開啟資料夾");
 if(pickCount){
  AppendMenuW(m,MF_STRING,91,L"F＋G 自動壓縮");
  AppendMenuW(m,MF_STRING,11,L"只比較壓縮設定");
  if(IsWindowEnabled(buttons[3]))AppendMenuW(m,MF_STRING,13,L"解壓縮到新資料夾");
  if(IsWindowEnabled(buttons[5]))AppendMenuW(m,MF_STRING,15,L"驗證 FTZ");
  if(IsWindowEnabled(buttons[4]))AppendMenuW(m,MF_STRING,14,L"進階壓縮…");
  AppendMenuW(m,MF_SEPARATOR,0,NULL);
 }
 AppendMenuW(m,MF_STRING,RELOAD,L"重新整理     F5");
 int cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,where.x,where.y,0,win,NULL);
 DestroyMenu(m);
 if(cmd==90){activate(i);return;}
 if(cmd==91){automatic=1;refresh();cmd=12;}
 if(cmd)SendMessageW(win,WM_COMMAND,cmd,0);
}
static void orderBy(int column,int flip){
 if(selectionPending)syncSelected();
 reverseSort=flip?!reverseSort:column==1||column==3;sortBy=column;fillList(1);
}
static void topMenu(int id){
 if(busy)return;
 if(id==ALL){selectAll();return;}
 if(id>=HEAD0&&id<=HEAD3){orderBy(id-HEAD0,sortBy==id-HEAD0);return;}
 HWND src=id==PLACES?places:bar[id-ALL];RECT rect;GetWindowRect(src,&rect);
 HMENU m=CreatePopupMenu();if(!m)return;
 if(id==PLACES){
  for(int i=0;i<navCount;i++)AppendMenuW(m,MF_STRING|(!_wcsicmp(here,pinned[i])?MF_CHECKED:0),100+i,sideText[i]);
 }else if(id==ORDER||id==KIND){
  for(int i=0;i<4;i++)AppendMenuW(m,MF_STRING|(i==(id==ORDER?sortBy:typeFilter)?MF_CHECKED:0),
    100+i,id==ORDER?columns[i]:kinds[i]);
  if(id==ORDER){
   AppendMenuW(m,MF_SEPARATOR,0,NULL);
   AppendMenuW(m,MF_STRING|(!reverseSort?MF_CHECKED:0),110,L"遞增");
   AppendMenuW(m,MF_STRING|(reverseSort?MF_CHECKED:0),111,L"遞減");
  }
 }else{
  int ids[]={11,14,15,16,21};LPCWSTR titles[]={L"只比較壓縮設定",L"進階壓縮…",L"驗證 FTZ",L"匯出比較結果 CSV…",L"Windows 右鍵選單…"};
  for(int i=0;i<5;i++){
   if(i==4)AppendMenuW(m,MF_SEPARATOR,0,NULL);
   AppendMenuW(m,MF_STRING|(i<4&&!IsWindowEnabled(buttons[ids[i]-10])?MF_GRAYED:0),ids[i],titles[i]);
  }
 }
 int cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|(id==MORE?TPM_RIGHTALIGN:0),
    id==MORE?rect.right:rect.left,rect.bottom+2,0,win,NULL);
 DestroyMenu(m);if(!cmd)return;
 if(id==PLACES){if(cmd>=100&&cmd<100+navCount)visit(pinned[cmd-100],1,0);}
 else if(id==KIND){typeFilter=cmd-100;fillList(0);}
 else if(id==ORDER){if(cmd>=110){reverseSort=cmd-110;fillList(1);}else orderBy(cmd-100,0);}
 else SendMessageW(win,WM_COMMAND,cmd,0);
}
static void detailsEvent(NMHDR *nm){
 if(!ready||nm->hwndFrom!=details)return;
 if(nm->code==LVN_GETDISPINFOW){
  LVITEMW *it=&((NMLVDISPINFOW*)nm)->item;
  if(it->iItem<0||it->iItem>=nShown)return;
  Item *x=files+shown[it->iItem];
  if(it->mask&LVIF_TEXT){
   WCHAR text[300]=L"";
   if(it->iSubItem==0)wcscpy(text,x->name);
   else if(it->iSubItem==1){
    FILETIME local;SYSTEMTIME t;
    if(FileTimeToLocalFileTime(&x->time,&local)&&FileTimeToSystemTime(&local,&t))
     swprintf(text,300,L"%04u/%02u/%02u  %02u:%02u",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute);
   }else if(it->iSubItem==2)wcscpy(text,extensionOf(x));
   else if(it->iSubItem==3&&!x->directory)niceSize(x->bytes,text);
   if(it->pszText&&it->cchTextMax>0)lstrcpynW(it->pszText,text,it->cchTextMax);
  }
  if(it->mask&LVIF_IMAGE){
   SHFILEINFOW sfi={0};
   SHGetFileInfoW(x->name,x->directory?FILE_ATTRIBUTE_DIRECTORY:FILE_ATTRIBUTE_NORMAL,&sfi,sizeof sfi,
      SHGFI_USEFILEATTRIBUTES|SHGFI_SYSICONINDEX|SHGFI_SMALLICON);
   it->iImage=sfi.iIcon;
  }
  return;
 }
 if(changing||busy)return;
 if(nm->code==LVN_ITEMCHANGED||nm->code==LVN_ODSTATECHANGED){
  if(nm->code==LVN_ITEMCHANGED){
   NMLISTVIEW *n=(NMLISTVIEW*)nm;
   if(!((n->uOldState^n->uNewState)&LVIS_SELECTED))return;
  }
  if(!selectionPending){selectionPending=1;PostMessageW(win,PICK_CHANGE,0,0);}
 }else if(nm->code==NM_DBLCLK)activate(((NMITEMACTIVATE*)nm)->iItem);
 else if(nm->code==LVN_COLUMNCLICK){
  int col=((NMLISTVIEW*)nm)->iSubItem;
  if(selectionPending)syncSelected();
  reverseSort=sortBy==col?!reverseSort:0;sortBy=col;fillList(1);
 }
}
static void drawLayout(void){
 if(!ready)return;
 RECT r;GetClientRect(win,&r);width=r.right;height=r.bottom;
 if(width<830||height<380)return;
 int search=width>=1000?244:172;
 placeControl(bar[0],10,13,34,36,!view);
 placeControl(bar[1],48,13,123,36,!view);
 placeControl(bar[2],176,13,123,36,!view);
 placeControl(tabs[0],view?18:310,13,84,36,view||width>=1000);
 placeControl(tabs[1],view?108:width>=1000?400:312,13,92,36,1);
 placeControl(buttons[0],view?width-196:width-search-202,12,126,38,1);
 placeControl(filter,width-search-33,20,search-45,23,!view);
 placeControl(bar[3],width-53,13,40,36,1);
 placeControl(autoButton,14,71,138,34,1);
 placeControl(buttons[1],width-322,71,88,34,1);
 placeControl(buttons[3],width-224,71,96,34,1);
 placeControl(buttons[2],width-118,71,104,34,1);
 placeControl(buttons[4],width-344,121,102,34,view);
 placeControl(buttons[5],width-235,121,105,34,view||busy);
 placeControl(buttons[6],width-124,121,110,34,view);
 for(int i=0;i<4;i++)placeControl(nav[i],12+i*37,121,34,34,!view);
 placeControl(places,165,121,124,34,!view);
 placeControl(address,308,127,width-336-(busy?220:0),23,!view);
 for(int i=0;i<4;i++)placeControl(bar[i+4],columnLeft(i),162,columnRight(i)-columnLeft(i),36,!view);
 placeControl(details,0,pageTop,width,height-pageTop-FOOT,!view);
 ListView_SetColumnWidth(details,0,width-GetSystemMetrics(SM_CXVSCROLL)-4);
 InvalidateRect(win,NULL,TRUE);
}
static void createBrowser(void){
 tabs[0]=widget(L"BUTTON",L"檔案瀏覽",BS_OWNERDRAW,TAB_FILES);
 tabs[1]=widget(L"BUTTON",L"壓縮比較",BS_OWNERDRAW,TAB_COMPARE);
 LPCWSTR arrows[]={L"返回",L"前進",L"上層",L"重新整理"};
 for(int i=0;i<4;i++)nav[i]=widget(L"BUTTON",arrows[i],BS_OWNERDRAW,GO_BACK+i);
 LPCWSTR labels[]={L"全選",L"排序",L"類型篩選",L"更多選項"};
 for(int i=0;i<8;i++)bar[i]=widget(L"BUTTON",i<4?labels[i]:columns[i-4],BS_OWNERDRAW,ALL+i);
 address=widget(L"EDIT",L"",ES_AUTOHSCROLL,ADDRESS);
 filter=widget(L"EDIT",L"",ES_AUTOHSCROLL,FILTER);
 SendMessageW(address,EM_SETLIMITTEXT,255,0);SendMessageW(filter,EM_SETLIMITTEXT,255,0);
 SendMessageW(address,EM_SETMARGINS,EC_LEFTMARGIN,5);SendMessageW(filter,EM_SETMARGINS,EC_LEFTMARGIN,2);
 editBrush=CreateSolidBrush(PAPER);
 places=widget(L"BUTTON",L"常用位置",BS_OWNERDRAW,PLACES);
 details=widget(WC_LISTVIEWW,L"",LVS_OWNERDATA|LVS_REPORT|LVS_SHOWSELALWAYS|LVS_OWNERDRAWFIXED|LVS_NOCOLUMNHEADER,DETAILS);
 ListView_SetExtendedListViewStyle(details,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
 ListView_SetBkColor(details,PAPER);ListView_SetTextBkColor(details,PAPER);ListView_SetTextColor(details,INK);
 SHFILEINFOW sfi={0};icons=(HIMAGELIST)SHGetFileInfoW(L"ft.txt",FILE_ATTRIBUTE_NORMAL,&sfi,sizeof sfi,SHGFI_USEFILEATTRIBUTES|SHGFI_SYSICONINDEX|SHGFI_SMALLICON);
 LVCOLUMNW c={0};c.mask=LVCF_TEXT|LVCF_WIDTH;c.pszText=L"名稱";c.cx=800;ListView_InsertColumn(details,0,&c);
 SetWindowSubclass(filter,hintEdit,2,0);
 SetWindowSubclass(details,rowInput,1,0);
 for(HWND h=GetWindow(win,GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT))
  if(h!=filter&&h!=address&&h!=details)SetWindowSubclass(h,buttonTracking,1,0);
 populatePlaces();ready=1;drawLayout();
 WCHAR start[260];wcscpy(start,dir);PathRemoveFileSpecW(start);
 if(!visit(start,1,0)&&navCount)visit(pinned[0],1,0);
}
static int browserKey(MSG *m){
 if(m->message!=WM_KEYDOWN&&m->message!=WM_SYSKEYDOWN)return 0;
 int key=(int)m->wParam,ctrl=GetKeyState(VK_CONTROL)&0x8000,alt=GetKeyState(VK_MENU)&0x8000;
 HWND f=m->hwnd;
 if(ctrl&&key==VK_TAB){changePage(!view);return 1;}
 if(busy)return 0;
 if(!view&&ctrl&&(key=='L'||key=='F')){
  HWND target=key=='L'?address:filter;SetFocus(target);SendMessageW(target,EM_SETSEL,0,-1);return 1;
 }
 if(f==filter||f==address){
  if(key==VK_RETURN){
   if(f==address)browse(ADDRESS);else SetFocus(details);
   return 1;
  }
  if(key==VK_ESCAPE){
   if(f==filter)SetWindowTextW(filter,L"");else SetWindowTextW(address,here);
   SetFocus(details);return 1;
  }
  return 0;
 }
 if(!view){
  if(key==VK_F5){browse(RELOAD);return 1;}
  if(alt&&(key==VK_LEFT||key==VK_RIGHT)){browse(key==VK_LEFT?GO_BACK:GO_FORWARD);return 1;}
  if((alt&&key==VK_UP)||key==VK_BACK){browse(GO_UP);return 1;}
  if(f==details){
   if(ctrl&&key=='A'){if(ListView_GetSelectedCount(details)!=(UINT)nShown)selectAll();return 1;}
   if(key==VK_RETURN){activate(ListView_GetNextItem(details,-1,LVNI_FOCUSED));return 1;}
  }
 }
 if(!ctrl&&!alt&&((key>='A'&&key<='D')||key=='F'||key=='G')){
  SendMessageW(win,WM_KEYDOWN,key,0);return 1;
 }
 return 0;
}
