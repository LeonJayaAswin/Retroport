#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <xinput.h>
#include <mmsystem.h>
#include <filesystem>
#include <map>
#include <vector>
#include <algorithm>
#include <fstream>
#include <chrono>
#include <thread>
#include <stdexcept>
#include "../native/display.hpp"
using namespace std;
namespace fs=std::filesystem;
#if __has_include("generated.hpp")
#include "generated.hpp"
#endif
#include "bios.hpp"
#include "gamehost.hpp"
#include "controls.hpp"
void host_present();

Display output;
HWND window;
ofstream report;
int frame=0;
fs::path folder;
struct Done{};
auto deadline=chrono::steady_clock::now();
void snapshot(){
 auto w=overlay.W,h=overlay.H;
 ofstream file(folder/("native-"+to_string(frame)+".bmp"),ios::binary);
 BITMAPFILEHEADER bf{0x4d42,DWORD(54+w*h*4),0,0,54};
 BITMAPINFOHEADER bi{40,w,-h,1,32,BI_RGB};
 file.write((char*)&bf,14);file.write((char*)&bi,40);file.write((char*)overlay.screen,w*h*4);
}
void drawFrame(){
 overlay.paint();
 for(int i=0;i<overlay.W*overlay.H;i++){
  U c=overlay.screen[i];output.pixels[i]=0xff000000|(output.bgra?c:((c&255)<<16)|(c&0xff00)|((c>>16)&255));
 }
 output.present();
}
#ifdef RP_PONG
#include "pong.hpp"
#endif
#ifdef RP_STREAM
#include "disc_stream.hpp"
unique_ptr<retroport::DiscStream> assets;
#endif
#ifdef RP_STATIC
void rp_read(){
 // a0 = LBA, a1 = byte offset, a2 = destination, a3 = count.
 if(r[7]>sizeof arena)throw runtime_error("Disc request too large");
 assets->read(r[4],uint64_t(r[5])+r[7],r[5],(char*)ptr(r[6],r[7]),r[7]);
 r[2]=r[7];
}
void rp_present(){
 memcpy(canvas,ptr(r[4],sizeof canvas),sizeof canvas);
 host_present();
}
#endif
#include "game.inc"
void runCheck(){
#ifdef RP_STATIC
 if(frame==0||frame==599)report<<"frame "<<frame<<" pixel "<<canvas[0][0]<<endl;
 if(frame==599){report<<"PASS: 600 frames presented"<<endl;throw Done{};}
#elif defined(RP_PONG)
 checkPong();
#else
 auto key=[](int k){SendMessageW(window,WM_KEYDOWN,k,0);SendMessageW(window,WM_KEYUP,k,0);};
 if(frame==0){
  drawFrame();snapshot();
  key(VK_F1);key(VK_RETURN);key('P');
  for(int i=0;i<5;i++)key(VK_DOWN);
  key(VK_RETURN);SendMessageW(window,WM_LBUTTONDOWN,0,0);SendMessageW(window,WM_LBUTTONUP,0,0);
  key(VK_RIGHT);key(VK_RETURN);simPad=32768;input();simPad=0;input();
  drawFrame();frame=1;snapshot();key(VK_ESCAPE);
  settings(false);
  if(keys[0]!='P'||keys[5]!=VK_LBUTTON||pads[5]!=32768)throw runtime_error("Rebinding failed");
  report<<"Binding restore: P, LMB, Xbox Y"<<endl;
 }
 if(frame==2){simPad=4096;input();drawFrame();snapshot();simPad=0;}
 if(frame==3){xbox=false;drawFrame();snapshot();}
 if(frame==6)SendMessageW(window,WM_KEYDOWN,'P',0);
 if(frame==8)SendMessageW(window,WM_KEYUP,'P',0);
 if(frame==14)SendMessageW(window,WM_LBUTTONDOWN,0,0);
 if(frame==16)SendMessageW(window,WM_LBUTTONUP,0,0);
 if(frame==210)simPad=32768;
 if(frame==212)simPad=0;
 if(frame==242||frame==305||frame==356)press(VK_UP);
 if(frame==244||frame==307||frame==358)down[VK_UP]=false;
 if(frame==270||frame==330)press(VK_LEFT);
 if(frame==290||frame==350)down[VK_LEFT]=false;
 if(current[1]||load<U>(0x800aaba0+1152))throw runtime_error("Spurious P2 input: "+to_string(current[1]));
 if(frame==12||frame==32||frame==100||frame==240||frame==599)snapshot();
 if(frame%30==0||frame==599)report<<"frame "<<frame<<" mode "<<load<U>(0x800aaba0)<<" menu "<<load<U>(0x800aaba4)<<" score "<<topScore<<" audio peak "<<peak<<endl;
 if(frame==599){
  if(!topScore||!peak||load<U>(0x800aaba0)!=1)throw runtime_error("Gameplay check failed");
  report<<"PASS: native game, input, scoring and audio"<<endl;
  throw Done{};
 }
#endif
}
void host_present(){
#ifndef RP_STATIC
 compose();
#endif
 do{
  MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  if(!running)throw Done{};
  if(IsIconic(window)||(!testing&&!focused)){Sleep(30);continue;}
  if(testing)runCheck();
  input();drawFrame();
  if(!editing)audio.mix();
  deadline+=chrono::microseconds(16667);
  if(chrono::steady_clock::now()>deadline+chrono::milliseconds(50))deadline=chrono::steady_clock::now();
  this_thread::sleep_until(deadline);
 }while(editing||IsIconic(window)||(!testing&&!focused));
 prompts.clear();frame++;
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR command,int){
 SetProcessDPIAware();
 wchar_t exe[32768];GetModuleFileNameW(nullptr,exe,32768);
 folder=fs::path(exe).parent_path();testing=wstring(command)==L"--test";
 try{
  if(testing)report.open(folder/"native-test.log");
  ifstream in(fs::path(exe),ios::binary);
#ifdef RP_STREAM
  char magic[8];in.seekg(-8,ios::end);
  if(!in.read(magic,8)||memcmp(magic,"RPSTRM01",8))throw runtime_error("Incomplete stream");
  auto total=fs::file_size(exe);
  if(total<rpBytes+8)throw runtime_error("Truncated stream");
  assets=make_unique<retroport::DiscStream>(exe,total-8-rpBytes,rpBytes,rpSector,rpSkip);
#ifdef RP_STATIC
  const wchar_t* title=L"RetroPort  |  Native x64  -  F1 Controls";
  const char* ini="Homebrew.ini";
  const U dest=rpBase;
#elif defined(RP_PONG)
  const wchar_t* title=L"PSX Pong  |  Native x64  -  F1 Controls";
  const char* ini="Pong.ini";
  const U dest=0x103b0;
#else
  const wchar_t* title=L"Tetrade  |  Native x64  -  F1 Controls";
  const char* ini="Tetrade.ini";
  const U dest=dataStart;
#endif
  assets->read(0,rpOffset+rpSize,rpOffset,(char*)ptr(dest,rpSize),rpSize);
  if(testing)report<<"Embedded stream: "<<rpBytes<<" bytes, loaded "<<rpSize<<endl;
#elif defined(RP_PONG)
  const wchar_t* title=L"PSX Pong  |  Native x64   -   F1  Controls";
  const char* ini="Pong.ini";
  char tag[7];in.seekg(-7,ios::end);if(!in.read(tag,7)||memcmp(tag,"RP-PONG",7))throw runtime_error("Incomplete export");
#else
  const wchar_t* title=L"Tetrade   |   Native x64     -     F1  Controls";
  const char* ini="Tetrade.ini";
  in.seekg(-streamoff(dataLen),ios::end);in.read((char*)arena+dataStart,dataLen);
  if(!in||memcmp(arena+dataStart,"%6d",4))throw runtime_error("Tetrade assets missing");
#endif
  wchar_t root[MAX_PATH];SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,root);
  fs::path dir=testing?folder:fs::path(root)/"RetroPort";
  fs::create_directories(dir);config=(dir/(testing?"test-keys.ini":ini)).wstring();settings(false,testing);
  WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=proc;wc.lpszClassName=L"NativeTetrade";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);
  int width=GetSystemMetrics(SM_CYSCREEN)>=870?960:720;
  RECT bounds{0,0,width,width*3/4+54};
  DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;AdjustWindowRect(&bounds,style,FALSE);
  window=CreateWindowW(wc.lpszClassName,title,style,CW_USEDEFAULT,CW_USEDEFAULT,bounds.right-bounds.left,bounds.bottom-bounds.top,nullptr,nullptr,inst,nullptr);
  ShowWindow(window,SW_SHOW);output.init(window);overlay.init(output.extent.width,output.extent.height);audio.init();
  if(testing)report<<"Vulkan: "<<output.gpu<<" audio="<<bool(audio.h)<<endl;
  r[29]=0x801ff000;
  timeBeginPeriod(1);game_game_main();
  if(testing)return 2;
 }catch(Done&){timeEndPeriod(1);return testing&&frame!=599?2:0;}
 catch(exception& e){
  if(testing)report<<"ERROR frame "<<frame<<": "<<e.what()<<endl;
  else MessageBoxA(nullptr,e.what(),"RetroPort",MB_ICONERROR);
  return 1;
 }
 return 0;
}
