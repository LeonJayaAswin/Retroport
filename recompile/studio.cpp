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
#include <shobjidl.h>
Path chooseFolder(HWND owner){
 IFileOpenDialog* picker=nullptr;
 require(SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&picker))),"Cannot open folder picker");
 DWORD opts=0;picker->GetOptions(&opts);
 picker->SetOptions(opts|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR);
 picker->SetTitle(L"Select a PS1 game folder");picker->SetOkButtonLabel(L"Import folder");
 Path path;
 if(SUCCEEDED(picker->Show(owner))){
  IShellItem* item=nullptr;
  if(SUCCEEDED(picker->GetResult(&item))){
   PWSTR name=nullptr;
   if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&name))){path=name;CoTaskMemFree(name);}
   item->Release();
  }
 }
 picker->Release();return path;
}
void addScan(const Scan& scan){
 for(auto it=scan.games.rbegin();it!=scan.games.rend();++it)library.import(it->first,it->second);
 auto msg=to_wstring(scan.games.size())+L" disc(s) linked";
 if(!scan.warning.empty())msg+=L". Skipped "+wide(scan.warning);
 flash(msg,!scan.warning.empty());
}

Path choose(HWND h){
 wchar_t buf[4096]{};
 OPENFILENAMEW box{sizeof(box)};box.hwndOwner=h;box.lpstrFile=buf;box.nMaxFile=4096;
 box.lpstrFilter=L"PS1 games\0*.cue;*.bin;*.iso;*.img;*.exe\0";
 auto initial=self.parent_path()/"games";box.lpstrInitialDir=initial.c_str();
 box.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_FILEMUSTEXIST;
 if(GetOpenFileNameW(&box))return buf;
 return {};
}
struct Result{Path path;bool importing;Analysis analysis;string error;Scan scan;};
void work(Path path,bool importing){
 if(path.empty()||busy)return;
 auto source=importing?path:library.game()->source;
 busy=true;
 flash(importing?L"Analyzing game and looking for previous exports…":L"Creating your Windows build…");
 syncUI();
 thread([source,path,importing]{
  auto result=new Result{path,importing};
  try{
   if(importing&&fs::is_directory(path))analyzeGame(path,&result->scan);
   else if(importing)result->analysis=analyzeGame(path);
   else{
    auto check=analyzeGame(source);
    require(check.ready&&(check.profile.empty()?tet:Path(check.profile).stem().string())==library.game()->id,"Source changed. Please import this game again.");
    fs::create_directories(path.parent_path());build(source,path);
   }
  }catch(exception& e){result->error=e.what();}
  PostMessageW(mainWindow,WM_APP,0,(LPARAM)result);
 }).detach();
}
void command(int id){
 if(busy)return;
 auto g=library.game();auto file=g?g->current():nullptr;
 flash();
 if(id==9){work(chooseFolder(mainWindow),true);return;}
 if(id==1){work(choose(mainWindow),true);return;}
 if(g&&(id==16||id==17||id==8||(id==2&&!g->ready))){
  auto player=self.parent_path()/"RetroPortPlayer.exe";
  require(available(g->source)&&available(player),"Missing original disc or RetroPort player.");
  auto args=L"\""+g->source.wstring()+L"\" "+wide(g->id);
  if(id==16)args+=L" --continue";
  if(id==17)args+=L" --slots";
  require((INT_PTR)ShellExecuteW(mainWindow,L"open",player.c_str(),args.c_str(),player.parent_path().c_str(),SW_SHOW)>32,"Unable to open disc player.");
  return;
 }
 if(id==2&&g&&g->ready){
  if(file){file->check();if(file->live){syncUI();return;}}
  work(outputFor(g->id),false);return;
 }
 if(id==15&&g){
  auto text=L"Delete "+g->title+L" from your library?\n\nYour PS1 files, Windows game and controls will stay on disk. Import the game again to restore it.";
  if(MessageBoxW(mainWindow,text.c_str(),L"Delete game",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)==IDYES){
   library.forget();reveal();flash(L"Removed from library. Your files were kept.");syncUI();
  }
  return;
 }
 if(id==3&&file){
  file->check();syncUI();require(file->live,"This build has moved or changed. Please export a fresh copy.");
  require((INT_PTR)ShellExecuteW(mainWindow,L"open",file->path.c_str(),nullptr,file->path.parent_path().c_str(),SW_SHOW)>32,"Unable to launch this build.");
 }else if(id==4&&g){
  require(available(g->profile()),"Import the source again to regenerate the profile.");
  ShellExecuteW(mainWindow,L"open",L"notepad.exe",(L"\""+g->profile().wstring()+L"\"").c_str(),nullptr,SW_SHOW);
 }else if(id==5&&g){
  require((INT_PTR)ShellExecuteW(mainWindow,L"open",L"explorer.exe",(L"/select,\""+(file?file->path:g->source).wstring()+L"\"").c_str(),nullptr,SW_SHOW)>32,"Unable to open folder.");
 }else if(id==6||id==7)firstGame=clamp(firstGame+(id==6?-5:5),0,max(0,(int(library.games.size())-1)/5*5));
 else if(id>=10&&id<15&&firstGame+id-10<int(library.games.size())){
  library.selected=firstGame+id-10;g=library.game();g->refresh();reveal();
  if(!g->ready)flash(L"Play disc uses emulation. Press F1 in game to change controls.");
  else if(!available(g->source))flash(L"Import the original PS1 file to create another build.");
  library.save();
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
 case WM_ACTIVATE:if(LOWORD(w)!=WA_INACTIVE&&mainWindow&&!busy)syncUI();break;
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
  else if(!result->scan.games.empty())addScan(result->scan);
  else if(result->importing){
   library.import(result->path,result->analysis);
   auto& g=*library.game();
   if(!g.ready)flash(L"Play disc uses emulation. Press F1 in game to change controls.");
   else if(g.count())flash(L"Windows game found. Press Play to start.");
   else flash(L"Game added to your library. Choose Export EXE to create a Windows build.");
  }else{
   library.exported(result->path);flash(L"Export complete. Press Play to start.");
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
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 SetProcessDPIAware();
 wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);self=path;
 int argc;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);
 bool cli=argc==4&&wstring(args[1])==L"--export";
 try{
  if(argc==3&&wstring(args[1])==L"--analyze"){auto a=analyzeGame(fs::absolute(args[2]));return a.ready?0:2;}
  library.load();
  Path startupFolder;
  if(argc==3&&wstring(args[1])==L"--import"){
   auto src=fs::absolute(args[2]);
   if(fs::is_directory(src))startupFolder=src;
   else library.import(src,analyzeGame(src));
  }
  if(cli){
   auto source=fs::absolute(args[2]),dest=fs::absolute(args[3]);auto a=analyzeGame(source);
   require(a.ready,a.hint);library.import(source,a);
   auto existing=library.game()->current();
   if(existing&&existing->live){
    if(fs::exists(dest)&&fs::equivalent(dest,existing->path))return 0;
    throw runtime_error("Already exported: "+existing->path.u8string());
   }
   fs::create_directories(dest.parent_path());build(source,dest);library.exported(dest);return 0;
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
  if(!startupFolder.empty())work(startupFolder,true);
  MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){
   if(msg.message==WM_KEYDOWN&&msg.wParam=='O'&&GetKeyState(VK_CONTROL)<0){command(GetKeyState(VK_SHIFT)<0?9:1);continue;}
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




