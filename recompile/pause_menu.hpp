#pragma once
namespace pauseUI {
bool warning=false;
POINT cursor{};
int row=0;
int count(){return warning?2:7;}
int firstY(){return keysUI::overlay.H/2+(warning?0:-144);}
void show(bool open,bool confirm=false){
 if(paused!=open&&sound&&sound->h){
  if(open)waveOutPause(sound->h);
  else waveOutRestart(sound->h);
 }
 GetCursorPos(&cursor);
 paused=open;warning=confirm;row=0;
 memset(keysUI::down,0,sizeof keysUI::down);
 memset(keysUI::tap,0,sizeof keysUI::tap);
 playerSave::refresh=true;
}
void activate(int dir){
 using namespace videoMode;
 if(warning){
  if(row==1)quit=true;
  else show(true);
  return;
 }
 switch(row){
 case 0:show(false);break;
 case 1:playerSave::command(playerSave::ChooseSave);break;
 case 2:playerSave::command(playerSave::ChooseLoad);break;
 case 3:command(Windowed+(mode-Windowed+dir+3)%3);break;
 case 4:{
  int n=textures?4:3;
  command(Original+(quality-Original+dir+n)%n);break;
 }
 case 5:playerSave::command(playerSave::Strip);break;
 case 6:show(true,true);break;
 }
}
bool handle(UINT m,WPARAM w,LPARAM l){
 if(m==WM_CLOSE){show(true,true);return true;}
 if(!paused){
  if(m!=WM_KEYDOWN||(w!=VK_ESCAPE&&w!=VK_F2))return false;
  if(!(l&(1<<30)))show(true);
  return true;
 }
 if(m==WM_KEYDOWN){
  if(l&(1<<30))return true;
  if(w==VK_ESCAPE||w==VK_F2)show(warning);
  else if(w==VK_UP||w==VK_DOWN)row=(row+count()+(w==VK_UP?-1:1))%count();
  else if(w==VK_RETURN||w==VK_SPACE)activate(1);
  else if(!warning&&row>=3&&row<=5&&(w==VK_LEFT||w==VK_RIGHT))activate(w==VK_LEFT?-1:1);
  return true;
 }
 // Switching styles can generate mouse moves under a stationary cursor.
 if(m==WM_MOUSEMOVE){
  POINT pt{};GetCursorPos(&pt);
  if(testing||(pt.x==cursor.x&&pt.y==cursor.y))return true;
  cursor=pt;
 }
 if(m==WM_LBUTTONDOWN||m==WM_MOUSEMOVE){
  int x=short(LOWORD(l))-keysUI::overlay.W/2,y=short(HIWORD(l))-firstY();
  if(abs(x)<190&&y>=0&&y<count()*48&&y%48<42){
   row=y/48;
   if(m==WM_LBUTTONDOWN)activate(x<0?-1:1);
  }
 }
 return m==WM_COMMAND||(m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST);
}
void draw(){
 auto& ui=keysUI::overlay;
 int x=ui.W/2,y=firstY();
 for(int i=0;i<ui.W*ui.H;i++)ui.screen[i]=0xff000000|((ui.screen[i]>>2)&0x3f3f3f);
 const auto mint=RGB(124,246,205),red=RGB(255,142,135),muted=RGB(174,186,209);
 int t=y-(warning?124:112);
 ui.box(x-214,t,428,y+count()*48+48-t,RGB(17,22,34),22);
 ui.label(x,t+15,"R E T R O P O R T",mint);
 ui.label(x,t+41,warning?"Quit game?":"Game paused",RGB(247,250,255),true);
 if(!warning){
  auto binding=[](int i){return keysUI::xbox?keysUI::padName(keysUI::pads[i]):keysUI::keyName(keysUI::keys[i]);};
  ui.label(x,t+78,"Start   "+binding(3)+"      /      Cross   "+binding(0),muted);
 }
 if(warning)ui.label(x,t+84,"Unsaved progress will be lost.",red);
 const char* modes[]={"Windowed","Borderless","Fullscreen"};
 const char* filters[]={"Original pixels","Smooth filtering","Enhanced 2x","AI textures 2x"};
 const char* names[]={"Resume","Save game","Load game","Display","Textures","Control strip","Quit game"};
 const char* values[]={"","","",modes[videoMode::mode-videoMode::Windowed],filters[videoMode::quality-videoMode::Original],playerSave::strip?"On":"Off",""};
 for(int i=0;i<count();i++,y+=48){
  bool danger=i==count()-1,selected=i==row;
  auto ink=selected?RGB(14,22,32):danger?red:RGB(238,243,255);
  ui.box(x-190,y,380,42,selected?(danger?red:mint):RGB(36,44,62),12);
  if(warning)ui.label(x,y+11,i?"Quit game":"Cancel",ink);
  else if(i<=2||danger)ui.label(x,y+11,names[i],ink);
  else{
   ui.label(x-107,y+11,names[i],ink);
   ui.label(x+79,y+11,string("<   ")+values[i]+"   >",selected?ink:mint);
  }
 }
 if(!warning&&GetTickCount64()<playerSave::until&&playerSave::notice.size()<40)
  ui.label(x,y+10,playerSave::notice,mint);
 else ui.label(x,y+10,warning?"Esc   Cancel":"Arrow keys   Adjust      Enter   Select      Esc   Resume",muted);
 GdiFlush();
}
}
