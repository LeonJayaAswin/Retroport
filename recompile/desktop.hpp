#include "library.hpp"
#include "slots.hpp"
#include "art.hpp"
#include <shellapi.h>
constexpr int W=1060,H=678;
float zoom=1;
HWND mainWindow;
bool busy=false;
int firstGame=0,hover=0;
wstring notice;
bool warning=false;
struct Button{int id,x,y,w,h;const wchar_t* name;};
const Button buttons[]={
 {9,665,17,184,44,L"Import folder"},{1,862,17,166,44,L"Import file"},{2,316,334,164,46,L"Export EXE"},
 {3,316,334,164,46,L"Play"},{4,674,334,166,46,L"View profile"},{5,492,334,170,46,L"Open folder"},
 {6,205,91,29,30,L"Previous games"},{7,237,91,29,30,L"More games"},
 {16,492,397,170,38,L"Continue"},{17,674,397,166,38,L"Load save"},
 {8,852,397,176,38,L"Play disc"},
 {15,852,334,176,46,L"Delete game"},
 {10,17,137,250,79,L"Game 1"},{11,17,224,250,79,L"Game 2"},{12,17,311,250,79,L"Game 3"},
 {13,17,398,250,79,L"Game 4"},{14,17,485,250,79,L"Game 5"},
};
int px(int n){return int(n*zoom+.5f);}
int theme(Game* g){return !g?3:g->id==pong?1:g->id==variantId?2:g->id==tet?0:3;}
wstring wide(string s){return fs::u8path(s).wstring();}
bool available(Path p){error_code ec;return fs::is_regular_file(p,ec);}
void flash(wstring msg=L"",bool error=false){notice=msg;warning=error;}
void reveal(){
 firstGame=library.selected/5*5;
}
void syncUI(){
 auto g=library.game();auto file=g?g->current():nullptr;
 bool saved=g&&available(g->source)&&slots::latest(library.db.parent_path()/"Cards",g->id)>=0;
 for(auto b:buttons){
  auto h=GetDlgItem(mainWindow,b.id);
  bool show=true,enable=true;
  wstring label=b.name;
  if(b.id==2){show=!file||!file->live;enable=g&&available(g->source)&&(g->ready||available(self.parent_path()/"RetroPortPlayer.exe"));}
  if(b.id==8){show=g&&g->ready;enable=show&&available(g->source)&&available(self.parent_path()/"RetroPortPlayer.exe");}
  if(b.id==16||b.id==17){show=g!=nullptr;enable=saved&&available(self.parent_path()/"RetroPortPlayer.exe");}
  if(b.id==15)enable=g!=nullptr;
  if(b.id==3)show=enable=file&&file->live;
  if(b.id==4)enable=g&&available(g->profile());
  if(b.id==5)enable=g&&(file||available(g->source));
  if(b.id==6||b.id==7){
   show=library.games.size()>5;enable=b.id==6?firstGame>0:firstGame+5<int(library.games.size());
  }
  if(b.id>=10&&b.id<15){
   int i=firstGame+b.id-10;show=i<int(library.games.size());
   if(show)label=library.games[i].title;
  }
  SetWindowTextW(h,label.c_str());EnableWindow(h,!busy&&enable);
  ShowWindow(h,show?SW_SHOWNA:SW_HIDE);
 }
 RedrawWindow(mainWindow,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
void paintPage(Canvas& c){
 auto g=library.game();
 c.box(0,0,W,H,bg);c.box(0,0,W,78,panel);c.box(0,78,284,H-78,0x14151f);
 c.line(0,78,W,78,edge);c.line(284,78,284,H,edge);
 c.poly({{28,53},{43,23},{57,23},{42,53}},mint);c.poly({{47,53},{58,31},{70,31},{59,53}},lilac);
 c.text(79,14,155,48,L"RetroPort",27,fg,true);
 c.line(231,26,231,52,edge);c.text(249,18,350,42,L"PlayStation   /   Windows x64",15,muted);
 c.text(24,86,171,41,L"Library  ·  "+to_wstring(library.games.size()),20,fg,true);
 if(library.games.empty())c.text(24,140,234,50,L"No games imported",15,muted);
 c.box(18,585,248,70,0x1d1f2d,11);c.text(33,593,220,25,L"Drop a folder or disc",15,fg,true);
 c.text(33,620,219,24,L"CUE   /   BIN   /   ISO   /   EXE",13,muted);
 c.cover(316,103,712,211,theme(g),false);
 c.text(343,123,410,29,L"P L A Y S T A T I O N    /    0 1",12,0xe0d2ff,true);
 c.text(340,150,376,74,g?g->title:L"Your library",g&&g->title.size()>12?33:48,fg,true);
 auto f=g?g->current():nullptr;auto live=f&&f->live;
 auto state=!g?L"Import a game":live?L"Ready to play":f?L"File missing or changed":g->ready?L"Ready to export":L"Play original disc";
 c.disc(353,251,5,live||(!f&&g&&available(g->source))?mint:0xffbf72);
 c.text(365,234,280,34,state,17,fg,true);
 c.text(314,397,400,40,L"Game files",20,fg,true);
 if(g){
  for(int i=0;i<2;i++){
   int y=444+88*i;
   auto path=i?(f?f->path:Path{}):g->source;
   bool exists=available(path);
   c.box(316,y,712,77,panel,10);
   c.box(332,y+17,62,43,i?0x203937:0x352d50,8);
   c.text(332,y+17,62,43,i?L"EXE":L"PS1",15,i?mint:lilac,true,1);
   wstring name=i?L"Windows game":L"Original disc";
   c.text(410,y+7,458,30,name,16,fg,true);
   auto rel=path.lexically_relative(self.parent_path());
   auto detail=exists?(!rel.empty()&&*rel.begin()!=L".."?rel.wstring():path.wstring()):
     i?(g->ready?L"Export once to start playing.":L"Play the original disc with PCSX-ReARMed."):L"Import your original disc file to reconnect it.";
   c.text(410,y+35,600,29,detail,14,muted);
   c.text(803,y+7,202,30,i?(live?L"Ready to play":L"No export"):exists?L"Linked":L"Missing",14,(i?live:exists)?mint:muted,false,2);
  }
 }else{
  c.text(316,465,690,45,L"Choose Import game to add a PS1 game.",19,muted);
 }
 c.text(315,633,715,33,notice.empty()?(g&&!g->ready?wide(g->hint):L"F1  •  Customize keyboard, mouse and Xbox controls in game"):notice,14,warning?0xffbc91:notice.empty()?muted:mint);
}
void paintButton(Canvas& c,int id,int w,int h,bool enabled,bool pushed,bool focused){
 auto g=library.game();bool hot=hover==id&&enabled;
 c.box(0,0,w,h,id>=10&&id<20?0x14151f:id==1?panel:bg);
 if(id>=10&&id<15){
  int i=firstGame+id-10;if(i>=int(library.games.size()))return;
  auto& row=library.games[i];bool active=i==library.selected;
  if(active||hot)c.box(0,0,w,h,active?0x302c49:raised,12);
  if(active)c.box(0,18,4,43,lilac,2);
  c.cover(13,12,54,54,theme(&row),true);
  c.text(78,12,167,28,row.title,16,fg,true);
  int count=row.count();
  c.text(78,40,165,23,count?L"Ready to play":row.ready?L"Not exported":L"Disc player",14,active?0xccc1f4:muted);
 }else if(id==9){
  c.box(0,0,w,h,hot?0x37394a:raised,9);c.text(0,0,w,h,L"Import folder",16,enabled?mint:muted,true,1);
 }else if(id==8){
  c.box(0,0,w,h,hot?0x37394a:raised,9);c.text(0,0,w,h,L"Play disc",16,enabled?mint:muted,true,1);
 }else if(id==16||id==17){
  c.box(0,0,w,h,enabled?(hot?0x3b4e50:0x233738):0x1c1e29,9);
  c.text(0,0,w,h,id==16?L"Continue":L"Load save",16,enabled?mint:muted,true,1);
 }else if(id==15){
  c.box(0,0,w,h,hot?0x59303e:0x34232e,9);
  c.text(0,0,w,h,L"Delete game",16,enabled?0xffadbc:muted,true,1);
 }else{
  bool primary=id==1||id==3||id==2;
  auto fill=primary?(pushed?0x61ba9e:hot?0xabffe2:mint):(pushed?0x33324e:hot?0x37394a:raised);
  c.box(0,0,w,h,enabled?fill:0x1c1e29,9);
  auto ink=!enabled?0x77798f:primary?0x10251e:fg;
  if(id==1){c.line(23,22,37,22,ink,2);c.line(30,15,30,29,ink,2);}
  if(id==3)c.poly({{39,15},{39,31},{52,23}},ink);
  if(id==2&&g&&!g->ready)c.poly({{28,15},{28,31},{41,23}},ink);
  else if(id==2){c.line(27,15,27,28,ink,2);c.line(21,22,27,28,ink,2);c.line(27,28,33,22,ink,2);c.line(19,32,35,32,ink,2);}
  if(id==5){c.box(23,17,20,14,ink,2);c.box(23,14,9,7,ink,2);}
  const wchar_t* labels[]={L"",L"Import file",L"Export EXE",L"Play",L"View profile",L"Open folder",L"‹",L"›",L"‹",L"›"};
  int left=id<=5&&id!=4?23:0;c.text(left,0,w-left,h,id==2&&g&&!g->ready?L"Play disc":labels[id],id>5?22:16,ink,true,1);
 }
 if(focused)c.line(12,h-3,w-12,h-3,lilac,2);
}

