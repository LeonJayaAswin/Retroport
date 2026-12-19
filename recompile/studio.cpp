#define NOMINMAX

#define _UNICODE
#include <windows.h>
#include <commdlg.h>
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <thread>
#include <chrono>
#include <map>
#include <vector>
#include <algorithm>
#include "export.hpp"

Path source,profilePath;
HWND profileButton;
HWND label,status,exportButton,launchButton;
Path exported;
HFONT bodyFont,large;
HBRUSH dark;
bool busy=false;
HWND control(HWND parent,const wchar_t* type,const wchar_t* text,int x,int y,int w,int h,int id=0,HFONT font=nullptr){
 HWND item=CreateWindowW(type,text,WS_VISIBLE|WS_CHILD|(id?WS_TABSTOP|BS_OWNERDRAW:SS_NOPREFIX),x,y,w,h,parent,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
 SendMessageW(item,WM_SETFONT,(WPARAM)(font?font:bodyFont),TRUE);return item;
}
Path choose(HWND h,bool output){
 wchar_t buf[4096]{};
 if(output)lstrcpynW(buf,(source.stem().wstring()+L" - Native.exe").c_str(),4096);
 OPENFILENAMEW box{sizeof(box)};box.hwndOwner=h;box.lpstrFile=buf;box.nMaxFile=4096;
 box.lpstrFilter=output?L"Windows application\0*.exe\0":L"PS1 games\0*.cue;*.bin;*.iso;*.exe\0";
 box.lpstrDefExt=output?L"exe":nullptr;box.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(output?0:OFN_FILEMUSTEXIST);
 if(output?GetSaveFileNameW(&box):GetOpenFileNameW(&box))return buf;
 return {};
}
LRESULT CALLBACK studio(HWND h,UINT m,WPARAM w,LPARAM l){
 try{
 if(m==WM_CREATE){
  control(h,L"STATIC",L"RETROPORT     /     PLAYSTATION  1                                      WINDOWS  x64",36,28,620,26);
  control(h,L"STATIC",L"Recompile for Windows",34,70,620,60,0,large);
  control(h,L"STATIC",L"Automatic profile analysis    /    MIPS to native x86-64\nChoose a PS1 CUE, BIN, ISO or PS-X EXE.",36,136,610,50);
  label=control(h,L"STATIC",L"No game selected",36,204,610,62);
  control(h,L"BUTTON",L"1    Import game",36,278,176,52,1);
  exportButton=control(h,L"BUTTON",L"2    Export EXE",228,278,180,52,2);
  launchButton=control(h,L"BUTTON",L"3    Play",424,278,180,52,3);
  EnableWindow(exportButton,FALSE);EnableWindow(launchButton,FALSE);
  status=control(h,L"STATIC",L"Native Vulkan game   /   Press F1 inside the game to bind keyboard, mouse or Xbox controls.",36,355,605,60);
  profileButton=control(h,L"BUTTON",L"View profile",36,420,160,38,4);EnableWindow(profileButton,FALSE);
  return 0;
 }
 if(m==WM_CTLCOLORSTATIC){SetTextColor((HDC)w,(HWND)l==label?RGB(101,240,202):RGB(227,230,249));SetBkMode((HDC)w,TRANSPARENT);return (LRESULT)dark;}
 if(m==WM_DRAWITEM){
  auto d=(DRAWITEMSTRUCT*)l;bool disabled=d->itemState&ODS_DISABLED;
  auto brush=CreateSolidBrush(disabled?RGB(44,48,66):d->itemState&ODS_SELECTED?RGB(94,191,166):RGB(124,246,207));
  FillRect(d->hDC,&d->rcItem,brush);DeleteObject(brush);
  wchar_t text[128];GetWindowTextW(d->hwndItem,text,128);
  SetBkMode(d->hDC,TRANSPARENT);SetTextColor(d->hDC,disabled?RGB(156,163,182):RGB(12,25,29));
  DrawTextW(d->hDC,text,-1,&d->rcItem,DT_CENTER|DT_VCENTER|DT_SINGLELINE);return TRUE;
 }
 if(m==WM_COMMAND&&!busy){
  if(LOWORD(w)==1){
   auto p=choose(h,false);if(p.empty())return 0;
   EnableWindow(profileButton,FALSE);EnableWindow(exportButton,FALSE);EnableWindow(launchButton,FALSE);
   SetWindowTextW(label,L"Analyzing executable and inferring services...");
   SetWindowTextW(status,L"");UpdateWindow(h);
   auto a=analyzeGame(p);
   source=p;SetWindowTextA(label,a.summary.c_str());SetWindowTextA(status,a.hint.c_str());
   EnableWindow(exportButton,a.ready);
   if(!a.profile.empty()){
    profilePath=self.parent_path()/"profiles"/a.profile;
    EnableWindow(profileButton,TRUE);
   }
  }else if(LOWORD(w)==4){
   ShellExecuteW(h,L"open",L"notepad.exe",(L"\""+profilePath.wstring()+L"\"").c_str(),nullptr,SW_SHOW);
  }else if(LOWORD(w)==2){
   auto p=choose(h,true);if(p.empty())return 0;
   busy=true;exported=p;EnableWindow(exportButton,FALSE);EnableWindow(launchButton,FALSE);EnableWindow(GetDlgItem(h,1),FALSE);
   SetWindowTextW(status,toolchain()?L"Translating MIPS and compiling x64 with Clang...":L"Linking verified native code and game assets...");
   thread([h]{
    auto err=new string;
    try{build(source,exported);}catch(exception& e){*err=e.what();}
    PostMessageW(h,WM_APP,0,(LPARAM)err);
   }).detach();
  }else if(LOWORD(w)==3){
   require((INT_PTR)ShellExecuteW(h,L"open",exported.c_str(),nullptr,exported.parent_path().c_str(),SW_SHOW)>32,"Unable to start exported game.");
  }
  return 0;
 }
 if(m==WM_APP){
  busy=false;EnableWindow(exportButton,TRUE);EnableWindow(GetDlgItem(h,1),TRUE);
  unique_ptr<string> err((string*)l);EnableWindow(launchButton,err->empty());
  if(err->empty())SetWindowTextW(status,(L"Exported to "+exported.wstring()).c_str());
  else SetWindowTextA(status,err->c_str());return 0;
 }
 if(m==WM_CLOSE&&busy)return 0;
 if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
 }catch(exception& e){MessageBoxA(h,e.what(),"RetroPort",MB_ICONERROR);}
 return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int){
 SetProcessDPIAware();
 wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);self=path;
 int argc;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);
 bool cli=argc==4&&wstring(args[1])==L"--export";
 try{
  if(argc==3&&wstring(args[1])==L"--analyze"){auto a=analyzeGame(fs::absolute(args[2]));return a.ready?0:2;}
  if(cli){build(fs::absolute(args[2]),fs::absolute(args[3]));return 0;}
  bodyFont=CreateFontW(-17,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  large=CreateFontW(-40,0,0,0,700,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  dark=CreateSolidBrush(RGB(19,21,33));
  WNDCLASSW c{};c.lpfnWndProc=studio;c.hInstance=inst;c.hbrBackground=dark;c.lpszClassName=L"RetroPortStudio";c.hCursor=LoadCursor(nullptr,IDC_ARROW);
  RegisterClassW(&c);
  auto h=CreateWindowW(c.lpszClassName,L"RetroPort  |  Native compiler",WS_CAPTION|WS_MINIMIZEBOX|WS_SYSMENU|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,692,520,nullptr,nullptr,inst,nullptr);
  require(h,"Could not start RetroPort.");
  MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
  return 0;
 }catch(exception& e){
  if(cli)fprintf(stderr,"%s\n",e.what());
  else MessageBoxA(nullptr,e.what(),"RetroPort",MB_ICONERROR);return 1;
 }
}



