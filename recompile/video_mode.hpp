#pragma once
#include <memory>
namespace videoMode {
enum {Windowed=810,Borderless,Fullscreen,Original,Smooth,Enhanced,Learned};
using TextureSwitch=unsigned long long(*)(int);
TextureSwitch textures=nullptr;
int mode=Windowed,quality=Original;
bool changed=false,update=false;
HMENU view=nullptr;
RECT normal{};
int left=0,top=0;
vector<unsigned> raw;
int rw=0,rh=0;
void checks(){
 CheckMenuRadioItem(view,Windowed,Fullscreen,mode,MF_BYCOMMAND);
 CheckMenuRadioItem(view,Original,Learned,quality,MF_BYCOMMAND);
 if(textures)textures(quality==Learned);
}
void setup(HMENU m){
 view=m;
 auto cfg=keysUI::config.c_str();
 mode=clamp(int(GetPrivateProfileIntW(L"Display",L"Mode",0,cfg)),0,2)+Windowed;
 quality=clamp(int(GetPrivateProfileIntW(L"Display",L"Quality",0,cfg)),0,3)+Original;
 if(keysUI::testing&&videoTest.empty()){mode=Windowed;quality=Original;}
 if(!textureTest.empty())quality=textureTest=="after"?Learned:Enhanced;
 if(!textures&&quality==Learned)quality=Enhanced;
 AppendMenuW(view,MF_SEPARATOR,0,nullptr);
 AppendMenuW(view,MF_STRING,Windowed,L"Windowed");
 AppendMenuW(view,MF_STRING,Borderless,L"Borderless window\tF10");
 AppendMenuW(view,MF_STRING,Fullscreen,L"Fullscreen\tF11");
 AppendMenuW(view,MF_SEPARATOR,0,nullptr);
 AppendMenuW(view,MF_STRING,Original,L"Original pixels");
 AppendMenuW(view,MF_STRING,Smooth,L"Smooth filtering");
 AppendMenuW(view,MF_STRING,Enhanced,L"Enhanced 2x");
 AppendMenuW(view,MF_STRING|(textures?0:MF_GRAYED),Learned,L"AI textures 2x");
 checks();
}
void command(int id){
 if(id<Windowed||id>Learned)return;
 bool window=id<=Fullscreen;
 if(window){changed=(mode!=id)||changed;mode=id;}
 else{quality=id;update=true;}
 checks();
 if(!WritePrivateProfileStringW(L"Display",window?L"Mode":L"Quality",to_wstring(window?mode-Windowed:quality-Original).c_str(),keysUI::config.c_str()))
  playerSave::report("Could not save display preferences");
 else playerSave::report(window?(mode==Windowed?"Windowed":mode==Fullscreen?"Fullscreen    F11 returns    F12 menu":"Borderless    F10 returns    F12 menu"):
    quality==Original?"Original pixels":quality==Smooth?"Smooth filtering":quality==Learned?"AI textures 2x":"Enhanced 2x");
}
bool message(HWND hwnd,UINT m,WPARAM key,LPARAM l){
 if(m==WM_COMMAND&&LOWORD(key)>=Windowed&&LOWORD(key)<=Learned){command(LOWORD(key));return true;}
 if((m==WM_KEYDOWN||m==WM_SYSKEYDOWN)&&
    (key==VK_F8||key==VK_F10||key==VK_F11||key==VK_F12||(key==VK_RETURN&&(l&(1<<29))))){
  if(l&(1<<30))return true;
  if(key==VK_F12){
   POINT p{16,16};ClientToScreen(hwnd,&p);
   TrackPopupMenu(view,TPM_LEFTALIGN|TPM_TOPALIGN,p.x,p.y,0,hwnd,nullptr);
  }else if(key==VK_F8)command(quality==(textures?Learned:Enhanced)?Original:quality+1);
  else if(key==VK_F10)command(mode==Borderless?Windowed:Borderless);
  else command(mode==Fullscreen?Windowed:Fullscreen);
  return true;
 }
 return false;
}
void apply(HWND window){
 if(GetMenu(window))GetWindowRect(window,&normal);
 RECT r=normal;
 DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
 if(mode!=Windowed){
  MONITORINFO monitor{sizeof(monitor)};
  GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&monitor);
  if(mode==Fullscreen)r=monitor.rcMonitor;
  else{
   RECT frame{};AdjustWindowRect(&frame,style,TRUE);
   r.right-=frame.right-frame.left;r.bottom-=frame.bottom-frame.top;
  }
  style=WS_POPUP;
 }
 SetWindowLongPtrW(window,GWL_STYLE,style|WS_VISIBLE);
 SetMenu(window,mode==Windowed?playerSave::menu:nullptr);
 require(SetWindowPos(window,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED|SWP_SHOWWINDOW),"Window mode change failed");
 changed=false;
}
void resize(Display& d,vector<unsigned>& picture){
 int W=d.extent.width,H=d.extent.height;
 int unit=min(W/4,H/3),w=unit*4,h=unit*3;
 left=(W-w)/2;top=(H-h)/2;
 auto& ui=keysUI::overlay;
 GdiFlush();
 if(ui.dc){DeleteDC(ui.dc);DeleteObject(ui.bmp);DeleteObject(ui.normal);DeleteObject(ui.title);}
 ui.init(w,h);
 picture.assign(size_t(w)*h,0xff000000);
 fill_n(d.pixels,size_t(W)*H,0xff000000u);
}
void original(vector<unsigned>& image,int W,int H){
 if(raw.empty())return;
 for(int y=0;y<H;y++){
  auto src=raw.data()+(y*rh/H)*rw;
  for(int x=0;x<W;x++)image[y*W+x]=src[x*rw/W];
 }
}
inline unsigned mix(unsigned a,unsigned b,unsigned weight){
 unsigned mask=0xff00ff,inv=256-weight;
 return ((((a&mask)*inv+(b&mask)*weight)>>8)&mask)|((((a&0xff00)*inv+(b&0xff00)*weight)>>8)&0xff00)|0xff000000;
}
void filter(unsigned* dst,int W,int H){
 if(raw.empty())return;
 int w=rw,h=rh;
 auto src=raw.data();
 static vector<unsigned> scaled;
 if(quality>=Enhanced&&rw<=W/2&&rh<=H/2){
  // Scale2x follows diagonal edges before the final bilinear pass.
  w=rw*2;h=rh*2;scaled.resize(w*h);
  for(int y=0;y<rh;y++)for(int x=0;x<rw;x++){
   int i=y*rw+x,k=y*2*w+2*x;
   unsigned e=src[i],b=y?src[i-rw]:e,d=x?src[i-1]:e,f=x+1<rw?src[i+1]:e,g=y+1<rh?src[i+rw]:e;
   bool edge=b!=g&&d!=f;
   scaled[k]=edge&&d==b?d:e;scaled[k+1]=edge&&b==f?f:e;
   scaled[k+w]=edge&&d==g?d:e;scaled[k+w+1]=edge&&g==f?f:e;
  }
  src=scaled.data();
 }
 static vector<int> u;u.resize(W);
 for(int x=0;x<W;x++)u[x]=clamp(int((2LL*x+1)*w*128/W)-128,0,(w-1)*256);
 for(int y=0;y<H;y++){
  int v=clamp(int((2LL*y+1)*h*128/H)-128,0,(h-1)*256);
  auto a=src+(v>>8)*w,b=(v>>8)+1<h?a+w:a;
  for(int x=0;x<W;x++){
   int i=u[x]>>8,j=min(i+1,w-1),t=u[x]&255;
   dst[y*W+x]=mix(mix(a[i],a[j],t),mix(b[i],b[j],t),v&255);
  }
 }
}
}
