#pragma once
#include "slots.hpp"
namespace playerSave {
enum {Strip=701,Write=702,Read=703,Previous=704,ChooseSave,ChooseLoad,StoreSlot,LoadSlot};
int request=0;
bool strip=false,refresh=false;
HMENU menu=nullptr;
string notice;
ULONGLONG until=0;
void report(string s){
 notice=s;until=GetTickCount64()+2600;refresh=true;
}
void command(int id){
 if(id==Strip){
  if(!WritePrivateProfileStringW(L"Display",L"Strip",strip?L"0":L"1",keysUI::config.c_str())){
   report("Could not save display setting");return;
  }
  strip=!strip;refresh=true;
  CheckMenuItem(menu,Strip,MF_BYCOMMAND|(strip?MF_CHECKED:MF_UNCHECKED));
 }else if(id>=Write&&id<=ChooseLoad)request=id;
}
HMENU create(){
 strip=GetPrivateProfileIntW(L"Display",L"Strip",0,keysUI::config.c_str())!=0;
 menu=CreateMenu();
 auto saves=CreatePopupMenu(),view=CreatePopupMenu();
 AppendMenuW(saves,MF_STRING,ChooseSave,L"Save to slot...\tF6");
 AppendMenuW(saves,MF_STRING,ChooseLoad,L"Load from slot...\tF7");
 AppendMenuW(saves,MF_SEPARATOR,0,nullptr);
 AppendMenuW(saves,MF_STRING,Write,L"Quick save\tF5");
 AppendMenuW(saves,MF_STRING,Read,L"Load quick save\tF9");
 AppendMenuW(saves,MF_STRING,Previous,L"Load previous quick save");
 AppendMenuW(view,MF_STRING|(strip?MF_CHECKED:0),Strip,L"Show bottom controls\tF4");
 AppendMenuW(menu,MF_POPUP,(UINT_PTR)saves,L"&Saves");
 AppendMenuW(menu,MF_POPUP,(UINT_PTR)view,L"&View");
 return menu;
}
void draw(){
 using namespace keysUI;
 auto& ui=overlay;
 int W=ui.W,H=ui.H;
 if(strip&&!editing){
  GdiFlush();
  // Fit the entire image above the controls without changing its aspect ratio.
  int h=H-48,w=W*h/H,x0=(W-w)/2;
  static vector<unsigned> row;
  row.resize(W);
  for(int y=0;y<h;y++){
   auto src=ui.screen+(y*H/h)*W;
   for(int x=0;x<w;x++)row[x]=src[x*W/w];
   auto dst=ui.screen+y*W;
   fill(dst,dst+W,0);
   copy_n(row.data(),w,dst+x0);
  }
  ui.box(0,h,W,48,0x211710,0);
  int ids[]={0,8,1,9,3};
  for(int i=0;i<5;i++){
   int a=ids[i],x=(2*i+1)*W/10;
   if(current[0]&masks[a])ui.box(x-76,H-44,152,40,0x735134);
   ui.icon(x-33,H-24,(xbox?pads:keys)[a],xbox);
   ui.label(x+38,H-34,actions[a]);
  }
 }
 if(!notice.empty()){
  if(GetTickCount64()<until){
   ui.box(W/2-255,12,510,36,0x241813);
   ui.label(W/2,20,notice,0xa7f4be);
  }else notice.clear();
 }
 GdiFlush();
}
uint64_t fingerprint(const void* data,size_t n){
 auto bytes=static_cast<const unsigned char*>(data);
 uint64_t h=14695981039346656037ull;
 while(n--)h=(h^*bytes++)*1099511628211ull;
 return h;
}
Path backup(Path p){p+=L".bak";return p;}
void commit(Path p,const char* bytes,size_t n){
 auto tmp=p;tmp+=L".new";
 ofstream f(tmp,ios::binary|ios::trunc);
 f.write(bytes,n);f.close();
 require(bool(f),"Save failed. Check disk space.");
 if(fs::exists(p)){
  require(ReplaceFileW(p.c_str(),tmp.c_str(),backup(p).c_str(),0,nullptr,nullptr),"Could not replace save file.");
 }else require(MoveFileExW(tmp.c_str(),p.c_str(),MOVEFILE_WRITE_THROUGH),"Could not create save file.");
}
struct State {
 Path file;
 string identity;
 size_t size;
 decltype(&::retro_serialize) serialize;
 decltype(&::retro_unserialize) restore;
 vector<char> capture(){
  require(size&&size<=64*1024*1024,"Core does not support quick saves.");
  vector<char> data(size);
  require(serialize(data.data(),size),"Core failed to capture state.");
  return data;
 }
 void write(const vector<unsigned>& image,int W,int H){
  auto data=capture();
  auto hash=fingerprint(data.data(),size);
  data.insert(data.end(),identity.begin(),identity.end());
  data.insert(data.end(),(char*)&hash,(char*)&hash+sizeof(hash));
  require(W>0&&H>0&&image.size()==size_t(W)*H,"No frame for preview.");
  for(int y=0;y<slots::th;++y)for(int x=0;x<slots::tw;++x){
   auto pixel=image[(y*H/slots::th)*W+x*W/slots::tw];
   auto bytes=reinterpret_cast<const char*>(&pixel);
   data.insert(data.end(),bytes,bytes+4);
  }
  commit(file,data.data(),data.size());
 }
 void read(bool previous,char* card,size_t length){
  Path path=previous?backup(file):file;
  require(fs::exists(path),previous?"No previous quick save.":"No quick save yet. Press F5 first.");
  auto lengthOnDisk=fs::file_size(path),base=size+identity.size()+8;
  require(size&&size<=64*1024*1024&&(lengthOnDisk==base||lengthOnDisk==base+slots::bytes),"Incompatible or incomplete save.");
  vector<char> data(size);
  string tag(identity.size(),0);
  uint64_t check=0;
  ifstream in(path,ios::binary);
  in.read(data.data(),size);in.read(tag.data(),tag.size());in.read((char*)&check,8);
  require(in&&tag==identity&&check==fingerprint(data.data(),size),"Wrong disc or damaged save.");
  auto before=capture();
  vector<char> keep;
  if(card&&length)keep.assign(card,card+length);
  bool ok=restore(data.data(),size);
  if(!ok)require(restore(before.data(),size),"Restore failed. Restart the game.");
  if(!keep.empty())memcpy(card,keep.data(),length);
  require(ok,"Core rejected this save.");
 }
};
}
