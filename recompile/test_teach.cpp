#define NOMINMAX
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <array>
#include <cassert>
#include <vector>
#include <algorithm>
#include <xinput.h>
using namespace std;
using Path=filesystem::path;
#define RP_EMU
namespace keysUI {
using U=uint32_t;
U r[32];
#include "controls.hpp"
}
#include "disc_icons.hpp"
int main(int argc,char** argv){
 assert(argc==2);
 Path folder=argv[1];
 auto& ui=keysUI::overlay;
 ui.W=960;ui.H=720;
 vector<unsigned> image(960*720,0);
 for(int y=60;y<96;y++)for(int x=120;x<156;x++)
  if((y-60)/6==(x-120)/6||y>87)image[y*960+x]=0xffffff;
 auto key=[&](int v){teach::event(nullptr,WM_KEYDOWN,v,0,image);};
 teach::load(folder/"one.icons");
 key(VK_F3);assert(teach::active);
 teach::event(nullptr,WM_LBUTTONDOWN,0,MAKELPARAM(120,60),image);
 teach::event(nullptr,WM_LBUTTONUP,0,MAKELPARAM(156,96),image);
 key(VK_RIGHT);key(VK_RETURN);
 assert(!teach::active&&teach::samples.size()==1);
 teach::load(folder/"two.icons");
 discIcons::detect(image,960,720,320,240);assert(discIcons::hits.empty());
 teach::load(folder/"one.icons");
 discIcons::detect(image,960,720,320,240);
 assert(discIcons::hits.size()==1&&discIcons::hits.front().id==1);
 fill(image.begin(),image.end(),0);
 discIcons::detect(image,960,720,320,240);assert(discIcons::hits.empty());
 key(VK_F3);key(VK_DELETE);key(VK_ESCAPE);
 teach::load(folder/"one.icons");assert(teach::samples.empty());
}
