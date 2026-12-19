#pragma once
#include <shlobj.h>
#include <set>

struct File {
 Path path;
 string sha;
 bool live=false;
 uintmax_t size=0;
 void check(){
  live=false;
  error_code ec;
  if(!fs::is_regular_file(path,ec)||lower(path.extension().string())!=".exe")return;
  size=fs::file_size(path,ec);
  if(ec||size>32000000||size<2)return;
  ifstream stream(path,ios::binary);
  string bytes(size,'\0');
  if(!stream.read(bytes.data(),size)||bytes[0]!='M'||bytes[1]!='Z')return;
  auto h=digest(bytes);
  if(sha.empty())sha=h;
  live=h==sha;
 }
};
struct Game{
 string id;
 wstring title;
 Path source;
 string hint;
 bool ready=false;
 vector<File> files;
 int active=0;
 File* current(){return files.empty()?nullptr:&files[active];}
 int count()const{return count_if(files.begin(),files.end(),[](auto& f){return f.live;});}
 void refresh(){
  for(auto& f:files)f.check();
  if(current()&&!current()->live)for(int i=0;i<(int)files.size();i++)if(files[i].live){active=i;break;}
 }
 Path profile()const{return self.parent_path()/"profiles"/(id+".json");}
};
const string tet="4d5f11d59e9115da64691a8c935699583815f6cee86e5d8a6a355918c7734a27";
const string pong="c596323f816041779a9c53754e869237b9a75e21f623ec5037a3e8e4dda330b7";
const string variantId="2467a16578531b908326f704c39c2348ad4603e935e9371f80b2b0e6f7dc8ae9";
struct Library{
 vector<Game> games;
 int selected=0;
 Path db;
 Game* game(){return games.empty()?nullptr:&games[selected];}
 int findId(const string& id){
  for(int i=0;i<(int)games.size();i++)if(games[i].id==id)return i;
  return -1;
 }
 void load(){
  wchar_t root[MAX_PATH];
  require(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,root)),"Cannot open Local AppData.");
  auto folder=Path(root)/"RetroPort";fs::create_directories(folder);
  db=folder/("library-"+digest(self.parent_path().u8string()).substr(0,16)+".txt");
  games.clear();selected=0;
  ifstream in(db,ios::binary);
  string tag,id,title,path,hint,sha,last;
  int ready,active;
  while(in>>tag){
   if(tag=="selected")in>>last;
   else if(tag=="game"){
    if(!(in>>id>>quoted(title)>>quoted(path)>>ready>>active>>quoted(hint)))break;
    if(id.size()!=64||id.find_first_not_of("0123456789abcdef")!=string::npos)break;
    games.push_back({id,fs::u8path(title).wstring(),fs::u8path(path),hint,bool(ready)});
    games.back().active=active;
   }else if(tag=="file"&&!games.empty()){
    if(!(in>>sha>>quoted(path)))break;
    if(sha.size()==64)games.back().files.push_back({fs::u8path(path).make_preferred(),sha});
   }else break;
  }
  for(auto& g:games)if(g.active<0||g.active>=(int)g.files.size())g.active=0;
  // One-time migration of known outputs predating the library. Never register
  // an arbitrary EXE based on its name or the folder in which it was found.
  ifstream seeds(self.parent_path()/"recompile"/"existing.txt");
  string type;
  while(seeds>>type>>sha>>quoted(path)){
   File f{(self.parent_path()/fs::u8path(path)).make_preferred(),sha};f.check();if(!f.live)continue;
   id=type=="pong"?pong:type=="variant"?variantId:tet;
   int index=findId(id);
   if(index<0){
    index=int(games.size());
    games.push_back({id,id==pong?L"PSX Pong":id==variantId?L"Tetrade (variant)":L"Tetrade",
      id==variantId?Path{}:self.parent_path()/"games"/(id==pong?"template.cue":"TETRADE_PSX.cue"),"",true});
   }
   auto& list=games[index].files;
   if(none_of(list.begin(),list.end(),[&](auto& item){return item.path==f.path;}))list.push_back(f);
  }
  selected=max(0,findId(last));
  for(auto& g:games)g.refresh();
 }
 void save(){
  Path tmp=db;tmp+=L"."+to_wstring(GetCurrentProcessId())+L".tmp";
  ofstream out(tmp,ios::binary|ios::trunc);
  if(game())out<<"selected "<<game()->id<<"\n";
  for(auto& g:games){
   out<<"game "<<g.id<<" "<<quoted(Path(g.title).u8string())<<" "<<quoted(g.source.u8string())<<" "<<g.ready<<" "<<g.active<<" "<<quoted(g.hint)<<"\n";
   for(auto& f:g.files)out<<"file "<<f.sha<<" "<<quoted(f.path.u8string())<<"\n";
  }
  out.close();
  require(out&&MoveFileExW(tmp.c_str(),db.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),"Could not save game library.");
 }
 void import(const Path& source,const Analysis& a){
  require(!a.profile.empty()||a.ready,a.hint);
  string id=a.profile.empty()?tet:Path(a.profile).stem().string();
  require(id.size()==64&&id.find_first_not_of("0123456789abcdef")==string::npos,"Invalid profile ID.");
  selected=findId(id);
  if(selected<0){
   selected=int(games.size());
   wstring title=id==tet?L"Tetrade":id==pong?L"PSX Pong":source.stem().wstring();
   games.push_back({id,title});
  }
  auto& g=*game();
  g.source=source;g.hint=a.hint;g.ready=a.ready;g.refresh();save();
 }
 void exported(const Path& dest){
  File f{dest};f.check();require(f.live,"Cannot read the exported EXE.");
  auto& g=*game();
  auto& list=g.files;
  list.erase(remove_if(list.begin(),list.end(),[&](auto& old){return old.path==dest;}),list.end());
  list.insert(list.begin(),f);g.active=0;save();
 }
} library;

