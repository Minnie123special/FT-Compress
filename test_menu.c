#include <assert.h>
#include <string.h>
#include "menu.h"
int main(void){
 wchar_t path[256],cmd[600],prev[FT_COUNT][256];
 int n[3]={0};
 const wchar_t *exe=L"C:\\中文 測試 & 1\\FTCompress.exe";
 for(size_t i=0;i<FT_COUNT;i++){
  assert(verbStrings(i,exe,path,cmd));
  assert(!wcsncmp(path,L"Software\\Classes\\",17));
  assert(wcsstr(path,L"\\shell\\FTCompressLab."));
  for(size_t j=0;j<i;j++)assert(wcscmp(path,prev[j]));
  wcscpy(prev[i],path);
  assert(shellButton(verbs[i].arg)==verbs[i].button);
  assert(*cmd=='"'&&!wcsncmp(cmd+1,exe,wcslen(exe)));
  assert(!wcscmp(cmd+wcslen(cmd)-5,L" \"%1\""));
  switch(verbs[i].button){
   case 12:assert(wcsstr(cmd,L"\" --ft-pack "));n[0]++;break;
   case 13:assert(wcsstr(cmd,L"\" --ft-extract "));n[1]++;break;
   case 15:assert(wcsstr(cmd,L"\" --ft-test "));n[2]++;break;
   default:assert(0);
  }
 }
 assert(n[0]==2&&n[1]==9&&n[2]==1);
 assert(!shellButton(L"--unexpected"));
 assert(!verbStrings(0,L"C:\\%1\\fake.exe",path,cmd));
 assert(!verbStrings(0,L"bad\"arg",path,cmd));
 puts("12 distinct Explorer registrations and launch argument mappings passed");
}
