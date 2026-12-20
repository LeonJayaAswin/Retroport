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
Path outputFor(const string& id){
 auto name=id==tet?string("Tetrade"):id==pong?string("Pong"):"Game-"+id.substr(0,16);
 return self.parent_path()/"exports"/name/(name+".exe");
}
Path discFor(const string& id){
 auto root=self.parent_path()/"games";
 if(id==tet)return root/"Tetrade"/"TETRADE_PSX.cue";
 if(id==pong)return root/"Pong"/"template.cue";
 if(id=="a045fa4848885981336ed45b8911f48e037e728c81bd994669a7498fa6c65788")return root/"MyFate"/"hellocpp.cue";
 return {};
}
struct Library{
 map<string,Game> removed;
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
  games.clear();removed.clear();selected=0;
  ifstream in(db,ios::binary);
  string tag,id,title,path,hint,sha,last;
  int ready,active;set<string> hidden;
  while(in>>tag){
   if(tag=="removed"){in>>id;hidden.insert(id);}
   else if(tag=="selected")in>>last;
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
  in.close();
  // Migrate old library paths without touching any external game files.
  games.erase(remove_if(games.begin(),games.end(),[](auto& g){
   return g.id==variantId && g.source.empty();
  }),games.end());
  for(auto& g:games){
   error_code ec;
   auto disc=discFor(g.id);
   if(!fs::is_regular_file(g.source,ec)&&fs::is_regular_file(disc,ec))g.source=disc;
   g.files.erase(remove_if(g.files.begin(),g.files.end(),[&](auto& f){
    auto rel=f.path.lexically_relative(self.parent_path()).generic_string();
    return !fs::exists(f.path,ec)&&(rel.rfind("exports/",0)==0||rel.rfind("games/",0)==0);
   }),g.files.end());
   g.active=0;
  }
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
      discFor(id),"",true});
   }
   auto& list=games[index].files;
   if(none_of(list.begin(),list.end(),[&](auto& item){return item.path==f.path;}))list.push_back(f);
  }
  for(auto& g:games){
   g.refresh();
   for(int i=0;i<int(g.files.size());i++)if(g.files[i].live&&g.files[i].path==outputFor(g.id))g.active=i;
   if(g.current()&&g.current()->live)g.files={*g.current()};
   else g.files.clear();
   g.active=0;
  }
  for(auto& key:hidden){
   int i=findId(key);
   if(i>=0){removed.emplace(key,games[i]);games.erase(games.begin()+i);}
  }
  selected=max(0,findId(last));
 }
 void save(){
  Path tmp=db;tmp+=L"."+to_wstring(GetCurrentProcessId())+L".tmp";
  ofstream out(tmp,ios::binary|ios::trunc);
  if(game())out<<"selected "<<game()->id<<"\n";
  auto writeGame=[&](const Game& g){
   out<<"game "<<g.id<<" "<<quoted(Path(g.title).u8string())<<" "<<quoted(g.source.u8string())<<" "<<g.ready<<" "<<g.active<<" "<<quoted(g.hint)<<"\n";
   for(auto& f:g.files)out<<"file "<<f.sha<<" "<<quoted(f.path.u8string())<<"\n";
  };
  for(auto& g:games)writeGame(g);
  for(auto& item:removed){out<<"removed "<<item.first<<"\n";writeGame(item.second);}
  out.close();
  require(out&&MoveFileExW(tmp.c_str(),db.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),"Could not save game library.");
 }
 void import(Path source,const Analysis& a){
    if(!a.cue.empty()){
     auto leaf=fs::u8path(a.cue);
     require(leaf==leaf.filename()&&lower(leaf.extension().string())==".cue","Invalid disc reference");
     source=source.parent_path()/leaf;
    }
  require(!a.profile.empty()||a.ready,a.hint);
  string id=a.profile.empty()?tet:Path(a.profile).stem().string();
  require(id.size()==64&&id.find_first_not_of("0123456789abcdef")==string::npos,"Invalid profile ID.");
  if(!a.ready&&id!=a.payload&&findId(id)<0){
   int legacy=findId(a.payload);
   if(legacy>=0&&!games[legacy].ready&&games[legacy].files.empty()){
    auto& item=games[legacy];
    if(item.source==source||item.source.parent_path()/item.source.stem()==source.parent_path()/source.stem())item.id=id;
   }
  }
  if(removed.count(id)){games.push_back(removed.at(id));removed.erase(id);}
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
  g.files={f};g.active=0;save();
 }
 void forget(){
  auto& g=*game();removed[g.id]=g;games.erase(games.begin()+selected);
  selected=max(0,min(selected,int(games.size())-1));save();
 }
} library;

