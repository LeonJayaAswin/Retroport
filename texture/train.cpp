// Fit four 2x subpixel predictors per local edge class by ridge regression.
// Training examples are synthetic high resolution edges, stripes and curves.
#include <cmath>
#include <cstdio>
#include <random>
#include <algorithm>
#include "classify.h"
int main(){
 std::mt19937 gen(303);
 auto rand01=[&](){return double(gen())/4294967296.;};
 double gram[9][9][13]={},err=0,base=0;
 for(int t=0;t<340000;t++){
  double angle=rand01()*6.2831853,dx=cos(angle),dy=sin(angle);
  double bias=rand01()*3-1.5,k=(rand01()-.5)*.8,rate=rand01()*3+.3;
  double width=rand01()*1.6+.2,amplitude=rand01()*100+16;
  double hr[6][6];int lr[9];
  for(int y=0;y<6;y++)for(int x=0;x<6;x++){
   double a=x*.5-1.25,b=y*.5-1.25,u=dx*a+dy*b+bias,v=dx*b-dy*a;
   u+=k*v*v;
   double f=t%4==0?sin(u*rate):t%4==1?tanh((width-fabs(u))*6):tanh(u*12);
   hr[y][x]=128+amplitude*f;
  }
  for(int y=0;y<3;y++)for(int x=0;x<3;x++){
   int i=2*y,j=2*x;
   lr[y*3+x]=int(.25*(hr[i][j]+hr[i+1][j]+hr[i][j+1]+hr[i+1][j+1])+rand01()*5-2);
  }
  int cls=rp_classify(lr);auto& g=gram[cls];
  if(t<320000){
   for(int i=0;i<9;i++){
    for(int j=0;j<9;j++)g[i][j]+=lr[i]*lr[j];
    for(int j=0;j<4;j++)g[i][9+j]+=lr[i]*hr[2+j/2][2+j%2];
   }
   if(t==319999){
    puts("static const short rp_weights[9][4][9]={");
    for(auto& m:gram){
     for(int i=0;i<9;i++)m[i][i]+=50000;
     for(int i=0;i<9;i++){
      double diagonal=m[i][i];
      for(double& v:m[i])v/=diagonal;
      for(int j=0;j<9;j++)if(i!=j){
       double v=m[j][i];for(int z=0;z<13;z++)m[j][z]-=v*m[i][z];
      }
     }
     puts("{");
     for(int j=9;j<13;j++){
      int sum=0;
      for(int i=0;i<9;i++)sum+=int(round(m[i][j]*1024));
      printf("{");
      for(int i=0;i<9;i++){
       int v=int(round(m[i][j]*1024))+(i==4?1024-sum:0);
       printf("%d,",v);m[i][j]=v/1024.;
      }
      puts("},");
     }
     puts("},");
    }
    puts("};");
   }
  }else for(int j=0;j<4;j++){
   double pred=0,target=hr[2+j/2][2+j%2];
   for(int i=0;i<9;i++)pred+=g[i][9+j]*lr[i];
   err+=(target-pred)*(target-pred);base+=(target-lr[4])*(target-lr[4]);
  }
 }
 fprintf(stderr,"Held-out synthetic RMSE: nearest %.3f, learned %.3f\n",sqrt(base/80000),sqrt(err/80000));
}
