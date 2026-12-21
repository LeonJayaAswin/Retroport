// Integration check for the real library button handlers with isolated save data.
// Record the launch request instead of opening a second live game.
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <cassert>
std::wstring launched;
HINSTANCE recordLaunch(HWND,LPCWSTR,LPCWSTR,LPCWSTR args,LPCWSTR,int){
 launched=args;return (HINSTANCE)33;
}
#define ShellExecuteW recordLaunch
#include "studio.cpp"
#undef ShellExecuteW
int wmain(int n,wchar_t** argv){
 assert(n==4);
 self=fs::absolute(argv[1]);
 library.db=self.parent_path()/"tests"/"slots"/"ui"/"index";
 auto cards=library.db.parent_path()/"Cards";
 fs::create_directories(cards);
 mainWindow=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,400,300,nullptr,nullptr,nullptr,nullptr);
 assert(mainWindow);
 for(auto id:{16,17})assert(CreateWindowW(L"BUTTON",L"",WS_CHILD,0,0,50,30,mainWindow,(HMENU)(INT_PTR)id,nullptr,nullptr));
 for(int i=2;i<n;++i){
  auto src=fs::absolute(argv[i]);Game g;g.id=string(64,i==2?'e':'f');g.source=src;
  library.games.push_back(g);library.selected=i-2;
  auto path=slots::path(cards,g.id,1);
  syncUI();
  if(!fs::exists(path))assert(!IsWindowEnabled(GetDlgItem(mainWindow,16)));
  ofstream(path)<<"isolated marker";
  syncUI();
  for(int id:{16,17}){
   assert(IsWindowEnabled(GetDlgItem(mainWindow,id)));
   command(id);
   auto expected=L"\""+src.wstring()+L"\" "+wide(g.id)+(id==16?L" --continue":L" --slots");
   assert(launched==expected);
  }
 }
 puts("PASS: both games, library button states and quoted launch arguments");
}
