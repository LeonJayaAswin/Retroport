#pragma once
// Identify rendered PS1 glyphs by their quantized luminance. No game
// textures are stored. Scan the original 320x240 grid before drawing UI.
#include "prompt_model.hpp"
#include "teach.hpp"
namespace discIcons {
struct Glyph {int x,y,id,w=12,h=11;};
vector<Glyph> hits;
int action(uint32_t hash){
 switch(hash){
 case 0xeb1f5937:return 0; // Cross
 case 0x44e9284b:return 1;
 case 0x276afce5:return 2;
 case 0xd968d48c:return 3;
 case 0xfb89f075:return 8;
 case 0xd6298f9b:return 9;
 case 0x58845602:return 10;
 case 0x17c53e5f:return 11;
 case 0x6c9ba03d:return 12;
 case 0x65423783:return 13;
 default:return -1;
 }
}
void exact(const vector<unsigned>& image,int W,int H,unsigned w,unsigned h){
 hits.clear();
 if(!((w==320&&h==240)||(w==640&&h==480))||W<320||H<240)return;
 static uint8_t values[240][320];
 for(int y=0;y<240;++y){
  const auto* row=image.data()+((y*H+239)/240)*W;
  for(int x=0;x<320;++x){
   unsigned c=row[(x*W+319)/320];
   values[y][x]=uint8_t(((c&255)+((c>>8)&255)+((c>>16)&255))/48);
  }
 }
 for(int y=0;y<=230;++y)for(int x=0;x<=308;++x){
  int a=values[y+4][x+5],b=values[y+3][x+4],c=values[y+6][x+7];
  if(values[y][x]>1||(c!=1&&c!=4)||(b!=4&&b!=2&&b!=9)||
    (a!=2&&a!=4&&a!=6&&a!=8&&a!=9))continue;
  uint32_t hash=2166136261u;
  for(int j=0;j<10;j++)for(int i=0;i<12;i++)
   hash=(hash^values[y+j][x+i])*16777619u;
  int id=action(hash);
  if(id>=0){hits.push_back({x,y,id});x+=11;}
 }
}
void detect(const vector<unsigned>& image,int W,int H,unsigned w,unsigned h){
 exact(image,W,H,w,h);
 auto add=[](Glyph g){
  for(auto& a:hits)if(g.x<a.x+a.w&&a.x<g.x+g.w&&g.y<a.y+a.h&&a.y<g.y+g.h)return;
  hits.push_back(g);
 };
 for(auto it=teach::samples.rbegin();it!=teach::samples.rend();++it){
  auto& a=*it;
  if(teach::matches(image,W,H,a))add({a.x*320/10000,a.y*240/10000,a.id,max(1,a.w*320/10000),max(1,a.h*240/10000)});
 }
 for(auto b:promptModel::locate(image,W,H,w,h))
  add({b.x*320/int(w),b.y*240/int(h),b.id,(b.w*320+int(w)-1)/int(w),(b.h*240+int(h)-1)/int(h)});
 sort(hits.begin(),hits.end(),[](Glyph a,Glyph b){return a.y==b.y?a.x<b.x:a.y<b.y;});
}
void paint(){
 using namespace keysUI;
 auto& ui=overlay;
 int end=0,lastY=-1;
 for(auto g:hits){
  // Erase the original footprint before drawing the new button, even
  // for the rounded corners and the shadow under a face button.
  RECT r{g.x*ui.W/320,g.y*ui.H/240,((g.x+g.w)*ui.W+319)/320,((g.y+g.h)*ui.H+239)/240};
  FillRect(ui.dc,&r,(HBRUSH)GetStockObject(BLACK_BRUSH));
 }
 for(auto g:hits){
  int key=xbox?pads[g.id]:keys[g.id];
  auto name=xbox?padName(key):keyName(key);
  if(!xbox&&key==VK_BACK)name="Bksp";
  bool mouse=!xbox&&(key==1||key==2||key==4||key==5||key==6);
  bool face=xbox&&key>=4096;
  SelectObject(ui.dc,ui.normal);
  SIZE size{};GetTextExtentPoint32A(ui.dc,name.c_str(),int(name.size()),&size);
  int height=min(28,ui.H/20-3);
  int width=face?height:max(height,int(size.cx)+14+(mouse?19:0));
  int x=g.x*ui.W/320,y=clamp((g.y+g.h/2)*ui.H/240,height/2,ui.H-height/2);
  if(lastY>=0&&abs(lastY-g.y)<5)x=max(x,end+7);
  x=min(x,ui.W-width);lastY=g.y;end=x+width;
  auto color=!face?RGB(238,235,227):key==4096?RGB(117,230,126):key==8192?RGB(255,115,115):key==16384?RGB(114,189,255):RGB(255,215,94);
  ui.box(x,y-height/2,width,height,color,face?height:6);
  if(mouse){
   ui.box(x+5,y-10,14,20,RGB(30,32,40),11);
   int dx=key==1?6:key==2?13:key==4?10:4;
   ui.box(x+dx,y+(key==5?1:-8),key==4?4:5,7,RGB(103,240,206),3);
  }
  ui.label(x+(width+(mouse?18:0))/2,y-size.cy/2,name,RGB(20,22,30));
 }
 GdiFlush();
}
}
