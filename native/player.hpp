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
#ifdef RP_EMU
#include "../recompile/player_save.hpp"
#include "../recompile/slot_browser.hpp"
vector<unsigned> picture;
unsigned lastWidth=0,lastHeight=0;
void poll(){}
int16_t input(unsigned port,unsigned device,unsigned,unsigned id){
 if(port||device!=RETRO_DEVICE_JOYPAD||id>=14)return 0;
 return !!(keysUI::current[0]&(1u<<id));
}
void renderOverlay(){
 auto& d=*display;
 auto& ui=keysUI::overlay;
 GdiFlush();
 memcpy(ui.screen,picture.data(),picture.size()*4);
 if(playerSave::browser)playerSave::drawBrowser();
 else if(teach::active)teach::paint();
 else{discIcons::paint();ui.paint();playerSave::draw();playerSave::refresh=false;}
 for(size_t i=0;i<size_t(ui.W)*ui.H;i++){
  auto c=ui.screen[i];
  d.pixels[i]=0xff000000|(d.bgra?c:((c&255)<<16)|(c&0xff00)|((c>>16)&255));
 }
 d.present();
}
#else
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
#endif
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
#ifdef RP_EMU
    picture[y*W+x]=c|0xff000000u;
#else
    if(!d.bgra)c=(c&0xff00)|((c&255)<<16)|((c>>16)&255);
    d.pixels[y*W+x]=c|0xff000000u;
#endif
   }
  }
#ifdef RP_EMU
  lastWidth=w;lastHeight=h;
  discIcons::detect(picture,W,H,w,h);
  if(testing&&frame%120!=119&&shown) {shown++;return;}
  renderOverlay();
#else
  d.present();
