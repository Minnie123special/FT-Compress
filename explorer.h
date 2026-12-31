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
static int pageTop=170;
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
static void markColumn(void){
 HWND head=ListView_GetHeader(details);
 for(int i=0;i<4;i++){
  HDITEMW col={0};col.mask=HDI_FORMAT;
  if(Header_GetItem(head,i,&col)){
   col.fmt&=~(HDF_SORTUP|HDF_SORTDOWN);
   if(i==sortBy)col.fmt|=reverseSort?HDF_SORTDOWN:HDF_SORTUP;
   Header_SetItem(head,i,&col);
  }
 }
}
static void fillList(int keep){
 WCHAR q[260];GetWindowTextW(filter,q,260);
 changing++;selectionPending=0;
 ListView_SetItemState(details,-1,0,LVIS_FOCUSED|LVIS_SELECTED);
 ListView_SetItemCountEx(details,0,0);
 nShown=0;
 for(int i=0;i<nFiles;i++)if(!*q||StrStrIW(files[i].name,q))shown[nShown++]=i;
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
  if(*q)swprintf(status,600,L"目前資料夾有 %d 個符合項目。清空搜尋欄即可顯示全部。",nShown);
  else wcscpy(status,L"雙擊資料夾進入，Ctrl 或 Shift 多選。選好後可直接按「自動壓縮」。");
 }
 changing--;markColumn();InvalidateRect(details,NULL,TRUE);refresh();
}
static void enableBrowser(void){
 if(!ready)return;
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
 wcscpy(here,full);SetWindowTextW(address,here);
 if(record||!keep)SetWindowTextW(filter,L"");
 int active=-1;
 for(int j=0;j<navCount;j++)if(!_wcsicmp(here,pinned[j]))active=j;
 SendMessageW(places,LB_SETCURSEL,active,0);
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
 if(id==PLACES){
  int i=(int)SendMessageW(places,LB_GETCURSEL,0,0);
  if(i>=0&&i<navCount)visit(pinned[i],1,0);
 }
}
static void pin(LPCWSTR text,LPCWSTR path){
 if(navCount>=MAX_NAV||!*path||wcslen(path)>=260)return;
 wcscpy(pinned[navCount],path);wcscpy(sideText[navCount],text);
 SendMessageW(places,LB_ADDSTRING,0,(LPARAM)text);navCount++;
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
 if(width<800||height<596)return;
 placeControl(tabs[0],212,12,114,38,1);
 placeControl(tabs[1],332,12,122,38,1);
 placeControl(autoButton,width-294,12,132,38,1);
 placeControl(menuButton,width-154,12,134,38,1);
 for(int i=0;i<4;i++)placeControl(nav[i],20+i*44,65,39,34,!view);
 placeControl(address,202,68,width-434,27,!view);
 placeControl(filter,width-166,68,145,27,!view);
 for(int i=0;i<7;i++){
  int col=(width-32)/7;
  placeControl(buttons[i],20+i*col,112,col-7,41,1);
 }
 placeControl(places,20,pageTop+36,158,height-pageTop-114,!view);
 placeControl(details,188,pageTop,width-208,height-pageTop-78,!view);
 ListView_SetColumnWidth(details,0,width-208-398);
 InvalidateRect(win,NULL,TRUE);
}
static void createBrowser(void){
 tabs[0]=widget(L"BUTTON",L"檔案瀏覽",BS_OWNERDRAW,TAB_FILES);
 tabs[1]=widget(L"BUTTON",L"壓縮比較",BS_OWNERDRAW,TAB_COMPARE);
 LPCWSTR arrows[]={L"←",L"→",L"↑",L"↻"};
 for(int i=0;i<4;i++)nav[i]=widget(L"BUTTON",arrows[i],BS_OWNERDRAW,GO_BACK+i);
 address=widget(L"EDIT",L"",ES_AUTOHSCROLL,ADDRESS);
 filter=widget(L"EDIT",L"",ES_AUTOHSCROLL,FILTER);
 SendMessageW(address,EM_SETLIMITTEXT,255,0);SendMessageW(filter,EM_SETLIMITTEXT,255,0);
 SendMessageW(filter,EM_SETCUEBANNER,TRUE,(LPARAM)L"檔名");
 SendMessageW(address,EM_SETMARGINS,EC_LEFTMARGIN,8);SendMessageW(filter,EM_SETMARGINS,EC_LEFTMARGIN,8);
 editBrush=CreateSolidBrush(panel);
 places=widget(L"LISTBOX",L"",LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT|WS_VSCROLL,PLACES);
 SendMessageW(places,LB_SETITEMHEIGHT,0,35);
 details=widget(WC_LISTVIEWW,L"",LVS_OWNERDATA|LVS_REPORT|LVS_SHOWSELALWAYS|LVS_SHAREIMAGELISTS,DETAILS);
 ListView_SetExtendedListViewStyle(details,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
 ListView_SetBkColor(details,panel);ListView_SetTextBkColor(details,panel);ListView_SetTextColor(details,white);
 SHFILEINFOW sfi={0};HIMAGELIST icons=(HIMAGELIST)SHGetFileInfoW(L"ft.txt",FILE_ATTRIBUTE_NORMAL,&sfi,sizeof sfi,SHGFI_USEFILEATTRIBUTES|SHGFI_SYSICONINDEX|SHGFI_SMALLICON);
 if(icons)ListView_SetImageList(details,icons,LVSIL_SMALL);
 LPCWSTR cols[]={L"名稱",L"修改日期",L"類型",L"大小"};int sizes[]={260,165,95,110};
 for(int i=0;i<4;i++){
  LVCOLUMNW c={0};c.mask=LVCF_TEXT|LVCF_WIDTH|LVCF_FMT;c.pszText=(LPWSTR)cols[i];c.cx=sizes[i];c.fmt=i==3?LVCFMT_RIGHT:LVCFMT_LEFT;
  ListView_InsertColumn(details,i,&c);
 }
 populatePlaces();ready=1;drawLayout();
 WCHAR start[260];wcscpy(start,dir);PathRemoveFileSpecW(start);
 if(!visit(start,1,0)&&navCount)visit(pinned[0],1,0);
}
static int browserKey(MSG *m){
 if(m->message!=WM_KEYDOWN&&m->message!=WM_SYSKEYDOWN)return 0;
 int key=(int)m->wParam,ctrl=GetKeyState(VK_CONTROL)&0x8000,alt=GetKeyState(VK_MENU)&0x8000;
 HWND f=GetFocus();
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
   if(ctrl&&key=='A'){ListView_SetItemState(details,-1,LVIS_SELECTED,LVIS_SELECTED);return 1;}
   if(key==VK_RETURN){activate(ListView_GetNextItem(details,-1,LVNI_FOCUSED));return 1;}
  }
 }
 if(!ctrl&&!alt&&((key>='A'&&key<='D')||key=='F'||key=='G')){
  SendMessageW(win,WM_KEYDOWN,key,0);return 1;
 }
 return 0;
}
