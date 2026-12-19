#include "display.hpp"
#include <libretro.h>
#include <xinput.h>
#include <mmsystem.h>
#include <shlobj.h>
HWND window;
bool quit=false,paused=false,testing=false;
int frame=0,shown=0,changes=0;
uint64_t lastHash=0,audioFrames=0;
ofstream logFile;
Display* display;
retro_pixel_format pixelType=RETRO_PIXEL_FORMAT_0RGB1555;
map<string,string> options;
string videoError;
bool environment(unsigned c,void* p){
 switch(c){
  case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:pixelType=*(retro_pixel_format*)p;return pixelType<=RETRO_PIXEL_FORMAT_RGB565;
  case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
  case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:*(const char**)p=".";return true;
  case RETRO_ENVIRONMENT_GET_CAN_DUPE:*(bool*)p=true;return true;
  case RETRO_ENVIRONMENT_SET_VARIABLES:
   for(auto v=(retro_variable*)p;v->key;v++){
    string s=v->value;auto pos=s.find("; ");
    if(pos!=string::npos)options[v->key]=s.substr(pos+2,s.find('|')-pos-2);
   }return true;
  case RETRO_ENVIRONMENT_GET_VARIABLE:{
   auto v=(retro_variable*)p;
   if(!options.count(v->key)){v->value=nullptr;return false;}
   v->value=options[v->key].c_str();return true;
  }
  case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:*(bool*)p=false;return true;
  case RETRO_ENVIRONMENT_SET_MESSAGE:if(testing)logFile<<((retro_message*)p)->msg<<endl;return true;
  case RETRO_ENVIRONMENT_SHUTDOWN:quit=true;return true;
  default:return false;
 }
}
struct Sound{
 HWAVEOUT h{};
 struct Block{WAVEHDR header{};short samples[4096];} blocks[10];
 int index=0;
 void start(unsigned hz){
  WAVEFORMATEX wf{WAVE_FORMAT_PCM,2,hz,hz*4,4,16,0};
  if(waveOutOpen(&h,WAVE_MAPPER,&wf,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)h=nullptr;
 }
 void push(const int16_t* data,size_t n){
  audioFrames+=n;
  if(!h)return;
  while(n){
   auto& b=blocks[index];auto& head=b.header;
   if(head.dwFlags&WHDR_INQUEUE)return;
   if(head.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(h,&head,sizeof(head));
   auto count=min<size_t>(2048,n);memcpy(b.samples,data,count*4);
   head={};head.lpData=(char*)b.samples;head.dwBufferLength=DWORD(count*4);
   waveOutPrepareHeader(h,&head,sizeof(head));waveOutWrite(h,&head,sizeof(head));
   n-=count;data+=count*2;index=(index+1)%10;
  }
 }
 ~Sound(){if(h){waveOutReset(h);for(auto& b:blocks)waveOutUnprepareHeader(h,&b.header,sizeof(WAVEHDR));waveOutClose(h);}}
};
Sound* sound;
size_t audio(const int16_t* p,size_t n){sound->push(p,n);return n;}
void sample(int16_t l,int16_t r){static int16_t buf[1024];static int i=0;buf[i++]=l;buf[i++]=r;if(i==1024){audio(buf,512);i=0;}}
XINPUT_STATE pad{};
void poll(){if(XInputGetState(0,&pad)!=ERROR_SUCCESS)pad={};}
int16_t input(unsigned port,unsigned device,unsigned,unsigned id){
 if(port||device!=RETRO_DEVICE_JOYPAD||id>=14)return 0;
 if(testing)return (id==3&&((frame>=210&&frame<218)||(frame>=330&&frame<338)))||(frame>345&&
  ((id==0&&frame%90<5)||(id==7&&frame%100<8)||(id==5&&frame%100>=20)));
 if(GetForegroundWindow()!=window)return 0;
 static int keys[]={'X','S',VK_BACK,VK_RETURN,VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,'Z','A','Q','W','1','2'};
 static int masks[]={0x1000,0x4000,32,16,1,2,4,8,0x2000,0x8000,256,512,0,0};
 auto& g=pad.Gamepad;
 return (GetAsyncKeyState(keys[id])&0x8000)||(g.wButtons&masks[id])||
 (id==12&&g.bLeftTrigger>80)||(id==13&&g.bRightTrigger>80)||
 (id==4&&g.sThumbLY>16000)||(id==5&&g.sThumbLY< -16000)||(id==6&&g.sThumbLX< -16000)||(id==7&&g.sThumbLX>16000);
}
void video(const void* data,unsigned w,unsigned h,size_t pitch){
 if(!data||!w||!h||quit)return;
 try{
  auto& d=*display;auto [W,H]=d.extent;
  for(unsigned y=0;y<H;y++){
   auto row=(const uint8_t*)data+size_t(y*h/H)*pitch;
   for(unsigned x=0;x<W;x++){
    unsigned col=x*w/W,c;
    if(pixelType==RETRO_PIXEL_FORMAT_XRGB8888)c=((const uint32_t*)row)[col];
    else{
     unsigned b=((const uint16_t*)row)[col];
     if(pixelType==RETRO_PIXEL_FORMAT_RGB565)c=((b&0xf800)<<8)|((b&0x7e0)<<5)|((b&31)<<3);
     else c=((b&0x7c00)<<9)|((b&0x3e0)<<6)|((b&31)<<3);
    }
    if(!d.bgra)c=(c&0xff00)|((c&255)<<16)|((c>>16)&255);
    d.pixels[y*W+x]=c|0xff000000u;
   }
  }
  d.present();shown++;
  if(testing){
   uint64_t hash=0;unsigned lit=0;
   for(unsigned i=0;i<W*H;i+=23){hash=hash*31+d.pixels[i];lit+=(d.pixels[i]&0xffffff)!=0;}
   if(lit&&hash!=lastHash)changes++;
   lastHash=hash;
   if(shown==1||frame%120==119){
    logFile<<frame<<" "<<w<<"x"<<h<<" visible="<<lit<<" hash="<<hash<<endl;
    ofstream out(self.parent_path()/("frame-"+to_string(frame)+".bmp"),ios::binary);
    BITMAPFILEHEADER bf{0x4d42,54+W*H*4,0,0,54};
    BITMAPINFOHEADER bi{40,LONG(W),-LONG(H),1,32,BI_RGB};
    out.write((char*)&bf,14);out.write((char*)&bi,40);out.write((char*)d.pixels,W*H*4);
   }
  }
 }catch(exception& e){videoError=e.what();quit=true;}
}
LRESULT CALLBACK playProc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_CLOSE){quit=true;return 0;}
 if(m==WM_KEYDOWN&&w==VK_ESCAPE){quit=true;return 0;}
 if(m==WM_KEYDOWN&&w==VK_SPACE&&!(l&(1<<30))){paused=!paused;SetWindowTextW(h,paused?L"Paused - Space to resume":self.stem().c_str());return 0;}
 return DefWindowProcW(h,m,w,l);
}
int play(Footer f){
 Workspace work;
 string name=work.unpack(f);
 wchar_t root[MAX_PATH];require(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,root)),"Cannot locate AppData.");
 Path saves=testing?self.parent_path()/"test-saves":Path(root)/"RetroPort"/"Cards";
 if(!testing){
  auto bios=Path(root)/"RetroPort"/"BIOS";
  for(auto file:{"scph5500.bin","scph5501.bin","scph5502.bin","scph1001.bin"}){
   auto path=bios/file;
   if(fs::is_regular_file(path)&&fs::file_size(path)==524288)fs::copy_file(path,work.dir/file);
  }
 }
 fs::create_directories(saves);auto card=saves/(to_string(f.hash)+".mcr");
 auto dll=work.core();
 fs::current_path(work.dir);
 #define API(fn) auto fn=reinterpret_cast<decltype(&::fn)>(GetProcAddress(dll,#fn));require(fn,"Core missing " #fn);
 API(retro_set_environment) API(retro_set_video_refresh) API(retro_set_audio_sample_batch) API(retro_set_audio_sample)
 API(retro_set_input_poll) API(retro_set_input_state) API(retro_init) API(retro_load_game) API(retro_get_system_av_info)
 API(retro_run) API(retro_get_memory_data) API(retro_get_memory_size) API(retro_unload_game) API(retro_deinit)
 API(retro_set_controller_port_device)
 #undef API
 WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=playProc;wc.lpszClassName=L"RetroPortPlayer";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
 RegisterClassW(&wc);
 DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
 int height=GetSystemMetrics(SM_CYSCREEN)>=850?720:540;
 RECT rect{0,0,height*4/3,height};AdjustWindowRect(&rect,style,FALSE);
 window=CreateWindowW(wc.lpszClassName,(self.stem().wstring()+L"   |   RetroPort    -    Space pauses   /   Esc exits").c_str(),style,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,wc.hInstance,nullptr);
 require(window,"Cannot open player window.");ShowWindow(window,SW_SHOW);
 Display screen;display=&screen;screen.init(window);
 if(testing)logFile<<"Vulkan: "<<screen.gpu<<endl;
 Sound snd;sound=&snd;
 retro_set_environment(environment);retro_set_video_refresh(video);retro_set_audio_sample_batch(audio);retro_set_audio_sample(sample);
 retro_set_input_poll(poll);retro_set_input_state(input);retro_init();
 retro_game_info game{name.c_str(),nullptr,0,nullptr};
 require(retro_load_game(&game),"PCSX-ReARMed could not boot this image. Check the CUE and disc pixelType.");
 retro_set_controller_port_device(0,RETRO_DEVICE_JOYPAD);
 retro_system_av_info av{};retro_get_system_av_info(&av);
 snd.start(unsigned(av.timing.sample_rate));
 auto mem=(char*)retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);auto len=retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
 if(testing)logFile<<"fps="<<av.timing.fps<<" audio="<<av.timing.sample_rate<<" device="<<(snd.h!=nullptr)<<" card="<<len<<endl;
 if(mem&&len&&fs::exists(card)){
  require(fs::file_size(card)==len,"Memory card size mismatch. Back up the card before continuing.");
  ifstream file(card,ios::binary);require(bool(file.read(mem,len)),"Cannot read existing memory card.");
  if(testing)logFile<<"Restored memory card"<<endl;
 }
 auto save=[&]{
  if(!mem||!len)return;
  auto tmp=card;tmp+=L".new";ofstream out(tmp,ios::binary);out.write(mem,len);out.close();
  require(out&&MoveFileExW(tmp.c_str(),card.c_str(),MOVEFILE_REPLACE_EXISTING),"Cannot save memory card.");
 };
 using Clock=chrono::steady_clock;
 auto next=Clock::now();auto step=chrono::microseconds(int(1000000/max(1.0,av.timing.fps)));
 timeBeginPeriod(1);
 while(!quit){
  MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  if(quit)break;
  if(paused||IsIconic(window)){Sleep(30);next=Clock::now();continue;}
  retro_run();frame++;
  if(frame%900==0)save();
  if(testing&&frame>=600)break;
  next+=step;if(Clock::now()>next+step*3)next=Clock::now();
  this_thread::sleep_until(next);
 }
 timeEndPeriod(1);save();retro_unload_game();retro_deinit();FreeLibrary(dll);
 if(testing)logFile<<"frames="<<frame<<" presented="<<shown<<" changes="<<changes<<" audioFrames="<<audioFrames<<endl;
 require(videoError.empty(),videoError);
 if(testing)require(frame==600&&changes>8&&shown>100,"No sustained game output.");
 return 0;
}




