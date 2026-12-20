#pragma once
namespace teach {
struct Sample {
 int x,y,w,h,id;
 array<int,100> values{};
};
vector<Sample> samples;
Path file;
bool active=false,drag=false;
int sx,sy,ex,ey,choice=0;
string status;
void load(Path path){
 file=path;samples.clear();
 ifstream in(file);
 Sample a;
 while(samples.size()<64&&in>>a.x>>a.y>>a.w>>a.h>>a.id){
  if(a.id<0||a.id>=keysUI::N||a.x<0||a.y<0||a.w<1||a.h<1||
     a.w>2000||a.h>2000||a.x>10000-a.w||a.y>10000-a.h)break;
  for(int& v:a.values)if(!(in>>v)||v<0||v>255)return;
  samples.push_back(a);
 }
}
bool save(){
 auto tmp=file;tmp+=".new";
 ofstream out(tmp);
 for(auto& a:samples){
  out<<a.x<<" "<<a.y<<" "<<a.w<<" "<<a.h<<" "<<a.id;
  for(int v:a.values)out<<" "<<v;
  out<<"\n";
 }
 out.close();
 return out&&MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING);
}
array<int,100> patch(const vector<unsigned>& img,int W,int H,const Sample& a){
 array<int,100> result{};
 for(int j=0;j<10;j++)for(int i=0;i<10;i++){
  int x=(a.x*20+(2*i+1)*a.w)*W/200000;
  int y=(a.y*20+(2*j+1)*a.h)*H/200000;
  unsigned c=img[y*W+x];
  result[j*10+i]=int(((c&255)+((c>>8)&255)+((c>>16)&255))/3);
 }
 return result;
}
bool matches(const vector<unsigned>& img,int W,int H,const Sample& a){
 auto v=patch(img,W,H,a);
 int diff=0,large=0;
 for(int i=0;i<100;i++){
  int delta=abs(v[i]-a.values[i]);diff+=delta;
  if(delta>48)large++;
 }
 return diff<=600&&large<3;
}
bool event(HWND hwnd,UINT msg,WPARAM key,LPARAM pos,const vector<unsigned>& img){
 using namespace keysUI;
 if(msg==WM_KEYDOWN&&key==VK_F3&&!editing){
  if(!(pos&(1<<30))){
   active=!active;drag=false;status.clear();sx=sy=ex=ey=0;
   memset(down,0,sizeof down);memset(tap,0,sizeof tap);ReleaseCapture();
  }
  return true;
 }
 if(!active)return false;
 if(msg==WM_KILLFOCUS){drag=false;ReleaseCapture();return false;}
 int W=overlay.W,H=overlay.H;
 if(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP||(msg==WM_MOUSEMOVE&&drag)){
  ex=clamp(int(short(LOWORD(pos))),0,W-1);ey=clamp(int(short(HIWORD(pos))),0,H-1);
  if(msg==WM_LBUTTONDOWN){sx=ex;sy=ey;drag=true;status.clear();SetCapture(hwnd);}
  if(msg==WM_LBUTTONUP){drag=false;ReleaseCapture();}
  return true;
 }
 if(msg==WM_KEYDOWN&&!(pos&(1<<30))){
  status.clear();
  if(key==VK_ESCAPE){active=drag=false;ReleaseCapture();}
  if(key==VK_LEFT||key==VK_UP)choice=(choice+N-1)%N;
  if(key==VK_RIGHT||key==VK_DOWN)choice=(choice+1)%N;
  if(key==VK_DELETE&&!samples.empty()){
   auto old=samples.back();samples.pop_back();
   if(!save()){samples.push_back(old);status="Could not save";}
   else status="Last example removed";
  }
  if(key==VK_RETURN&&!drag){
   Sample a{min(sx,ex)*10000/W,min(sy,ey)*10000/H,abs(sx-ex)*10000/W,abs(sy-ey)*10000/H,choice};
   if(a.w>2000||a.h>2000||abs(sx-ex)<8||abs(sy-ey)<8)status="Draw a small box around one icon";
   else if(samples.size()>=64)status="64 examples saved. Delete removes the last one";
   else {
    a.values=patch(img,W,H,a);
    auto limits=minmax_element(a.values.begin(),a.values.end());
    int visible=0;
    for(int v:a.values)if(v>*limits.first+32)visible++;
    if(*limits.second-*limits.first<36||visible<4||visible>96)status="Too little contrast";
    else {
     samples.push_back(a);
     if(save())active=false;
     else{samples.pop_back();status="Could not save";}
    }
   }
  }
 }
 return msg>=WM_KEYFIRST&&msg<=WM_KEYLAST;
}
void paint(){
 auto& ui=keysUI::overlay;
 int top=min(sy,ey)<85&&abs(sx-ex)>0?ui.H-80:4;
 ui.box(8,top,ui.W-16,74,0x241813);
 ui.label(ui.W/2,top+6,"Drag around an icon   /   Arrows choose   /   Enter saves   /   Esc cancels",0xffffff);
 ui.label(ui.W/2,top+29,string("<  ")+keysUI::actions[choice]+"  >    Delete undoes last example",0xa7f4be);
 ui.label(ui.W/2,top+50,status.empty()?"This game only   /   "+to_string(samples.size())+" saved":status);
 RECT r{min(sx,ex),min(sy,ey),max(sx,ex),max(sy,ey)};
 FrameRect(ui.dc,&r,(HBRUSH)GetStockObject(WHITE_BRUSH));GdiFlush();
}
}
