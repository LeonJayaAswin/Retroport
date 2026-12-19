#pragma once
#include <objidl.h>
#include <gdiplus.h>
namespace gp=Gdiplus;
using Ink=unsigned;
constexpr Ink bg=0x101118,panel=0x171822,raised=0x202230,edge=0x303344,fg=0xf5f5fc,muted=0xa1a5bc,mint=0x7ff2cb,lilac=0xc2a7ff;
gp::Color color(Ink c,int a=255){return gp::Color(a,c>>16,(c>>8)&255,c&255);}
struct Canvas{
 gp::Graphics g;
 Canvas(HDC dc,float scale):g(dc){
  g.ScaleTransform(scale,scale);g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
  g.SetTextRenderingHint(gp::TextRenderingHintAntiAliasGridFit);
 }
 void box(int x,int y,int w,int h,Ink c,int r=0,int alpha=255){
  gp::SolidBrush b(color(c,alpha));
  if(!r){g.FillRectangle(&b,x,y,w,h);return;}
  gp::GraphicsPath p;int d=r*2;
  p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
  p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();g.FillPath(&b,&p);
 }
 void line(int x,int y,int x2,int y2,Ink c,int weight=1,int alpha=255){
  gp::Pen p(color(c,alpha),float(weight));g.DrawLine(&p,x,y,x2,y2);
 }
 void poly(initializer_list<gp::Point> ps,Ink c,int alpha=255){
  gp::SolidBrush b(color(c,alpha));g.FillPolygon(&b,ps.begin(),int(ps.size()));
 }
 void disc(int x,int y,int radius,Ink c,int a=255){
  gp::SolidBrush b(color(c,a));g.FillEllipse(&b,x-radius,y-radius,radius*2,radius*2);
 }
 void text(int x,int y,int w,int h,const wstring& str,int size,Ink ink=fg,bool bold=false,int alignment=0){
  gp::Font f(L"Segoe UI",float(size),bold?gp::FontStyleBold:gp::FontStyleRegular,gp::UnitPixel);
  gp::StringFormat fmt;fmt.SetFormatFlags(gp::StringFormatFlagsNoWrap);
  fmt.SetAlignment(gp::StringAlignment(alignment));fmt.SetLineAlignment(gp::StringAlignmentCenter);
  fmt.SetTrimming(gp::StringTrimmingEllipsisCharacter);
  gp::SolidBrush b(color(ink));g.DrawString(str.c_str(),-1,&f,gp::RectF(float(x),float(y),float(w),float(h)),&fmt,&b);
 }
 void block(int x,int y,int n,Ink c){
  box(x+2,y+4,n-1,n-1,0x171634,2,150);
  box(x,y,n-1,n-1,c,2);
  poly({{x+1,y+1},{x+n-2,y+1},{x+n-6,y+5},{x+5,y+5}},0xffffff,105);
  poly({{x+1,y+n-2},{x+n-2,y+n-2},{x+n-6,y+n-6},{x+5,y+n-6}},0x180c48,95);
  box(x+1,y+2,3,n-5,0xffffff,0,40);
 }
 void cover(int x,int y,int w,int h,int kind,bool thumb){
  auto state=g.Save();g.TranslateTransform(float(x),float(y));
  g.SetClip(gp::Rect(0,0,w,h));
  bool ball=kind==1;
  gp::LinearGradientBrush sky(gp::Point(0,0),gp::Point(w,h),color(ball?0x082849:0x241d48),color(ball?0x147283:kind==2?0x842e62:0x6241ae));
  g.FillRectangle(&sky,0,0,w,h);
  if(thumb){
   if(ball){
    box(8,12,4,22,mint,2);box(w-12,23,4,22,0xfdaf9b,2);disc(w/2,25,4,fg);
   }else if(kind==3){text(0,0,w,h,L"?",26,fg,true,1);}
   else{
    for(int i=0;i<3;i++)block(9+i*12,16,12,kind==2?0xff8f99:0xb89eff);
    block(21,28,12,kind==2?0xff8f99:0xb89eff);
   }
  }else{
   for(int i=1;i<94;i++){int a=(i*i*47)%w,b=(i*73)%145;disc(a,b,i%6?1:2,0xffffff,80+i%140);}
   int cx=w-181,cy=117;
   for(int i=8;i>=1;i--)disc(cx,cy,80+i*9,ball?0x56f4dc:0xff699e,9);
   gp::LinearGradientBrush sun(gp::Point(cx,30),gp::Point(cx,201),color(ball?0x9bfff6:0xffde86),color(ball?0x299dc3:0xff5b9d));
   g.FillEllipse(&sun,cx-82,cy-82,164,164);
   for(int i=0;i<10;i++)box(cx-82,88+i*11,165,1+i/2,ball?0x237d99:0x804399,0,205);
   poly({{0,169},{w-407,163},{w-332,93},{w-258,151},{w-216,126},{w-171,157},{w-82,76},{w,134},{w,h},{0,h}},ball?0x164a66:0x523080);
   poly({{w-332,93},{w-355,149},{w-301,117}},ball?0x408d9c:0xb068cc);
   poly({{w-82,76},{w-107,133},{w-54,96}},ball?0x408d9c:0xb068cc);
   poly({{0,165},{w-321,165},{w-284,139},{w-210,168},{w-123,124},{w-100,144},{w-22,109},{w,129},{w,h},{0,h}},0x201939);
   box(0,168,w,h-168,0x17162f);
   for(int i=-12;i<=12;i++)line(cx,168,cx+i*91,h,ball?0x42cbe4:0x9461ed,1,148);
   for(int i:{168,174,183,196,216,245})line(0,i,w,i,ball?0x42cbe4:0x9461ed,1,155);
   if(ball){
    box(w-300,79,14,72,mint,4);box(w-73,113,14,72,0xff9b90,4);
    for(int i=5;i>=0;i--)disc(w-164-i*14,94+i*8,10-i,fg,255-i*40);
   }else if(kind!=3){
    for(int i=0;i<3;i++)block(w-278+i*32,76,32,kind==2?0xf678af:0x49e8dc);
    block(w-246,108,32,kind==2?0xf678af:0x49e8dc);
    for(int i=0;i<3;i++)block(w-125,49+i*26,26,0xb692ff);
    block(w-99,101,26,0xb692ff);
    for(int i=0;i<4;i++)block(w-198+i*30,177,30,0x618cff);
    for(int i=0;i<2;i++)for(int j=0;j<2;j++)block(w-258+i*30,147+j*30,30,0xffc95c);
    for(int i=0;i<2;i++){block(w-197+i*30,147,30,0xff6797);block(w-167+i*30,117,30,0xff6797);}
   }
   gp::LinearGradientBrush fade(gp::Point(0,0),gp::Point(w-229,0),color(0x211d39,255),color(0x211d39,0));
   g.FillRectangle(&fade,0,0,w-230,h);
   gp::LinearGradientBrush veil(gp::Point(0,0),gp::Point(w-330,0),color(0x19182d,244),color(0x19182d,0));
   g.FillRectangle(&veil,0,0,w-331,h);
  }
  g.Restore(state);
 }
};
