// Compact light toolbar and virtual file rows. All controls are native Win32.
#define PAPER RGB(255,255,255)
#define LINE RGB(226,233,241)
#define WASH RGB(231,246,255)
#define BLUE RGB(0,120,216)
#define SOFT RGB(245,248,251)
#define INK RGB(32,48,68)
#define GREY RGB(82,102,124)
#define PALE RGB(153,166,182)
#define ROW_HT 42
#define FOOT 42
enum {ALL=40,ORDER,KIND,MORE,HEAD0,HEAD1,HEAD2,HEAD3};
static HWND bar[8],hover;
static HFONT glyph;
static HIMAGELIST icons;
static int typeFilter;
static LPCWSTR kinds[]={L"全部項目",L"壓縮檔",L"資料夾",L"一般檔案"};
static LPCWSTR columns[]={L"名稱",L"修改日期",L"類型",L"大小"};
static int matchesType(Item *it){
 if(!typeFilter)return 1;
 if(it->directory)return typeFilter==2;
 LPCWSTR extn=extensionOf(it);
 static LPCWSTR archive[]={L"ftz",L"zip",L"7z",L"rar",L"tar",L"gz",L"bz2",L"xz",L"zst",L"tgz",L"cab",L"iso"};
 for(size_t i=0;i<sizeof archive/sizeof *archive;i++)if(!_wcsicmp(archive[i],extn))return typeFilter==1;
 return typeFilter==3;
}
static void pill(HDC dc,RECT r,COLORREF fill,COLORREF border,int radius){
 HBRUSH b=CreateSolidBrush(fill);HPEN p=CreatePen(PS_SOLID,1,border);
 HGDIOBJ op=SelectObject(dc,p),ob=SelectObject(dc,b);
 RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);
 SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(p);DeleteObject(b);
}
static void symbol(HDC dc,int x,int y,LPCWSTR s,COLORREF c){
 RECT r={x-13,y-13,x+13,y+13};
 SelectObject(dc,glyph);SetTextColor(dc,c);SetBkMode(dc,TRANSPARENT);
 DrawTextW(dc,s,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
}
static void tick(HDC dc,int x,int y,int checked){
 RECT r={x-8,y-8,x+9,y+9};
 pill(dc,r,checked?BLUE:PAPER,checked?BLUE:RGB(169,185,202),6);
 if(checked==1)symbol(dc,x,y,L"\xe73e",PAPER);
 if(checked==2)box(dc,(RECT){x-4,y-1,x+5,y+1},PAPER);
}
static int columnLeft(int i){
 return i==0?86:i==3?width-542:i==2?width-408:width-270;
}
static int columnRight(int i){
 return i==0?width-542:i==3?width-408:i==2?width-270:width-78;
}
static void drawRow(DRAWITEMSTRUCT *di){
 int row=(int)di->itemID;
 if(row<0||row>=nShown)return;
 Item *it=files+shown[row];HDC dc=di->hDC;
 RECT r=di->rcItem;int y=(r.top+r.bottom)/2;
 int checked=!!(di->itemState&ODS_SELECTED);
 RECT area;GetClientRect(details,&area);r.right=area.right;
 box(dc,r,checked?RGB(224,241,255):PAPER);
 box(dc,(RECT){14,r.bottom-1,r.right-12,r.bottom},RGB(241,244,248));
 tick(dc,27,y,checked);
 if(icons){
  SHFILEINFOW info={0};
  SHGetFileInfoW(it->name,it->directory?FILE_ATTRIBUTE_DIRECTORY:FILE_ATTRIBUTE_NORMAL,&info,sizeof info,
    SHGFI_USEFILEATTRIBUTES|SHGFI_SYSICONINDEX|SHGFI_SMALLICON);
  ImageList_Draw(icons,info.iIcon,dc,55,y-8,ILD_TRANSPARENT);
 }
 WCHAR size[50]=L"—",date[80]=L"—",kind[260];
 if(!it->directory)niceSize(it->bytes,size);
 FILETIME local;SYSTEMTIME st;
 if(FileTimeToLocalFileTime(&it->time,&local)&&FileTimeToSystemTime(&local,&st))
  swprintf(date,80,L"%04u/%02u/%02u   %02u:%02u",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute);
 wcscpy(kind,extensionOf(it));CharUpperBuffW(kind,(DWORD)wcslen(kind));
 LPCWSTR cells[]={it->name,date,kind,size};
 for(int i=0;i<4;i++)
  label(dc,(RECT){columnLeft(i),r.top,columnRight(i)-18,r.bottom},cells[i],0,i?GREY:INK,DT_END_ELLIPSIS);
 symbol(dc,width-52,y,L"\xe712",GREY);
 if(di->itemState&ODS_FOCUS&&GetFocus()==details)DrawFocusRect(dc,&r);
}
static void drawButton(DRAWITEMSTRUCT *di){
 int id=di->CtlID;RECT r=di->rcItem;HDC dc=di->hDC;
 int x=r.right/2,y=r.bottom/2,off=!!(di->itemState&ODS_DISABLED);
 int hot=hover==di->hwndItem&&!off,down=!!(di->itemState&ODS_SELECTED);
 int strip=id==20||id==12||id==13||id==11||id==15;
 COLORREF ground=strip?WASH:PAPER;
 int primary=id==10||(id==12&&!off)||(id==15&&busy&&!off);
 int active=id==TAB_FILES+view;
 COLORREF fill=primary?(down?RGB(0,89,170):hot?RGB(0,105,193):BLUE):
  down?RGB(201,229,252):hot?RGB(219,237,253):active?WASH:strip&&id!=20?PAPER:ground;
 if(id>=HEAD0&&id<=HEAD3)ground=fill=hot?LINE:SOFT;
 COLORREF ink=off?PALE:primary?PAPER:active||id==20||hot?BLUE:INK;
 box(dc,r,ground);pill(dc,r,fill,fill,12);
 WCHAR name[90];GetWindowTextW(di->hwndItem,name,90);
 if(id==ALL){
  int n=(int)ListView_GetSelectedCount(details);
  tick(dc,x,y,!n?0:n==nShown?1:2);
 }else if(id>=HEAD0&&id<=HEAD3){
  int col=id-HEAD0;
  RECT t=r;t.right-=26;
  label(dc,t,columns[col],0,sortBy==col?BLUE:GREY,DT_LEFT);
  if(col==sortBy)symbol(dc,col==1?82:48,y,reverseSort?L"\xe70d":L"\xe70e",BLUE);
 }else if(id==MORE)symbol(dc,x,y,L"\xe700",ink);
 else if(id>=GO_BACK&&id<=RELOAD){
  LPCWSTR syms[]={L"\xe72b",L"\xe72a",L"\xe74a",L"\xe72c"};
  symbol(dc,x,y,syms[id-GO_BACK],ink);
 }else if(id==ORDER||id==KIND||id==PLACES){
  symbol(dc,17,y,id==ORDER?L"\xe8cb":id==KIND?L"\xe71c":L"\xe734",ink);
  RECT t={33,0,r.right-21,r.bottom};
  label(dc,t,id==ORDER?columns[sortBy]:id==KIND?kinds[typeFilter]:name,0,ink,DT_LEFT);
  symbol(dc,r.right-14,y,L"\xe70d",ink);
 }else{
  LPCWSTR icon=id==10?L"\xe710":id==12?L"\xe896":id==13?L"\xe898":id==20?L"\xe945":NULL;
  RECT t=r;
  if(icon){symbol(dc,19,y,icon,ink);t.left+=24;}
  label(dc,t,name,primary||id==20,ink,DT_CENTER|DT_END_ELLIPSIS);
 }
 if(di->itemState&ODS_FOCUS){InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);}
}
static LRESULT CALLBACK buttonTracking(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
 if(m==WM_MOUSEMOVE&&hover!=h){
  TRACKMOUSEEVENT t={sizeof t,TME_LEAVE,h,0};TrackMouseEvent(&t);
  hover=h;InvalidateRect(h,NULL,FALSE);
 }
 if(m==WM_MOUSELEAVE&&hover==h){hover=NULL;InvalidateRect(h,NULL,FALSE);}
 return DefSubclassProc(h,m,w,l);
}
static void selectAll(void){
 if(busy||!nShown)return;
 int clear=ListView_GetSelectedCount(details)==(UINT)nShown;
 if(!clear&&nShown>MAX_PICK){
  wcscpy(status,L"一次最多選 100 項。請先縮小篩選範圍，或直接選取整個資料夾。");
  refresh();return;
 }
 ListView_SetItemState(details,-1,clear?0:LVIS_SELECTED,LVIS_SELECTED);
 syncSelected();
}
static LRESULT CALLBACK rowInput(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
 if(!busy&&(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK)){
  LVHITTESTINFO hit={0};hit.pt.x=GET_X_LPARAM(l);hit.pt.y=GET_Y_LPARAM(l);
  int i=ListView_HitTest(h,&hit);
  if(i>=0&&(hit.pt.x<47||hit.pt.x>=width-76)){
   if(m==WM_LBUTTONDBLCLK)return 0;
   SetFocus(h);
   if(hit.pt.x<47){
    UINT old=ListView_GetItemState(h,i,LVIS_SELECTED);
    ListView_SetItemState(h,i,LVIS_FOCUSED|(old?0:LVIS_SELECTED),LVIS_FOCUSED|LVIS_SELECTED);
    syncSelected();
   }else{
    ListView_SetItemState(h,-1,0,LVIS_SELECTED);
    ListView_SetItemState(h,i,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
    syncSelected();PostMessageW(win,WM_CONTEXTMENU,(WPARAM)h,0);
   }
   return 0;
  }
 }
 if(m==WM_PAINT&&nShown==0&&!changing){
  PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);box(dc,r,PAPER);
  label(dc,r,nFiles?L"沒有符合的項目，請調整搜尋或篩選條件。":L"此資料夾沒有可顯示的項目。",0,GREY,DT_CENTER);
  EndPaint(h,&ps);return 0;
 }
 return DefSubclassProc(h,m,w,l);
}
static LRESULT CALLBACK hintEdit(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
 LRESULT rc=DefSubclassProc(h,m,w,l);
 if((m==WM_SETFOCUS||m==WM_KILLFOCUS||m==WM_SETTEXT)&&!GetWindowTextLengthW(h))InvalidateRect(h,NULL,TRUE);
 if((m==WM_PAINT||m==WM_PRINTCLIENT)&&GetFocus()!=h&&!GetWindowTextLengthW(h)){
  HDC dc=m==WM_PAINT?GetDC(h):(HDC)w;RECT r;GetClientRect(h,&r);r.left+=2;
  label(dc,r,L"搜尋檔名…",0,GREY,DT_LEFT);
  if(m==WM_PAINT)ReleaseDC(h,dc);
 }
 return rc;
}
