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

#include "desktop.hpp"
#include <commctrl.h>

Path choose(HWND h,bool output){
 wchar_t buf[4096]{};
 wstring initial;
 if(output){
  auto g=library.game();auto base=g->title+L" - Native";
  Path dir=self.parent_path()/"exports";
  if(g->current()&&g->current()->live)dir=g->current()->path.parent_path();
  initial=dir.wstring();wstring name=base+L".exe";
  for(int i=2;fs::exists(dir/name);i++)name=base+L" ("+to_wstring(i)+L").exe";
  lstrcpynW(buf,name.c_str(),4096);
 }
 OPENFILENAMEW box{sizeof(box)};box.hwndOwner=h;box.lpstrFile=buf;box.nMaxFile=4096;
 box.lpstrFilter=output?L"Windows application\0*.exe\0":L"PS1 games\0*.cue;*.bin;*.iso;*.exe\0";
 box.lpstrInitialDir=output?initial.c_str():nullptr;
 box.lpstrDefExt=output?L"exe":nullptr;box.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(output?0:OFN_FILEMUSTEXIST);
 if(output?GetSaveFileNameW(&box):GetOpenFileNameW(&box))return buf;
 return {};
}
struct Result{Path path;bool importing;Analysis analysis;string error;};
void work(Path path,bool importing){
 if(path.empty()||busy)return;
 auto source=importing?path:library.game()->source;
 busy=true;
 flash(importing?L"Analyzing game and looking for previous exports…":L"Creating your Windows build…");
 syncUI();
 thread([source,path,importing]{
  auto result=new Result{path,importing};
  try{
   if(importing)result->analysis=analyzeGame(path);
   else{
    auto check=analyzeGame(source);
    require(check.ready&&(check.profile.empty()?tet:Path(check.profile).stem().string())==library.game()->id,"Source changed. Please import this game again.");
    build(source,path);
   }
  }catch(exception& e){result->error=e.what();}
  PostMessageW(mainWindow,WM_APP,0,(LPARAM)result);
 }).detach();
}
void command(int id){
 if(busy)return;
 auto g=library.game();auto file=g?g->current():nullptr;
 flash();
 if(id==1){work(choose(mainWindow,false),true);return;}
 if(id==2&&g&&g->ready){work(choose(mainWindow,true),false);return;}
 if(id==3&&file){
  file->check();syncUI();require(file->live,"This build has moved or changed. Please export a fresh copy.");
  require((INT_PTR)ShellExecuteW(mainWindow,L"open",file->path.c_str(),nullptr,file->path.parent_path().c_str(),SW_SHOW)>32,"Unable to launch this build.");
 }else if(id==4&&g){
  require(available(g->profile()),"Import the source again to regenerate the profile.");
  ShellExecuteW(mainWindow,L"open",L"notepad.exe",(L"\""+g->profile().wstring()+L"\"").c_str(),nullptr,SW_SHOW);
 }else if(id==5&&file){
  require((INT_PTR)ShellExecuteW(mainWindow,L"open",L"explorer.exe",(L"/select,\""+file->path.wstring()+L"\"").c_str(),nullptr,SW_SHOW)>32,"Unable to open folder.");
 }else if(id==6||id==7)firstGame=clamp(firstGame+(id==6?-5:5),0,max(0,(int(library.games.size())-1)/5*5));
 else if((id==8||id==9)&&g)firstFile=clamp(firstFile+(id==8?-3:3),0,max(0,(int(g->files.size())-1)/3*3));
 else if(id>=10&&id<15&&firstGame+id-10<int(library.games.size())){
  library.selected=firstGame+id-10;g=library.game();g->refresh();reveal();
  if(!g->ready)flash(wide(g->hint),true);
  else if(!available(g->source))flash(L"Import the original PS1 file to create another build.");
  library.save();
 }else if(id>=20&&id<23&&g&&firstFile+id-20<int(g->files.size())){
  g->active=firstFile+id-20;g->current()->check();library.save();
 }
 syncUI();
}
LRESULT CALLBACK buttonProc(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
 if(msg==WM_MOUSEMOVE&&hover!=GetDlgCtrlID(h)){
  hover=GetDlgCtrlID(h);TRACKMOUSEEVENT e{sizeof(e),TME_LEAVE,h,0};TrackMouseEvent(&e);InvalidateRect(h,nullptr,FALSE);
 }
 if(msg==WM_MOUSELEAVE){if(hover==GetDlgCtrlID(h))hover=0;InvalidateRect(h,nullptr,FALSE);}
 if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}
 if(msg==WM_ERASEBKGND)return 1;
 return DefSubclassProc(h,msg,w,l);
}
template<typename Fn>void paint(HDC dc,int w,int h,Fn fn){
 auto mem=CreateCompatibleDC(dc);auto bitmap=CreateCompatibleBitmap(dc,w,h);auto old=SelectObject(mem,bitmap);
 {Canvas c(mem,zoom);c.g.Clear(color(bg));fn(c);}
 BitBlt(dc,0,0,w,h,mem,0,0,SRCCOPY);SelectObject(mem,old);DeleteObject(bitmap);DeleteDC(mem);
}
LRESULT CALLBACK studio(HWND h,UINT m,WPARAM w,LPARAM l){
 try{
 switch(m){
 case WM_CREATE:{
  mainWindow=h;
  for(auto b:buttons){
   HWND item=CreateWindowW(L"BUTTON",b.name,WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,px(b.x),px(b.y),px(b.w),px(b.h),h,(HMENU)(INT_PTR)b.id,GetModuleHandleW(nullptr),nullptr);
   SetWindowSubclass(item,buttonProc,1,0);
  }
  DragAcceptFiles(h,TRUE);reveal();syncUI();return 0;
 }
 case WM_DROPFILES:{
  HDROP drop=(HDROP)w;wchar_t path[32768]{};
  DragQueryFileW(drop,0,path,32768);DragFinish(drop);work(path,true);return 0;
 }
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{
  PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);
  paint(dc,px(W),px(H),paintPage);EndPaint(h,&ps);return 0;
 }
 case WM_DRAWITEM:{
  auto d=(DRAWITEMSTRUCT*)l;
  for(auto b:buttons)if(b.id==int(d->CtlID)){
   paint(d->hDC,px(b.w),px(b.h),[&](Canvas& c){paintButton(c,b.id,b.w,b.h,!(d->itemState&ODS_DISABLED),d->itemState&ODS_SELECTED,d->itemState&ODS_FOCUS);});
   break;
  }
  return TRUE;
 }
 case WM_COMMAND:if(HIWORD(w)==BN_CLICKED)command(LOWORD(w));return 0;
 case WM_APP:{
  busy=false;unique_ptr<Result> result((Result*)l);
  if(!result->error.empty())flash(wide(result->error),true);
  else if(result->importing){
   library.import(result->path,result->analysis);
   auto& g=*library.game();
   if(!g.ready)flash(wide(g.hint),true);
   else if(g.count())flash(L"Already in your library. Select a build to play or export a new copy.");
   else flash(L"Game added to your library. Choose Export EXE to create a Windows build.");
  }else{
   library.exported(result->path);flash(L"Export complete. Your new build is selected.");
  }
  reveal();syncUI();return 0;
 }
 case WM_CLOSE:if(busy){flash(L"Please wait until the current operation finishes.");syncUI();return 0;}break;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 }catch(exception& e){flash(wide(e.what()),true);syncUI();}
 return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int){
 SetProcessDPIAware();
 wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);self=path;
 int argc;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);
 bool cli=argc==4&&wstring(args[1])==L"--export";
 try{
  if(argc==3&&wstring(args[1])==L"--analyze"){auto a=analyzeGame(fs::absolute(args[2]));return a.ready?0:2;}
  library.load();
  if(cli){
   auto source=fs::absolute(args[2]),dest=fs::absolute(args[3]);auto a=analyzeGame(source);
   require(a.ready,a.hint);build(source,dest);library.import(source,a);library.exported(dest);return 0;
  }
  gp::GdiplusStartupInput opts;ULONG_PTR token;
  require(gp::GdiplusStartup(&token,&opts,nullptr)==gp::Ok,"Graphics startup failed.");
  RECT workArea{};SystemParametersInfoW(SPI_GETWORKAREA,0,&workArea,0);
  int sw=workArea.right-workArea.left,sh=workArea.bottom-workArea.top;
  auto screen=GetDC(nullptr);int dpi=GetDeviceCaps(screen,LOGPIXELSX);ReleaseDC(nullptr,screen);
  zoom=min({float(dpi)/96.f,(sw-32.f)/W,(sh-66.f)/H});
  DWORD style=WS_CAPTION|WS_MINIMIZEBOX|WS_SYSMENU|WS_VISIBLE|WS_CLIPCHILDREN;
  RECT rc{0,0,px(W),px(H)};AdjustWindowRect(&rc,style,FALSE);
  int width=rc.right-rc.left,height=rc.bottom-rc.top;
  WNDCLASSW c{};c.lpfnWndProc=studio;c.hInstance=inst;c.lpszClassName=L"RetroPortStudio";c.hCursor=LoadCursor(nullptr,IDC_ARROW);
  RegisterClassW(&c);
  auto h=CreateWindowW(c.lpszClassName,L"RetroPort  |  Game library",style,workArea.left+(sw-width)/2,workArea.top+(sh-height)/2,width,height,nullptr,nullptr,inst,nullptr);
  require(h,"Could not start RetroPort.");
  MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){
   if(msg.message==WM_KEYDOWN&&msg.wParam=='O'&&GetKeyState(VK_CONTROL)<0){command(1);continue;}
   if(msg.message==WM_KEYDOWN&&msg.wParam==VK_RETURN&&GetDlgCtrlID(msg.hwnd)>0){SendMessageW(msg.hwnd,BM_CLICK,0,0);continue;}
   if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  }
  gp::GdiplusShutdown(token);
  return 0;
 }catch(exception& e){
  if(cli)fprintf(stderr,"%s\n",e.what());
  else MessageBoxA(nullptr,e.what(),"RetroPort",MB_ICONERROR);return 1;
 }
}




