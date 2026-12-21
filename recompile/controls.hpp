#ifdef RP_EMU
constexpr int N=14;
const char* actions[N]={"Cross","Square","Select","Start","Up","Down","Left","Right","Circle","Triangle","L1","R1","L2","R2"};
const U masks[N]={1,2,4,8,16,32,64,128,256,512,1024,2048,4096,8192};
const int defaultKeys[N]={VK_LBUTTON,VK_SHIFT,VK_BACK,VK_RETURN,'W','S','A','D',VK_RBUTTON,'I','Q','E','Z','C'};
const int defaultPads[N]={4096,16384,32,16,1,2,4,8,8192,32768,256,512,1024,2048};
#elif defined(RP_PONG)
constexpr int N=2;
const char* actions[N]={"Paddle up","Paddle down"};
const U masks[N]={16,64};
const int defaultKeys[N]={VK_UP,VK_DOWN};
const int defaultPads[N]={1,2};
int points[2]{};
#else
constexpr int N=9;
#ifdef RP_STATIC
const char* actions[N]={"Start","Left","Right","Up","Down","Cross","Circle","Square","L1"};
#else
const char* actions[N]={"Start / Pause","Move left","Move right","Hard drop","Soft drop","Rotate left / OK","Rotate right / Back","Hold","Alternate hold"};
#endif
const U masks[N]={8,128,32,16,64,0x4000,0x2000,0x8000,0x400};
const int defaultKeys[N]={VK_RETURN,VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,'X','Z','C',VK_MBUTTON};
const int defaultPads[N]={16,4,8,1,2,4096,8192,16384,256};
#endif
constexpr int spacing=N==14?32:38, panel=N==14?576:500;
int keys[N],pads[N];
bool down[256]{},tap[256]{},editing=false,capture=false,xbox=false,padColumn=false,testing=false;
int selection=0,mouseX=0,mouseY=0;
U current[2]{},previous[2]{};
U lastButtons=0,simPad=0;
wstring config;
void host_pressed(){int p=r[4]&1;r[2]=!!(current[p]&~previous[p]&r[5]);}
void host_held(){int p=r[4]&1;r[2]=!!(current[p]&previous[p]&r[5]);}
void settings(bool write,bool reset=false){
 for(int i=0;i<N;i++)for(int j=0;j<2;j++){
  auto group=j?L"Xbox":L"Keyboard";auto id=to_wstring(i);
  int& val=(j?pads:keys)[i];
  if(write)WritePrivateProfileStringW(group,id.c_str(),to_wstring(val).c_str(),config.c_str());
  else{
   int def=(j?defaultPads:defaultKeys)[i];
   val=reset?def:GetPrivateProfileIntW(group,id.c_str(),def,config.c_str());
   if(val<=0||val>(j?32768:255))val=def;
  }
 }
}
void bindInput(int key){
 auto arr=padColumn?pads:keys;
 for(int i=0;i<N;i++)if(arr[i]==key){swap(arr[i],arr[selection]);capture=false;settings(true);return;}
 arr[selection]=key;capture=false;settings(true);
}
string keyName(int k){
 switch(k){
 case VK_LBUTTON:return "LMB";case VK_RBUTTON:return "RMB";case VK_MBUTTON:return "MMB";
 case VK_XBUTTON1:return "M4";case VK_XBUTTON2:return "M5";
 case VK_RETURN:return "Enter";case VK_LEFT:return "Left";case VK_RIGHT:return "Right";
 case VK_UP:return "Up";case VK_DOWN:return "Down";case VK_SPACE:return "Space";
 }
 char buf[64]{};GetKeyNameTextA(MapVirtualKeyW(k,MAPVK_VK_TO_VSC)<<16,buf,sizeof buf);
 return *buf?buf:to_string(k);
}
string padName(int k){
 switch(k){
 case 1:return "Up";case 2:return "Down";case 4:return "Left";case 8:return "Right";
 case 16:return "Menu";case 32:return "View";case 64:return "LS";case 128:return "RS";
 case 1024:return "LT";case 2048:return "RT";case 256:return "LB";case 512:return "RB";case 4096:return "A";case 8192:return "B";
 case 16384:return "X";case 32768:return "Y";default:return "?";
 }
}
void press(int k){
#ifdef RP_EMU
 if(k==VK_F8||k==VK_F10||k==VK_F11||k==VK_F12)return;
 if(k==VK_F2||k==VK_F3||k==VK_F4||k==VK_F6||k==VK_F7||k==VK_F9||(k==VK_F5&&capture))return;
#endif
 if(k==VK_F1||k==VK_ESCAPE){
  if(capture){capture=false;return;}
  editing=!editing;memset(down,0,sizeof down);memset(tap,0,sizeof tap);return;
 }
 if(editing){
  if(capture){if(!padColumn)bindInput(k);return;}
  if(k==VK_UP)selection=(selection+N-1)%N;
  if(k==VK_DOWN)selection=(selection+1)%N;
  if(k==VK_LEFT)padColumn=false;
  if(k==VK_RIGHT)padColumn=true;
  if(k==VK_RETURN)capture=true;
  if(k==VK_F5){settings(false,true);settings(true);}
  return;
 }
 xbox=false;down[k]=tap[k]=true;
}
bool running=true,focused=true;
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
 int key=0;bool up=false;
 switch(msg){
 case WM_CLOSE:running=false;return 0;
 case WM_KILLFOCUS:focused=false;memset(down,0,sizeof down);memset(tap,0,sizeof tap);return 0;
 case WM_SETFOCUS:focused=true;return 0;
 case WM_KEYDOWN:if(!(l&(1<<30))&&w<256)press(int(w));return 0;
 case WM_KEYUP:if(w<256)down[w]=false;return 0;
 case WM_LBUTTONDOWN:
  if(editing&&!capture){
   RECT rect{};GetClientRect(h,&rect);
   int dx=short(LOWORD(l))-rect.right/2;
   int dy=short(HIWORD(l))-(rect.bottom-panel)/2-103+spacing/2;
   if(dy>=0&&dy<N*spacing&&(abs(dx-30)<=81||abs(dx-203)<=81)){
    selection=dy/spacing;padColumn=dx>115;capture=true;
   }
   return 0;
  }
  key=VK_LBUTTON;break;
 case WM_LBUTTONUP:key=VK_LBUTTON;up=true;break;
 case WM_RBUTTONDOWN:case WM_RBUTTONUP:key=VK_RBUTTON;up=msg==WM_RBUTTONUP;break;
 case WM_MBUTTONDOWN:case WM_MBUTTONUP:key=VK_MBUTTON;up=msg==WM_MBUTTONUP;break;
 case WM_XBUTTONDOWN:case WM_XBUTTONUP:key=HIWORD(w)==1?VK_XBUTTON1:VK_XBUTTON2;up=msg==WM_XBUTTONUP;break;
 }
 if(key){if(up)down[key]=false;else press(key);return TRUE;}
 return DefWindowProcW(h,msg,w,l);
}
U padButtons(const XINPUT_GAMEPAD& pad){
 U buttons=pad.wButtons&0xf3ff;
 if(pad.bLeftTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD)buttons|=1024;
 if(pad.bRightTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD)buttons|=2048;
 if(pad.sThumbLX>18000)buttons|=8;
 if(pad.sThumbLX< -18000)buttons|=4;
 if(pad.sThumbLY>18000)buttons|=1;
 if(pad.sThumbLY< -18000)buttons|=2;
 return buttons;
}
void input(){
 XINPUT_STATE state{};bool connected=!testing&&XInputGetState(0,&state)==ERROR_SUCCESS;
 U buttons=testing?simPad:connected?padButtons(state.Gamepad):0;
 U edge=buttons&~lastButtons;lastButtons=buttons;
 if(!connected&&!testing)xbox=false;
 if(edge)xbox=true;
 if(editing){
  if(capture){
   if(padColumn&&edge)bindInput(int(edge&-edge));
   else if(!padColumn&&(edge&8192))capture=false;
  }else if(edge&8192)press(VK_ESCAPE);
  else if(edge&4096)capture=true;
  else if(edge&1)press(VK_UP);
  else if(edge&2)press(VK_DOWN);
  else if(edge&4)padColumn=false;
  else if(edge&8)padColumn=true;
  return;
 }
 XINPUT_STATE other{};U secondPad=!testing&&XInputGetState(1,&other)==ERROR_SUCCESS?padButtons(other.Gamepad):0;
 previous[0]=current[0];previous[1]=current[1];current[0]=current[1]=0;
 static int second[]={VK_NUMPAD0,'A','D','W','S','G','H','J','K'};
 for(int i=0;i<N;i++){
  if(down[keys[i]]||tap[keys[i]]||(buttons&pads[i]))current[0]|=masks[i];
  if(i<9)if((secondPad&pads[i])||((down[second[i]]||tap[second[i]])&&find(keys,keys+N,second[i])==keys+N))current[1]|=masks[i];
 }
 memset(tap,0,sizeof tap);
}
struct Overlay{
 HDC dc;HBITMAP bmp;HFONT normal,title;U* screen;int W,H;
 void init(int w,int h){
  W=w;H=h;dc=CreateCompatibleDC(nullptr);
  BITMAPINFO info{};info.bmiHeader={40,w,-h,1,32,BI_RGB};
  bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&screen,nullptr,0);
  if(!bmp)throw runtime_error("Windows graphics allocation failed");
  SelectObject(dc,bmp);SetBkMode(dc,TRANSPARENT);
  normal=CreateFontA(-16,0,0,0,600,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Segoe UI");
  title=CreateFontA(-27,0,0,0,700,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Segoe UI");
 }
 void box(int x,int y,int w,int h,COLORREF c,int radius=10){
  auto br=CreateSolidBrush(c);auto old=SelectObject(dc,br);SelectObject(dc,GetStockObject(NULL_PEN));
  RoundRect(dc,x,y,x+w,y+h,radius,radius);SelectObject(dc,old);DeleteObject(br);
 }
 void label(int x,int y,string s,COLORREF color=0xf7f6f4,bool big=false){
  SelectObject(dc,big?title:normal);SetTextColor(dc,color);SetTextAlign(dc,TA_CENTER);
  TextOutA(dc,x,y,s.c_str(),int(s.size()));
 }
 void icon(int x,int y,int k,bool pad){
  string name=pad?padName(k):keyName(k);
  bool mouse=!pad&&(k==1||k==2||k==4||k==5||k==6);
  bool circle=pad&&k>=4096;
  auto c=pad?(k==4096?0x85ea73:k==8192?0x7471ff:k==16384?0xffb474:k==32768?0x67eaff:0xe8d0c1):0xe7dfd8;
  int w=circle?28:max(34,14+int(name.size())*9)+(mouse?20:0);
  box(x-w/2,y-14,w,28,c,circle?28:7);
  if(mouse){
   box(x-w/2+5,y-10,14,20,0x372820,12);
   int mx=x-w/2;
   if(k==VK_XBUTTON1||k==VK_XBUTTON2)box(mx+3,y+(k==VK_XBUTTON1?2:-4),4,5,0xffde66,3);
   else box(mx+(k==2?13:k==4?10:6),y-8,k==4?3:5,8,0xffde66,3);
  }
  label(x+(mouse?9:0),y-10,name,0x211914);
 }
 void paint(){
  GdiFlush();
  #ifndef RP_EMU
  for(int y=0;y<H-54;y++)for(int x=0;x<W;x++)screen[y*W+x]=canvas[y*240/(H-54)][x*320/W];
  for(auto p:prompts){
   int x=p.x*W/320,y=p.y*(H-54)/240;
   box(x-86,y-18,172,37,0x261a10);
   label(x-35,y-10,p.player?"P2 JOIN":"PRESS",0xa7f4be);
   icon(x+36,y,p.player?VK_NUMPAD0:xbox?pads[p.action]:keys[p.action],!p.player&&xbox);
  }
  box(0,H-54,W,54,0x211710,0);
#ifdef RP_PONG
  for(int i=0;i<N;i++){
   int x=W*(2*i+1)/5;
   icon(x-48,H-27,(xbox?pads:keys)[i],xbox);
   label(x+35,H-37,actions[i]);
   label(W*(1+i*2)/4,12,"Player "+to_string(i+1)+"   "+to_string(points[i]),0xffffff,true);
  }
#else
  int indexes[]={5,6,3,7};
#ifdef RP_STATIC
  string hints[]={"Cross","Circle","Up","Square"};
#else
  string hints[]={"OK / Left","Back / Right","Drop","Hold"};
#endif
  for(int i=0;i<4;i++){
   int x=W*(2*i+1)/10;
   icon(x-42,H-27,(xbox?pads:keys)[indexes[i]],xbox);label(x+39,H-37,hints[i]);
  }
#endif
  label(N==14?W-58:W*9/10,H-37,"F1  Controls",0xacefa2);
  #endif
  if(editing){
   int x=W/2,y=(H-panel)/2;
   box(x-315,y,630,panel,0x261b14,24);label(x,y+13,"Controls",0xbaf5a1,true);
   label(x-164,y+61,"Action");label(x+30,y+61,"Keyboard / Mouse");label(x+203,y+61,"Xbox");
   for(int i=0;i<N;i++){
    int row=y+103+i*spacing;
    if(i==selection)box(x+(padColumn?122:-51),row-spacing/2,162,spacing-1,0x916345);
    label(x-164,row-10,actions[i]);
    for(int col=0;col<2;col++){
     int pos=x+(col?203:30);
     if(capture&&i==selection&&col==padColumn)label(pos,row-10,col?"Press Xbox button":"Press key / mouse");
     else icon(pos,row,col?pads[i]:keys[i],col);
    }
   }
   label(x,y+(N==14?540:440),xbox?"D-pad selects     A rebinds     B returns":"Click a binding or use arrows + Enter     F5 resets     Esc returns",0xbaf5a1);
   if(N==9)label(x,y+466,"Player 2   Numpad 0  /  WASD  /  G H J K  or a second Xbox pad");
  }
  GdiFlush();
 }
} overlay;
