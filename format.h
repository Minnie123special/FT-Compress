// The format picker is shown only for the Pack command.
enum { FORMAT_LIST=201, FORMAT_PREVIEW=202 };
static HWND formatControl(HWND dlg,LPCWSTR cls,LPCWSTR title,DWORD style,int id,
                          int x,int y,int width,int height){
 HWND c=CreateWindowExW(0,cls,title,WS_CHILD|WS_VISIBLE|style,x,y,width,height,dlg,
                         (HMENU)(INT_PTR)id,module,NULL);
 SendMessageW(c,WM_SETFONT,(WPARAM)font[0],TRUE);return c;
}
static void updateName(HWND dlg){
 int i=(int)SendDlgItemMessageW(dlg,FORMAT_LIST,CB_GETCURSEL,0,0);
 if(i<0||i>=NUM_FORMATS)return;
 WCHAR preview[350];swprintf(preview,350,L"%ls.%ls",pickCount>1?L"FT-Pack":wcsrchr(file,L'\\')+1,ext[i]);
 SetDlgItemTextW(dlg,FORMAT_PREVIEW,preview);
}
static INT_PTR CALLBACK formatProc(HWND dlg,UINT msg,WPARAM w,LPARAM l){
 switch(msg){
 case WM_INITDIALOG:{
  RECT area={0,0,392,192},owner;
  AdjustWindowRectEx(&area,(DWORD)GetWindowLongPtrW(dlg,GWL_STYLE),FALSE,(DWORD)GetWindowLongPtrW(dlg,GWL_EXSTYLE));
  GetWindowRect(win,&owner);int dx=area.right-area.left,dy=area.bottom-area.top;
  int x=(owner.left+owner.right-dx)/2,y=(owner.top+owner.bottom-dy)/2;
  MONITORINFO mi={0};mi.cbSize=sizeof mi;
  if(GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi)){
   if(x+dx>mi.rcWork.right)x=mi.rcWork.right-dx;
   if(y+dy>mi.rcWork.bottom)y=mi.rcWork.bottom-dy;
   if(x<mi.rcWork.left)x=mi.rcWork.left;
   if(y<mi.rcWork.top)y=mi.rcWork.top;
  }
  SetWindowPos(dlg,NULL,x,y,dx,dy,SWP_NOZORDER|SWP_NOACTIVATE);
  SetWindowTextW(dlg,L"壓縮");
  formatControl(dlg,L"STATIC",L"壓縮格式",SS_LEFT,203,22,18,340,21);
  HWND combo=formatControl(dlg,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,
                           FORMAT_LIST,22,46,348,210);
  LPCWSTR choices[]={L"ZIP",L"7z",L"FTZ A　體積優先",L"FTZ B　快速壓縮",L"FTZ C　快速還原",L"FTZ D　影音無損"};
  for(int i=0;i<NUM_FORMATS;i++)SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)choices[i]);
  SendMessageW(combo,CB_SETCURSEL,ZIP,0);
  formatControl(dlg,L"STATIC",L"",SS_LEFT|SS_PATHELLIPSIS|SS_NOPREFIX,FORMAT_PREVIEW,22,89,348,26);
  HWND yes=formatControl(dlg,L"BUTTON",L"壓縮",WS_TABSTOP|BS_DEFPUSHBUTTON,IDOK,159,137,102,35);
  formatControl(dlg,L"BUTTON",L"取消",WS_TABSTOP|BS_PUSHBUTTON,IDCANCEL,269,137,101,35);
  updateName(dlg);SendMessageW(dlg,DM_SETDEFID,IDOK,0);SetFocus(yes);return FALSE;
 }
 case WM_COMMAND:
  if(LOWORD(w)==FORMAT_LIST&&HIWORD(w)==CBN_SELCHANGE){updateName(dlg);return TRUE;}
  if(LOWORD(w)==IDCANCEL){EndDialog(dlg,0);return TRUE;}
  if(LOWORD(w)==IDOK){
   int i=(int)SendDlgItemMessageW(dlg,FORMAT_LIST,CB_GETCURSEL,0,0);
   if(i>=0&&i<NUM_FORMATS)EndDialog(dlg,i+1);
   return TRUE;
  }
  break;
 case WM_CLOSE:EndDialog(dlg,0);return TRUE;
 }
 return FALSE;
}
static int chooseFormat(void){
 union {DWORD alignment;BYTE data[64];} tpl={0};
 DLGTEMPLATE *d=(DLGTEMPLATE*)tpl.data;
 d->style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME;
 d->cx=210;d->cy=105;
 INT_PTR result=DialogBoxIndirectParamW(module,d,win,formatProc,0);
 if(result<0)MessageBoxW(win,L"無法開啟格式選單。",L"FT Compress",MB_ICONERROR);
 if(result<1||result>NUM_FORMATS)return 0;
 sel=(int)result-1;return 1;
}
