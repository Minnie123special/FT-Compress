// Per-user, opt-in Explorer verbs. All command lines run the GUI directly.
#ifndef FT_MENU_H
#define FT_MENU_H
#include <wchar.h>
#include <stdio.h>
typedef struct {const wchar_t *type,*id,*label,*arg;int button;} MenuVerb;
#define FT_PACK(type) {type,L"FTCompressLab.Pack",L"FT Compress 壓縮…",L"--ft-pack",12}
#define FT_EXTRACT(type) {L"SystemFileAssociations\\." type,L"FTCompressLab.Extract",L"FT Compress 解壓縮到新資料夾",L"--ft-extract",13}
static const MenuVerb verbs[]={
 FT_PACK(L"*"),FT_PACK(L"Directory"),
 FT_EXTRACT(L"ftz"),FT_EXTRACT(L"zip"),FT_EXTRACT(L"7z"),
 FT_EXTRACT(L"rar"),FT_EXTRACT(L"tar"),FT_EXTRACT(L"gz"),
 FT_EXTRACT(L"bz2"),FT_EXTRACT(L"xz"),FT_EXTRACT(L"zst"),
};
#define FT_COUNT (sizeof verbs/sizeof verbs[0])
static int shellButton(const wchar_t *arg){
 for(size_t i=0;i<FT_COUNT;i++)if(!wcscmp(verbs[i].arg,arg))return verbs[i].button;
 return 0;
}
static int verbStrings(size_t i,const wchar_t*exe,wchar_t*path,wchar_t*cmd){
 if(i>=FT_COUNT||!*exe||wcslen(exe)>=245||wcschr(exe,L'"')||wcschr(exe,L'%'))return 0;
 return swprintf(path,256,L"Software\\Classes\\%ls\\shell\\%ls",verbs[i].type,verbs[i].id)>0&&
        swprintf(cmd,600,L"\"%ls\" %ls \"%%1\"",exe,verbs[i].arg)>0;
}
#ifdef _WIN32
#include <shlobj.h>
static const WCHAR ownerValue[]=L"FTCompressLabOwner";
static const WCHAR ownerName[]=L"FTCompressLab.Menu.v1";
static int writeString(HKEY h,LPCWSTR key,LPCWSTR value){
 return RegSetValueExW(h,key,0,REG_SZ,(const BYTE*)value,(DWORD)((wcslen(value)+1)*sizeof(WCHAR)))==ERROR_SUCCESS;
}
// 0 absent, 1 our verb, -1 unknown or unreadable. Never touch unowned keys.
static int verbState(LPCWSTR path){
 HKEY h;LONG rc=RegOpenKeyExW(HKEY_CURRENT_USER,path,0,KEY_QUERY_VALUE,&h);
 if(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND)return 0;
 if(rc!=ERROR_SUCCESS)return -1;
 WCHAR buf[64]={0};DWORD size=sizeof buf,type=0;
 rc=RegQueryValueExW(h,ownerValue,NULL,&type,(BYTE*)buf,&size);
 RegCloseKey(h);
 return rc==ERROR_SUCCESS&&type==REG_SZ&&size==sizeof ownerName&&!memcmp(buf,ownerName,size)?1:-1;
}
static int removeVerb(LPCWSTR path){
 int state=verbState(path);if(state!=1)return state==0;
 WCHAR child[300];swprintf(child,300,L"%ls\\command",path);
 LONG rc=RegDeleteKeyW(HKEY_CURRENT_USER,child);
 if(rc!=ERROR_SUCCESS&&rc!=ERROR_FILE_NOT_FOUND&&rc!=ERROR_PATH_NOT_FOUND)return 0;
 return RegDeleteKeyW(HKEY_CURRENT_USER,path)==ERROR_SUCCESS;
}
static int addVerb(size_t i,LPCWSTR path,LPCWSTR cmd,LPCWSTR exe){
 HKEY h,sub;DWORD how;
 if(RegCreateKeyExW(HKEY_CURRENT_USER,path,0,NULL,0,KEY_WRITE,NULL,&h,&how)!=ERROR_SUCCESS)return 0;
 if(how!=REG_CREATED_NEW_KEY){RegCloseKey(h);return 0;}
 int owned=writeString(h,ownerValue,ownerName);
 int ok=owned&&writeString(h,L"MUIVerb",verbs[i].label)&&writeString(h,L"MultiSelectModel",L"Single")&&writeString(h,L"Icon",exe);
 if(ok){
  ok=RegCreateKeyExW(h,L"command",0,NULL,0,KEY_WRITE,NULL,&sub,NULL)==ERROR_SUCCESS;
  if(ok){ok=writeString(sub,NULL,cmd);RegCloseKey(sub);}
 }
 RegCloseKey(h);
 if(!ok){if(owned)removeVerb(path);else RegDeleteKeyW(HKEY_CURRENT_USER,path);}
 return ok;
}
static void menuDialog(HWND win){
 WCHAR exe[260],path[FT_COUNT][256],cmd[FT_COUNT][600];
 DWORD len=GetModuleFileNameW(NULL,exe,260);
 if(!len||len>=245)return;
 LPCWSTR legacy=L"Software\\Classes\\SystemFileAssociations\\.ftz\\shell\\FTCompressLab.Test";
 int oldTest=verbState(legacy)==1;
 int installed=oldTest;
 for(size_t i=0;i<FT_COUNT;i++){
  if(!verbStrings(i,exe,path[i],cmd[i])){
   MessageBoxW(win,L"請將程式放到較短且不含百分號的路徑。",L"FT Compress",MB_ICONWARNING);return;
  }
  int state=verbState(path[i]);
  if(state<0){MessageBoxW(win,L"選單登錄項目衝突或無法讀取，未變更設定。",L"FT Compress",MB_ICONWARNING);return;}
  installed+=state;
 }
 if(!installed){
  WCHAR file[320];LPCWSTR deps[]={L"ftz.exe",L"7z.exe",L"7z.dll",L"7zG.exe"};
  for(unsigned j=0;j<4;j++){
   wcscpy(file,exe);swprintf(wcsrchr(file,L'\\'),64,L"\\engine\\%ls",deps[j]);
   DWORD attr=GetFileAttributesW(file);
   if(attr==INVALID_FILE_ATTRIBUTES||(attr&FILE_ATTRIBUTE_DIRECTORY)){
    MessageBoxW(win,L"請先完整解壓縮程式包並保留 engine 資料夾。",L"FT Compress",MB_ICONWARNING);return;
   }
  }
 }
 LPCWSTR question=installed?
 L"移除目前帳號的 FT Compress 右鍵選單？\n\n這不會刪除程式或壓縮檔。":
 L"為目前帳號加入檔案總管右鍵選單？\n\n• 檔案或資料夾：壓縮（預選 ZIP）\n• 支援的壓縮檔：解壓縮到新資料夾\n\n請先把程式放在固定位置。這不會更改預設開啟程式。";
 if(MessageBoxW(win,question,L"FT Compress  /  右鍵選單",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
 int ok=1;
 if(installed){
  for(size_t i=0;i<FT_COUNT;i++)if(!removeVerb(path[i]))ok=0;
  if(oldTest&&!removeVerb(legacy))ok=0;
 }else{
  for(size_t i=0;i<FT_COUNT;i++)if(!addVerb(i,path[i],cmd[i],exe)){
   ok=0;while(i)removeVerb(path[--i]);break;
  }
 }
 SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,NULL,NULL);
 MessageBoxW(win,!ok?L"無法完成變更。請確認權限，再按一次「右鍵選單」檢查。":
  installed?L"已移除舊選單。如需使用這個版本，請再按一次「Windows 右鍵選單」加入。":L"已加入右鍵選單。Windows 11 可在「顯示其他選項」找到。再按一次「右鍵選單」即可移除。",
  L"FT Compress",ok?MB_ICONINFORMATION:MB_ICONWARNING);
}
#endif
#endif
