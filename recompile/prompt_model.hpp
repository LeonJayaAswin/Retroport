#pragma once
#include <array>
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>
namespace promptModel {
using Shape=std::array<uint8_t,144>;
struct Example { int id; Shape shape; };
struct Box {int x,y,w,h,id;};
// Train a nearest-neighbour classifier on variable-width strokes, aspect
// ratios and resolutions. A rejected patch is never assigned a binding.
template<class Sample> Shape normalize(int w,int h,Sample sample){
 Shape out{};
 for(int y=0;y<12;y++)for(int x=0;x<12;x++){
  int sum=0;
  for(int v=0;v<3;v++)for(int u=0;u<3;u++)
   sum+=sample((6*x+2*u+1)*w/72,(6*y+2*v+1)*h/72);
  out[y*12+x]=uint8_t(sum*255/9);
 }
 return out;
}
inline std::vector<Example> train(){
 std::vector<Example> examples;
 for(int n:{9,12,17,24})for(int h:{n,n*4/5})for(double t:{0.14,0.21,0.29,0.36})
 for(int id:{0,1,8,9,-1,-2,-3}){
  auto shape=normalize(n,h,[=](int i,int j){
   double x=std::abs(2.*i/(n-1)-1.),y=2.*j/(h-1)-1.;
   switch(id){
    case 0:return std::abs(x-std::abs(y))<=t;
    case 1:return std::max(x,std::abs(y))>=1-t;
    case 8:return std::abs(std::sqrt(x*x+y*y)-(1-t/2))<=t/2+0.07;
    case 9:return std::abs(x-(y+1)*.5)<=t*.72||y>=1-t;
    case -1:return x<t||std::abs(y)<t;
    case -2:return true;
    default:return x<t||y< -1+t;
   }
  });
  examples.push_back({id,shape});
 }
 return examples;
}
inline int predict(const Shape& patch){
 static const auto bank=train();
 int best[5]={40000,40000,40000,40000,40000};
 for(auto& ex:bank){
  int k=ex.id==0?0:ex.id==1?1:ex.id==8?2:ex.id==9?3:4;
  int d=0;
  for(int i=0;i<144;i++)d+=std::abs(int(patch[i])-ex.shape[i]);
  best[k]=std::min(best[k],d);
 }
 int k=int(std::min_element(best,best+5)-best),d=best[k];
 best[k]=40000;
 if(k==4||d>5050||*std::min_element(best,best+5)<d+950)return -1;
 constexpr int ids[]={0,1,8,9};return ids[k];
}
inline int color(unsigned c){
 int r=(c>>16)&255,g=(c>>8)&255,b=c&255;
 if(std::max({r,g,b})<125)return 0;
 if(b>r+50&&b>g+26)return 1;
 if(r>g+45&&b>g+38&&std::abs(r-b)<85)return 2;
 if(r>g+56&&r>b+50)return 3;
 if(g>r+43&&g>b+15)return 4;
 return 0;
}
inline std::vector<Box> locate(const std::vector<unsigned>& picture,int W,int H,int w,int h){
 std::vector<Box> found;
 if(w<64||h<64||w>W||h>H||w>800||h>600)return found;
 static std::vector<uint8_t> mask;
 mask.resize(w*h);
 for(int y=0;y<h;y++){
  auto row=picture.data()+((y*H+h-1)/h)*W;
  for(int x=0;x<w;x++)mask[y*w+x]=color(row[(x*W+w-1)/w]);
 }
 static std::vector<int> queue;
 int candidates=0;
 for(int p=0;p<w*h;p++){
  int value=mask[p];if(!value)continue;
  int l=p%w,r=l,t=p/w,b=t;
  queue.clear();queue.push_back(p);mask[p]=0;
  for(size_t i=0;i<queue.size();i++){
   int x=queue[i]%w,y=queue[i]/w;
   l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=std::max(b,y);
   for(int j=std::max(0,y-1);j<=std::min(h-1,y+1);j++)
    for(int k=std::max(0,x-1);k<=std::min(w-1,x+1);k++){
     int q=j*w+k;
     if(mask[q]==value){mask[q]=0;queue.push_back(q);}
    }
  }
  int dx=r-l+1,dy=b-t+1;
  if(dx<7||dy<7||dx>w/8||dy>h/6||dx*10<dy*7||dy*10<dx*7||
     queue.size()*7<size_t(dx*dy)||queue.size()*4>size_t(dx*dy*3))continue;
  if(++candidates>96)break;
  std::vector<uint8_t> bits(dx*dy);
  for(int q:queue)bits[(q/w-t)*dx+q%w-l]=1;
  int id=predict(normalize(dx,dy,[&](int x,int y){return bits[y*dx+x];}));
  constexpr int expected[]={-1,0,1,8,9};
  if(id==expected[value])found.push_back({l,t,dx,dy,id});
 }
 return found;
}
}
