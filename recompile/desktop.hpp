#include "library.hpp"
#include "art.hpp"
#include <shellapi.h>
constexpr int W=1060,H=678;
float zoom=1;
HWND mainWindow;
bool busy=false;
int firstGame=0,firstFile=0,hover=0;
wstring notice;
bool warning=false;
struct Button{int id,x,y,w,h;const wchar_t* name;};
const Button buttons[]={
 {1,862,17,166,44,L"Import game"},{2,480,334,164,46,L"Export EXE"},
 {3,316,334,152,46,L"Play"},{4,656,334,166,46,L"View profile"},{5,834,334,194,46,L"Open folder"},
 {6,205,91,29,30,L"Previous games"},{7,237,91,29,30,L"More games"},
 {8,957,401,31,30,L"Previous builds"},{9,995,401,31,30,L"More builds"},
 {10,17,137,250,79,L"Game 1"},{11,17,224,250,79,L"Game 2"},{12,17,311,250,79,L"Game 3"},
 {13,17,398,250,79,L"Game 4"},{14,17,485,250,79,L"Game 5"},
 {20,316,442,712,57,L"Build 1"},{21,316,503,712,57,L"Build 2"},{22,316,564,712,57,L"Build 3"}
};
int px(int n){return int(n*zoom+.5f);}
int theme(Game* g){return !g?3:g->id==pong?1:g->id==variantId?2:g->id==tet?0:3;}
wstring wide(string s){return wstring(s.begin(),s.end());}
bool available(Path p){error_code ec;return fs::is_regular_file(p,ec);}
void flash(wstring msg=L"",bool error=false){notice=msg;warning=error;}
void reveal(){
 auto g=library.game();
 firstGame=library.selected/5*5;firstFile=g?g->active/3*3:0;
}
void syncUI(){
 auto g=library.game();auto file=g?g->current():nullptr;
 for(auto b:buttons){
  auto h=GetDlgItem(mainWindow,b.id);
  bool show=true,enable=true;
  wstring label=b.name;
  if(b.id==2)enable=g&&g->ready&&available(g->source);
  if(b.id==3)enable=file&&file->live;
  if(b.id==4)enable=g&&available(g->profile());
  if(b.id==5)enable=file&&available(file->path);
  if(b.id==6||b.id==7){
   show=library.games.size()>5;enable=b.id==6?firstGame>0:firstGame+5<int(library.games.size());
  }
  if(b.id==8||b.id==9){
   show=g&&g->files.size()>3;enable=show&&(b.id==8?firstFile>0:firstFile+3<int(g->files.size()));
  }
  if(b.id>=10&&b.id<20){
   int i=firstGame+b.id-10;show=i<int(library.games.size());
   if(show)label=library.games[i].title;
  }
  if(b.id>=20){
   int i=firstFile+b.id-20;show=g&&i<int(g->files.size());
   if(show)label=g->files[i].path.wstring();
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
 c.box(18,585,248,70,0x1d1f2d,11);c.text(33,593,220,25,L"Drop a PS1 file here",15,fg,true);
 c.text(33,620,219,24,L"CUE   /   BIN   /   ISO   /   EXE",13,muted);
 c.cover(316,103,712,211,theme(g),false);
 c.text(343,123,410,29,L"P L A Y S T A T I O N    /    0 1",12,0xe0d2ff,true);
 c.text(340,150,376,74,g?g->title:L"Your library",g&&g->title.size()>12?33:48,fg,true);
 auto f=g?g->current():nullptr;auto live=f&&f->live;
 auto state=!g?L"Import a game":live?L"Ready to play":f?L"File missing or changed":g->ready?L"Ready to export":L"Unsupported";
 c.disc(353,251,5,live||!f&&g&&g->ready?mint:0xffbf72);
 c.text(365,234,280,34,state,17,fg,true);
 c.text(314,396,237,40,L"Exported builds",20,fg,true);
 int n=g?int(g->files.size()):0;
 if(n)c.text(655,399,290,35,to_wstring(firstFile+1)+L" – "+to_wstring(min(n,firstFile+3))+L" of "+to_wstring(n),14,muted,false,2);
 if(!n){
  c.box(316,442,712,178,panel,12);
  c.text(336,474,668,42,g?(g->ready?L"Create your first Windows build":L"Native export unavailable"):L"Import a game to get started",21,fg,true);
  c.text(336,518,663,34,g?(g->ready?L"Choose Export EXE to save a standalone Windows game.":L"View the profile to check compatibility and missing services."):L"Your games and exported files will appear here.",16,muted);
 }
 c.text(315,633,715,33,notice.empty()?L"F1  •  Customize keyboard, mouse and Xbox controls in game":notice,14,warning?0xffbc91:notice.empty()?muted:mint);
}
void paintButton(Canvas& c,int id,int w,int h,bool enabled,bool pushed,bool focused){
 auto g=library.game();bool hot=hover==id&&enabled;
 c.box(0,0,w,h,id>=10&&id<20?0x14151f:id==1?panel:bg);
 if(id>=10&&id<20){
  int i=firstGame+id-10;if(i>=int(library.games.size()))return;
  auto& row=library.games[i];bool active=i==library.selected;
  if(active||hot)c.box(0,0,w,h,active?0x302c49:raised,12);
  if(active)c.box(0,18,4,43,lilac,2);
  c.cover(13,12,54,54,theme(&row),true);
  c.text(78,12,167,28,row.title,16,fg,true);
  int count=row.count();
  c.text(78,40,165,23,count?to_wstring(count)+(count==1?L" export":L" exports"):row.ready?L"Not exported":L"Unsupported",14,active?0xccc1f4:muted);
 }else if(id>=20){
  int i=firstFile+id-20;if(!g||i>=int(g->files.size()))return;
  auto& file=g->files[i];bool active=i==g->active;
  c.box(0,0,w,h,active?0x72cbb1:hot?0x686984:edge,10);
  c.box(1,1,w-2,h-2,active?0x192c2c:hot?raised:panel,9);
  c.disc(24,28,8,active?mint:muted);c.disc(24,28,6,active?0x192c2c:panel);
  if(active)c.disc(24,28,4,mint);
  c.text(46,4,498,25,file.path.filename().wstring(),15,fg,true);
  auto path=file.path.parent_path().wstring();
  if(path.size()>64)path=path.substr(0,3)+L"…"+path.substr(path.size()-59);
  c.text(46,28,509,23,path,13,muted);
  wostringstream ss;ss<<fixed<<setprecision(2)<<file.size/1048576.0<<L" MB";
  c.text(544,7,148,42,file.live?ss.str():L"Missing / changed",14,file.live?(active?mint:muted):0xffb99c,false,2);
 }else{
  bool primary=id==1||id==3;
  auto fill=primary?(pushed?0x61ba9e:hot?0xabffe2:mint):(pushed?0x33324e:hot?0x37394a:raised);
  c.box(0,0,w,h,enabled?fill:0x1c1e29,9);
  auto ink=!enabled?0x77798f:primary?0x10251e:fg;
  if(id==1){c.line(23,22,37,22,ink,2);c.line(30,15,30,29,ink,2);}
  if(id==3)c.poly({{39,15},{39,31},{52,23}},ink);
  if(id==2){c.line(27,15,27,28,ink,2);c.line(21,22,27,28,ink,2);c.line(27,28,33,22,ink,2);c.line(19,32,35,32,ink,2);}
  if(id==5){c.box(23,17,20,14,ink,2);c.box(23,14,9,7,ink,2);}
  const wchar_t* labels[]={L"",L"Import game",L"Export EXE",L"Play",L"View profile",L"Open folder",L"‹",L"›",L"‹",L"›"};
  int left=id<=5&&id!=4?23:0;c.text(left,0,w-left,h,labels[id],id>5?22:16,ink,true,1);
 }
 if(focused)c.line(12,h-3,w-12,h-3,lilac,2);
}