#endif
  shown++;
  if(testing){
   uint64_t hash=0;unsigned lit=0;
   for(unsigned i=0;i<W*H;i+=23){hash=hash*31+d.pixels[i];lit+=(d.pixels[i]&0xffffff)!=0;}
   if(lit&&hash!=lastHash)changes++;
   lastHash=hash;
   if(shown==1||frame%120==119){
    logFile<<frame<<" "<<w<<"x"<<h<<" visible="<<lit<<" hash="<<hash<<endl;
#ifdef RP_EMU

    auto frames=testDir/"frames";
    fs::create_directories(frames);
    ofstream out(frames/("frame-"+to_string(frame)+".bmp"),ios::binary);
#else
    ofstream out(self.parent_path()/("frame-"+to_string(frame)+".bmp"),ios::binary);
#endif
    BITMAPFILEHEADER bf{0x4d42,54+W*H*4,0,0,54};
    BITMAPINFOHEADER bi{40,LONG(W),-LONG(H),1,32,BI_RGB};
    out.write((char*)&bf,14);out.write((char*)&bi,40);out.write((char*)d.pixels,W*H*4);
   }
  }
 }catch(exception& e){videoError=e.what();quit=true;}
}
LRESULT CALLBACK playProc(HWND h,UINT m,WPARAM w,LPARAM l){
#ifdef RP_EMU
 if(playerSave::handleBrowser(m,w,l))return 0;
 if(m==WM_KEYDOWN&&!teach::active&&!keysUI::editing&&(w==VK_F6||w==VK_F7)){
  if(!(l&(1<<30)))playerSave::command(w==VK_F6?playerSave::ChooseSave:playerSave::ChooseLoad);
  return 0;
 }
 if(m==WM_COMMAND&&!teach::active&&!keysUI::editing){
  playerSave::command(LOWORD(w));return 0;
 }
 if(m==WM_KEYDOWN&&!teach::active&&!keysUI::editing&&(w==VK_F4||w==VK_F5||w==VK_F9)){
  if(!(l&(1<<30)))playerSave::command(w==VK_F4?playerSave::Strip:w==VK_F5?playerSave::Write:playerSave::Read);
  return 0;
 }
 bool wasTeaching=teach::active;
 if(teach::event(h,m,w,l,picture)){
  if(wasTeaching&&!teach::active&&lastWidth){
   discIcons::detect(picture,keysUI::overlay.W,keysUI::overlay.H,lastWidth,lastHeight);
   try{renderOverlay();}catch(exception& e){videoError=e.what();quit=true;}
  }
  return 0;
 }
 if(m==WM_KEYDOWN&&w==VK_ESCAPE&&!keysUI::editing){quit=true;return 0;}
 if(m==WM_KEYDOWN&&w==VK_F2&&!keysUI::editing&&!(l&(1<<30))){paused=!paused;return 0;}
 return keysUI::proc(h,m,w,l);
#else
 if(m==WM_CLOSE){quit=true;return 0;}
 if(m==WM_KEYDOWN&&w==VK_ESCAPE){quit=true;return 0;}
 if(m==WM_KEYDOWN&&w==VK_SPACE&&!(l&(1<<30))){paused=!paused;SetWindowTextW(h,paused?L"Paused - Space to resume":self.stem().c_str());return 0;}
 return DefWindowProcW(h,m,w,l);
#endif
}
int play(Footer f){
 Workspace work;
#ifdef RP_EMU
 string name=resolveImage();
 if(testing)logFile<<"Disc "<<name<<endl;
#else
 string name=work.unpack(f);
#endif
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
#ifdef RP_EMU
 if(testing){saves=testDir/"saves";fs::create_directories(saves);}
 card=saves/(gameID+".mcr");
 auto dll=LoadLibraryW((self.parent_path()/"native"/"pcsx_rearmed_libretro.dll").c_str());
 require(dll,"Missing PCSX-ReARMed core");
 teach::load(saves/(gameID+".icons"));
 keysUI::config=(saves/(gameID+".ini")).wstring();
 keysUI::testing=testing;keysUI::settings(false,testing);
#else
 auto dll=work.core();
#endif
 fs::current_path(work.dir);
 #define API(fn) auto fn=reinterpret_cast<decltype(&::fn)>(GetProcAddress(dll,#fn));require(fn,"Core missing " #fn);
 API(retro_set_environment) API(retro_set_video_refresh) API(retro_set_audio_sample_batch) API(retro_set_audio_sample)
 API(retro_set_input_poll) API(retro_set_input_state) API(retro_init) API(retro_load_game) API(retro_get_system_av_info)
 API(retro_run) API(retro_get_memory_data) API(retro_get_memory_size) API(retro_unload_game) API(retro_deinit)
 API(retro_set_controller_port_device)
#ifdef RP_EMU
 API(retro_serialize_size) API(retro_serialize) API(retro_unserialize)
#endif
 #undef API
 WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=playProc;wc.lpszClassName=L"RetroPortPlayer";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
 RegisterClassW(&wc);
 DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
 int height=GetSystemMetrics(SM_CYSCREEN)>=850?720:600;
#ifdef RP_EMU
 height=GetSystemMetrics(SM_CYSCREEN)>=850?720:600;
 RECT rect{0,0,height*4/3,height};
#else
 RECT rect{0,0,height*4/3,height};
#endif
 HMENU bar=nullptr;
#ifdef RP_EMU
 bar=playerSave::create();
#endif
 AdjustWindowRect(&rect,style,bar!=nullptr);
 window=CreateWindowW(wc.lpszClassName,(self.stem().wstring()+L"   |   RetroPort    -    Space pauses   /   Esc exits").c_str(),style,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,bar,wc.hInstance,nullptr);
 require(window,"Cannot open player window.");ShowWindow(window,SW_SHOW);
 Display screen;display=&screen;screen.init(window);
#ifdef RP_EMU
 SetWindowTextW(window,(source.stem().wstring()+L"  |  RetroPort   F1 controls   F2 pause   F3 teach icon   Esc exit").c_str());
 keysUI::overlay.init(screen.extent.width,screen.extent.height);
 picture.resize(screen.extent.width*screen.extent.height);
#endif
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
#ifdef RP_EMU
 playerSave::State state{saves/(gameID+".quick"),"RPQS1:"+gameID,retro_serialize_size(),retro_serialize,retro_unserialize};
 vector<char> persisted;
 if(mem&&len&&fs::exists(card))persisted.assign(mem,mem+len);
 auto ramHash=[&]{
  auto n=retro_get_memory_size(RETRO_MEMORY_SYSTEM_RAM);
  auto data=retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
  require(n&&data,"No system RAM for verification");
  return playerSave::fingerprint(data,n);
 };
#endif
 auto save=[&]{
  if(!mem||!len)return;
#ifdef RP_EMU
  if(persisted.size()==len&&!memcmp(mem,persisted.data(),len))return;
  playerSave::commit(card,mem,len);
  persisted.assign(mem,mem+len);
#else
  auto tmp=card;tmp+=L".new";ofstream out(tmp,ios::binary);out.write(mem,len);out.close();
  require(out&&MoveFileExW(tmp.c_str(),card.c_str(),MOVEFILE_REPLACE_EXISTING),"Cannot save memory card.");
#endif
 };
 using Clock=chrono::steady_clock;
 auto next=Clock::now();auto step=chrono::microseconds(int(1000000/max(1.0,av.timing.fps)));
 timeBeginPeriod(1);
 while(!quit){
  MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  if(quit)break;
#ifdef RP_EMU
  if(!keysUI::running)break;
  if(!saveTest.empty()){
   if(frame==60){
    if(saveTest=="write"){
     if(!playerSave::strip)SendMessageW(window,WM_KEYDOWN,VK_F4,0);
     require(playerSave::strip,"Strip enable failed");
    }else{
     require(playerSave::strip,"Strip preference was lost");
     SendMessageW(window,WM_COMMAND,playerSave::Strip,0);
     require(!playerSave::strip,"Strip disable failed");
    }
    logFile<<"PASS strip="<<playerSave::strip<<endl;
   }
   if(saveTest=="write"&&frame==3500)SendMessageW(window,WM_COMMAND,playerSave::Write,0);
   if(saveTest=="write"&&frame==3800)SendMessageW(window,WM_KEYDOWN,VK_F5,0);
   if(saveTest=="write"&&frame==3900){
    // Only the isolated test card is touched. Simulate a subsequent card write.
    require(mem&&len==131072,"Unexpected test card size");
    mem[len-1]^=0x55;
    logFile<<"Newer card="<<playerSave::fingerprint(mem,len)<<endl;
   }
   if(saveTest=="read"&&frame==720)SendMessageW(window,WM_COMMAND,playerSave::Previous,0);
   if(saveTest=="read"&&frame==780)SendMessageW(window,WM_KEYDOWN,VK_F9,0);
  }
  if(frame==60&&(resumeGame||loadBrowser)){
   if(resumeGame){
    int latest=slots::latest(saves,gameID);
    if(latest>=0){playerSave::chosen=latest;playerSave::request=playerSave::LoadSlot;}
    else playerSave::report("No snapshot found");
   }else playerSave::request=playerSave::ChooseLoad;
   resumeGame=loadBrowser=false;
  }
  if(!slotTest.empty()){
   if(slotTest=="write"&&(frame==3500||frame==4000))SendMessageW(window,WM_KEYDOWN,VK_F6,0);
   if(slotTest=="read"&&frame==300)SendMessageW(window,WM_KEYDOWN,VK_F7,0);
  }
  if(playerSave::request==playerSave::ChooseSave||playerSave::request==playerSave::ChooseLoad){
   playerSave::openBrowser(saves,state.size+state.identity.size()+8,playerSave::request==playerSave::ChooseSave);
   playerSave::request=0;
  }
  if(playerSave::browser){
   renderOverlay();
   playerSave::refresh=true;
   if(!slotTest.empty()){
    int index=frame==4000?2:1;
    if(slotTest=="read"){
     require(!playerSave::tiles[1].thumb.empty()&&!playerSave::tiles[2].thumb.empty()&&playerSave::tiles[1].thumb!=playerSave::tiles[2].thumb,"Missing or identical previews");
     auto W=screen.extent.width,H=screen.extent.height;
     ofstream out(testDir/"browser.bmp",ios::binary);
     BITMAPFILEHEADER bf{0x4d42,54+W*H*4,0,0,54};
     BITMAPINFOHEADER bi{40,LONG(W),-LONG(H),1,32,BI_RGB};
     out.write((char*)&bf,14);out.write((char*)&bi,40);out.write((char*)screen.pixels,W*H*4);
    }
    auto rect=playerSave::bounds(index);
    SendMessageW(window,WM_LBUTTONDOWN,0,MAKELPARAM(rect.left+32,rect.top+32));
    require(!playerSave::browser&&playerSave::chosen==index,"Slot selection failed");
   }else{Sleep(16);next=Clock::now();continue;}
  }
  if(playerSave::request){
   int action=playerSave::request;playerSave::request=0;
   bool writing=action==playerSave::Write||action==playerSave::StoreSlot;
   int slot=(action==playerSave::StoreSlot||action==playerSave::LoadSlot)?playerSave::chosen:0;
   state.file=slots::path(saves,gameID,slot);
   if(action==playerSave::StoreSlot&&!testing&&fs::exists(state.file)&&MessageBoxW(window,L"Replace this saved position?",L"Overwrite save",MB_YESNO|MB_DEFBUTTON2)!=IDYES)continue;
   if(!writing&&!testing&&frame>60&&MessageBoxW(window,L"Resume the saved position? Unsaved gameplay will be lost. Your memory card will be kept.",L"Load game",MB_YESNO|MB_DEFBUTTON2)!=IDYES)continue;
   try{
    save();
    if(writing)state.write(picture,screen.extent.width,screen.extent.height);
    else{
     state.read(action==playerSave::Previous,mem,len);
     if(snd.h)waveOutReset(snd.h);
     discIcons::hits.clear();
     paused=false;keysUI::editing=keysUI::capture=false;
     memset(keysUI::down,0,sizeof keysUI::down);memset(keysUI::tap,0,sizeof keysUI::tap);
    }
    if(saveTest=="read"&&action==playerSave::Read){
     auto probe=state;
     probe.file=testDir/"damaged-test.quick";
     auto data=state.capture();data.resize(state.size+state.identity.size()+8,0);
     copy(state.identity.begin(),state.identity.end(),data.begin()+state.size);
     playerSave::commit(probe.file,data.data(),data.size());
     auto hash=ramHash();bool rejected=false;
     try{probe.read(false,mem,len);}catch(const runtime_error&){rejected=true;}
     require(rejected&&hash==ramHash(),"Corrupt save not rejected safely");
     logFile<<"PASS damaged save rejected"<<endl;
    }
    playerSave::report(playerSave::title(slot)+(writing?" saved":" loaded"));
    if(!slotTest.empty())logFile<<"SLOT "<<slot<<" RAM="<<ramHash()<<" frame="<<frame<<endl;
    if(testing)logFile<<"PASS "<<(writing?"write":"read")<<" RAM="<<ramHash()<<" card="<<playerSave::fingerprint(mem,len)<<" size="<<state.size<<endl;
   }catch(exception& e){
    if(testing)throw;
    MessageBoxA(window,e.what(),"RetroPort saves",MB_ICONERROR);
   }
   next=Clock::now();
  }
  if(testing)require(!teach::active,"Test left teach mode open");
  if(teach::active){renderOverlay();Sleep(16);next=Clock::now();continue;}
  if(!testing&&!keysUI::focused){Sleep(25);next=Clock::now();continue;}
  if(testing){
   if(frame==30){
    keysUI::press(VK_F1);
    require(keysUI::editing,"F1 failed");
    keysUI::press(VK_RETURN);keysUI::press('P');
    keysUI::settings(false);require(keysUI::keys[0]=='P',"Key restore failed");
    keysUI::press(VK_RETURN);keysUI::press(VK_LBUTTON);
    keysUI::press(VK_RIGHT);keysUI::press(VK_RETURN);
    keysUI::simPad=2048;keysUI::input();
    keysUI::settings(false);require(keysUI::pads[0]==2048,"RT restore failed");
    renderOverlay();
    keysUI::press(VK_LEFT);keysUI::press(VK_F5);keysUI::press(VK_ESCAPE);
    require(!keysUI::editing&&keysUI::keys[0]==VK_LBUTTON&&keysUI::pads[0]==4096,"Reset failed");
    logFile<<"PASS: F1 keyboard, mouse, RT, reset"<<endl;
   }
   keysUI::simPad=0;
   if(!script.empty()){
    for(auto [start,end,mask]:script)if(frame>=start&&frame<end){
     if(mask>0)keysUI::simPad|=mask;
     else if(frame==start)keysUI::press(-mask);
     else if(frame==end-1)keysUI::down[-mask]=false;
    }
   }else{
   if(frame<1100&&frame%150<6)keysUI::simPad=16;
   if(frame>=1100&&frame<2100){
    if(frame%150==0)keysUI::press(VK_LBUTTON);
    if(frame%150==12)keysUI::down[VK_LBUTTON]=false;
   }
   if(frame>=2160&&frame<2170)keysUI::simPad=16;
   if(frame==3300)keysUI::press('W');
   if(frame==4200)keysUI::down['W']=false;
   if(frame>=4250)keysUI::simPad=4;
   if(frame>=4900&&frame<4912)keysUI::simPad=16;
   }
  }
  keysUI::input();
  if(testing&&script.empty()&&frame==1200)require(!keysUI::xbox&&input(0,RETRO_DEVICE_JOYPAD,0,0),"Mouse Cross failed");
  if(testing&&script.empty()&&frame==3300)require(!keysUI::xbox&&input(0,RETRO_DEVICE_JOYPAD,0,4),"Keyboard up failed");
  if(testing&&script.empty()&&frame==4250)require(keysUI::xbox&&input(0,RETRO_DEVICE_JOYPAD,0,6),"Xbox left failed");
  if(testing)require(!keysUI::editing&&!paused,"Test paused in menu");
  if(keysUI::editing||paused){renderOverlay();Sleep(15);next=Clock::now();continue;}
#endif
  if(paused||IsIconic(window)){Sleep(30);next=Clock::now();continue;}
#ifdef RP_EMU
  int oldShown=shown;
#endif
  retro_run();
#ifdef RP_EMU
  if(!testing&&oldShown==shown&&(playerSave::refresh||!playerSave::notice.empty()||!discIcons::hits.empty()))renderOverlay();
  if(testing&&!script.empty()&&frame%120==119){
   renderOverlay();
   logFile<<frame<<" replacements="<<discIcons::hits.size()<<" xbox="<<keysUI::xbox<<" cross="<<keysUI::keys[0]<<endl;
   auto W=screen.extent.width,H=screen.extent.height;
   ofstream out(testDir/"frames"/("frame-"+to_string(frame)+".bmp"),ios::binary);
   BITMAPFILEHEADER bf{0x4d42,54+W*H*4,0,0,54};
   BITMAPINFOHEADER bi{40,LONG(W),-LONG(H),1,32,BI_RGB};
   out.write((char*)&bf,14);out.write((char*)&bi,40);out.write((char*)screen.pixels,W*H*4);
  }
#endif
  frame++;
  #ifdef RP_EMU
  if(frame%120==0){
   try{save();}catch(exception& e){if(testing)throw;playerSave::report(e.what());}
  }
#else
  if(frame%900==0)save();
#endif
#ifdef RP_EMU
  if(testing){if(frame>=limitFrames)break;continue;}
#else
  if(testing&&frame>=600)break;
#endif
  next+=step;if(Clock::now()>next+step*3)next=Clock::now();
  this_thread::sleep_until(next);
 }
 timeEndPeriod(1);save();retro_unload_game();retro_deinit();FreeLibrary(dll);
 if(testing)logFile<<"frames="<<frame<<" video callbacks="<<shown<<" changes="<<changes<<" audioFrames="<<audioFrames<<endl;
 require(videoError.empty(),videoError);
#ifdef RP_EMU
 if(testing)require(frame==limitFrames&&changes>2&&shown>100,"No sustained game output.");
#else
 if(testing)require(frame==600&&changes>8&&shown>100,"No sustained game output.");
#endif
 return 0;
}





