#include "prompt_model.hpp"
#include <cassert>
#include <iostream>
int main(){
 for(int n:{11,15,19,23}){
  int W=384,H=256;
  std::vector<unsigned> img(W*H,0x151515);
  unsigned colors[]={0x4488ff,0xe568da,0xf53238,0x38d275,0x4488ff,0xf53238};
  for(int i=0;i<6;i++)for(int y=0;y<n;y++)for(int x=0;x<n;x++){
   int a=x-n/2,b=y-n/2,r=n/2,t=std::max(1,n/10);
   double radius=std::sqrt(a*a+b*b);
   bool fill[]={std::abs(std::abs(a)-std::abs(b))<=t,
    std::max(std::abs(a),std::abs(b))>=r-t,
    radius<=r+.25&&radius>=r-t-.65,
    std::abs(2*std::abs(a)-y)<=t*2||y>=n-1-t,
    std::min(std::abs(a),std::abs(b))<=t,true};
   if(fill[i])img[(90+y)*W+30+50*i+x]=colors[i];
  }
  auto result=promptModel::locate(img,W,H,W,H);
  std::cout<<n<<":";
  for(auto v:result)std::cout<<" "<<v.id;
  std::cout<<std::endl;
  int ids[]={0,1,8,9};
  assert(result.size()==4);
  for(int i=0;i<4;i++)assert(result[i].id==ids[i]&&result[i].x==30+50*i);
 }
}
