#pragma once
static int rp_classify(const int *v){
 int x=v[2]-v[0]+2*(v[5]-v[3])+v[8]-v[6];
 int y=v[6]-v[0]+2*(v[7]-v[1])+v[8]-v[2];
 int ax=x<0?-x:x,ay=y<0?-y:y;
 if(ax+ay<45)return 8;
 if(ay*5<=ax)return 0;
 if(ax*5<=ay)return 4;
 int octant=ay*3<ax*2?1:ax*3<ay*2?3:2;
 return (x<0)==(y<0)?octant:8-octant;
}
