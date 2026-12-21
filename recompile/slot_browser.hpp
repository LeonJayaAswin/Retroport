#pragma once
namespace playerSave {
struct Tile{
 bool exists=false;
 string date;
 vector<unsigned> thumb;
};
Tile tiles[slots::count];
int selected=0,chosen=0;
bool browser=false,saving=false;
string title(int i){return i?"Slot "+to_string(i):"Quick save";}
void openBrowser(const Path& root,size_t base,bool write){
 saving=write;browser=true;
 selected=max(0,slots::latest(root,gameID));
 for(int i=0;i<slots::count;i++){
  auto p=slots::path(root,gameID,i);
  auto& t=tiles[i];t={};
  WIN32_FILE_ATTRIBUTE_DATA attr{};
  if(!GetFileAttributesExW(p.c_str(),GetFileExInfoStandard,&attr))continue;
  t.exists=true;
  FILETIME local{};SYSTEMTIME time{};
  FileTimeToLocalFileTime(&attr.ftLastWriteTime,&local);
  FileTimeToSystemTime(&local,&time);
  char stamp[40];
  snprintf(stamp,sizeof stamp,"%04d-%02d-%02d    %02d:%02d:%02d",time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond);
  t.date=stamp;
  ifstream in(p,ios::binary|ios::ate);
  if(in.tellg()==streamoff(base+slots::bytes)){
   in.seekg(base);t.thumb.resize(slots::tw*slots::th);
   if(!in.read((char*)t.thumb.data(),slots::bytes))t.thumb.clear();
  }
 }
 if(write)for(int i=1;i<slots::count;i++)if(!tiles[i].exists){selected=i;break;}
 memset(keysUI::down,0,sizeof keysUI::down);memset(keysUI::tap,0,sizeof keysUI::tap);
}
RECT bounds(int i){
 auto& ui=keysUI::overlay;
 int w=(ui.W-60)/3,h=(ui.H-132)/2;
 int x=18+(w+12)*(i%3),y=70+(h+10)*(i/3);
 return {x,y,x+w,y+h};
}
void drawBrowser(){
 auto& ui=keysUI::overlay;
 ui.box(0,0,ui.W,ui.H,0x201611,0);
 ui.label(ui.W/2,18,saving?"Save game":"Load game",0xfbf8f5,true);
 for(int i=0;i<slots::count;i++){
  auto& t=tiles[i];auto r=bounds(i);
  int w=r.right-r.left,h=r.bottom-r.top,x=(r.left+r.right)/2;
  bool on=selected==i;
  ui.box(r.left,r.top,w,h,on?0xb2f7a9:0x392e29,16);
  ui.box(r.left+3,r.top+3,w-6,h-6,0x302520,14);
  ui.label(x,r.top+10,title(i),on?0xb2f7a9:0xffffff);
  int ph=min(h-76,(w-26)*3/4),pw=ph*4/3,y=r.top+(h-ph)/2;
  ui.box(x-pw/2,y,pw,ph,0x19100d,0);
  if(!t.thumb.empty()){
   BITMAPINFO bmi{};bmi.bmiHeader={40,slots::tw,-slots::th,1,32,BI_RGB};
   StretchDIBits(ui.dc,x-pw/2,y,pw,ph,0,0,slots::tw,slots::th,t.thumb.data(),&bmi,DIB_RGB_COLORS,SRCCOPY);
  }else ui.label(x,y+ph/2-10,t.exists?"No preview":"Empty",0xbaa99b);
  ui.label(x,r.bottom-30,t.exists?t.date:saving?"Available":"",0xe1d3c6);
 }
 ui.label(ui.W/2,ui.H-32,"Click a slot   /   Arrows select   /   Enter confirms   /   Esc cancels",0xe1d3c6);
 GdiFlush();
}
bool handleBrowser(UINT m,WPARAM w,LPARAM l){
 if(!browser)return false;
 bool confirm=false;
 if(m==WM_LBUTTONDOWN||m==WM_MOUSEMOVE){
  POINT point{short(LOWORD(l)),short(HIWORD(l))};
  for(int i=0;i<slots::count;i++){auto rect=bounds(i);if(PtInRect(&rect,point)){selected=i;confirm=m==WM_LBUTTONDOWN;}}
 }
 if(m==WM_KEYDOWN&&!(l&(1<<30))){
  if(w==VK_ESCAPE)browser=false;
  if(w==VK_LEFT)selected=(selected+5)%6;
  if(w==VK_RIGHT)selected=(selected+1)%6;
  if(w==VK_UP||w==VK_DOWN)selected=(selected+3)%6;
  confirm=w==VK_RETURN;
 }
 if(confirm&&(saving||tiles[selected].exists)){
  chosen=selected;request=saving?StoreSlot:LoadSlot;browser=false;
 }
 return m==WM_COMMAND||(m>=WM_KEYFIRST&&m<=WM_KEYLAST)||(m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST);
}
}
