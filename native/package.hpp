namespace fs=std::filesystem;
using Path=fs::path;
using namespace std;
Path self;
void require(bool ok,const string& s){if(!ok)throw runtime_error(s);}
struct Entry{Path path;string data;uint64_t length()const{return data.empty()?fs::file_size(path):data.size();}};
struct Footer{uint64_t offset,hash,count,type,magic;};
constexpr uint64_t signature=0x3158504550525452ull;
vector<string> extensions={".cue",".bin",".iso",".chd",".pbp",".exe"};
string lower(string s){for(char& c:s)c=tolower((unsigned char)c);return s;}
string track(size_t i){return "track"+to_string(i)+".bin";}
vector<Entry> inputs(Path src,uint64_t& kind){
 string ext=lower(src.extension().string());
 kind=find(extensions.begin(),extensions.end(),ext)-extensions.begin();
 require(kind<extensions.size(),"Select a CUE, BIN, ISO, CHD, PBP or PS-X EXE.");
 require(fs::is_regular_file(src)&&fs::file_size(src)>0,"Source file is missing or empty.");
 vector<Entry> files={{src,{}}};
 if(kind==0){
  require(fs::file_size(src)<1048576,"CUE is too large.");
  ifstream in(src);string line;bool hasTrack=false;
  while(getline(in,line)){
   if(line.substr(0,3)=="\xef\xbb\xbf")line.erase(0,3);
   istringstream row(line);string key;row>>key;key=lower(key);
   if(key=="file"){
    string name,mode;row>>quoted(name)>>mode;
    require(lower(mode)=="binary"&&files.size()<100,"CUE requires local BINARY tracks.");
    auto p=fs::u8path(name);
    require(!p.has_parent_path()&&!p.has_root_path()&&name.find(':')==string::npos,"Keep all CUE tracks beside the CUE file.");
    p=src.parent_path()/p;
    require(fs::is_regular_file(p)&&fs::file_size(p)>0,"Missing disc track: "+name);
    line="FILE \""+track(files.size())+"\" BINARY";
    files.push_back({p,{}});
   }else if(key=="track")hasTrack=true;
   else if(key!="index"&&key!="pregap"&&key!="postgap"&&key!="flags")continue;
   files[0].data+=line+"\n";
  }
  require(files.size()>1&&hasTrack,"CUE has no disc tracks.");
 }else{
  ifstream in(src,ios::binary);string header(8,0);in.read(header.data(),8);
  if(kind==5)require(header=="PS-X EXE"&&fs::file_size(src)>=2048,"Expected a PS1 executable, not a Windows application.");
  if(kind==3)require(header=="MComprHD","Invalid CHD header.");
  if(kind==4)require(header.substr(0,4)==string("\0PBP",4),"Invalid PBP header.");
  if(kind==1||kind==2)require(fs::file_size(src)>=32768,"Disc image is too short.");
 }
 return files;
}
void transfer(istream& in,ostream& out,uint64_t size,uint64_t& hash){
 vector<char> buf(256*1024);
 while(size){
  auto n=min<uint64_t>(size,buf.size());
  require(bool(in.read(buf.data(),n)),"Truncated input.");
  require(bool(out.write(buf.data(),n)),"Write failed. Check disk space.");
  for(size_t i=0;i<n;i++)hash=(hash^(unsigned char)buf[i])*1099511628211ull;
  size-=n;
 }
}
void build(Path src,Path dest){
 uint64_t kind;auto files=inputs(src,kind);
 require(!fs::exists(dest),"Output exists. Choose a new name to protect existing files.");
 require(lower(dest.extension().string())==".exe","Choose an .exe output name.");
 Path temp=dest;temp+=L".building";
 require(CopyFileW(self.c_str(),temp.c_str(),TRUE),"Cannot create export. Check permissions and free space.");
 try{
  Footer f{fs::file_size(self),14695981039346656037ull,files.size(),kind,signature};
  ofstream out(temp,ios::binary|ios::app);
  for(auto& file:files){
   auto len=file.length();out.write((char*)&len,8);
   if(file.data.empty()){ifstream in(file.path,ios::binary);transfer(in,out,len,f.hash);}
   else{istringstream in(file.data);transfer(in,out,len,f.hash);}
  }
  out.write((char*)&f,sizeof(f));out.close();require(bool(out),"Export write failed.");
  require(MoveFileW(temp.c_str(),dest.c_str()),"Cannot finalize the export.");
 }catch(...){error_code ec;fs::remove(temp,ec);throw;}
}
Footer footer(){
 Footer f{};ifstream in(self,ios::binary);in.seekg(-streamoff(sizeof(f)),ios::end);in.read((char*)&f,sizeof(f));return f;
}
struct Workspace{
 Path dir,old=fs::current_path();
 Workspace(){
  GUID g;require(CoCreateGuid(&g)==S_OK,"Cannot initialize workspace.");
  wchar_t id[50];StringFromGUID2(g,id,50);
  dir=fs::temp_directory_path()/(wstring(L"RetroPort-")+id);
  require(fs::create_directory(dir),"Cannot create temporary folder.");
 }
 ~Workspace(){error_code ec;fs::current_path(old,ec);fs::remove_all(dir,ec);}
 string unpack(Footer f){
  require(f.count&&f.count<=100&&f.type<extensions.size()&&f.offset<fs::file_size(self),"Invalid export footer.");
  ifstream in(self,ios::binary);in.seekg(f.offset);
  string name="disc"+extensions[f.type];uint64_t hash=14695981039346656037ull;
  for(size_t i=0;i<f.count;i++){
   uint64_t len=0;in.read((char*)&len,8);
   require(in&&len&&len<=fs::file_size(self)-uint64_t(in.tellg()),"Invalid disc data.");
   ofstream out(dir/(i?track(i):name),ios::binary);
   transfer(in,out,len,hash);out.close();require(bool(out),"Extraction failed.");
  }
  require(hash==f.hash&&uint64_t(in.tellg())+sizeof(f)==fs::file_size(self),"Disc data checksum failed.");
  return name;
 }
 HMODULE core(){
  auto r=FindResourceW(nullptr,MAKEINTRESOURCEW(101),RT_RCDATA);
  require(r,"Missing embedded PCSX-ReARMed core.");
  auto data=LockResource(LoadResource(nullptr,r));
  Path p=dir/"core.dll";ofstream out(p,ios::binary);
  out.write((char*)data,SizeofResource(nullptr,r));out.close();
  require(bool(out),"Cannot write emulator core.");
  auto dll=LoadLibraryExW(p.c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
  require(dll,"Cannot load embedded PCSX-ReARMed.");
  return dll;
 }
};
