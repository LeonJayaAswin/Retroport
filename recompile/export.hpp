#include <bcrypt.h>
namespace fs=std::filesystem;
using Path=fs::path;
using namespace std;
Path self;
void require(bool ok,const string& why){if(!ok)throw runtime_error(why);}
string lower(string s){for(char& c:s)c=tolower((unsigned char)c);return s;}
string digest(const string& data){
 BYTE sum[32];BCRYPT_ALG_HANDLE alg{};
 require(!BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0),"Cannot open SHA-256");
 BCRYPT_HASH_HANDLE ctx{};
 auto ret=BCryptCreateHash(alg,&ctx,nullptr,0,nullptr,0,0);
 if(!ret)ret=BCryptHashData(ctx,(BYTE*)data.data(),ULONG(data.size()),0);
 if(!ret)ret=BCryptFinishHash(ctx,sum,32,0);
 if(ctx)BCryptDestroyHash(ctx);
 BCryptCloseAlgorithmProvider(alg,0);require(!ret,"Cannot read game fingerprint");
 ostringstream s;for(auto v:sum)s<<hex<<setw(2)<<setfill('0')<<int(v);return s.str();
}
struct Build{Path path;string body;};
Build inspect(Path path){
 if(lower(path.extension().string())==".cue"){
  require(fs::file_size(path)<65536,"Invalid CUE sheet.");
  ifstream in(path);string line,track;
  while(getline(in,line)){
   if(line.substr(0,3)=="\xef\xbb\xbf")line.erase(0,3);
   istringstream row(line);string key;row>>key;
   if(lower(key)=="file"){
    require(track.empty(),"This profile requires a single-track BIN.");
    row>>quoted(track);
   }
  }
  Path name=fs::u8path(track);
  require(!name.empty()&&!name.has_parent_path()&&track.find(':')==string::npos,"CUE must reference a local BIN.");
  path=path.parent_path()/name;
 }
 require(fs::is_regular_file(path),"Game file missing.");
 auto ext=lower(path.extension().string());
 require(ext==".exe"||ext==".bin"||ext==".iso","Select a PS1 BIN, CUE, ISO or PS-X EXE.");
 ifstream in(path,ios::binary);string prefix(1024*1024,0);in.read(prefix.data(),prefix.size());prefix.resize(in.gcount());
 auto pos=prefix.find("PS-X EXE");
 require(pos!=string::npos,"No supported PS-X EXE found. Select Tetrade v1.0.");
 size_t stride=pos%2352==24?2352:2048;
 string s(634880,0);
 in.clear();
 for(size_t i=0;i<s.size();i+=2048){
  in.seekg(pos+stride*(1+i/2048));
  require(bool(in.read(s.data()+i,2048)),"Incomplete game data.");
 }
 require(digest(s)=="4d5f11d59e9115da64691a8c935699583815f6cee86e5d8a6a355918c7734a27","Unsupported revision. Native translation currently covers Tetrade v1.0 only.");
 return {path,std::move(s)};
}
bool toolchain(){
 auto dir=self.parent_path();
 return fs::exists(dir/"recompile"/"rebuild.py")&&fs::exists(dir/"tools"/"llvm-mingw-20261215-ucrt-x86_64"/"bin"/"clang++.exe");
}
struct Analysis{bool ready=false;string summary,hint,profile,payload,cue;};
struct Scan{vector<pair<Path,Analysis>> games;string warning;};
Analysis analyzeGame(Path source,Scan* batch=nullptr){
 if(!toolchain()){
  require(!batch,"Folder scan requires the RetroPort tools folder.");
  inspect(source);return {true,"Tetrade / offline profile","Portable build uses cached native code.",""};
 }
 wchar_t folder[MAX_PATH],path[MAX_PATH];
 require(GetTempPathW(MAX_PATH,folder)&&GetTempFileNameW(folder,L"rpa",0,path),"Cannot create profile status file.");
 auto dir=self.parent_path();
 wstring command=L"python.exe -I \""+(dir/"recompile"/"rebuild.py").wstring()+(batch?L"\" --folder \"":L"\" --inspect \"")+source.wstring()+L"\" \""+path+L"\"";
 STARTUPINFOW info{sizeof(info)};PROCESS_INFORMATION pi{};
 if(!CreateProcessW(nullptr,command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,dir.c_str(),&info,&pi)){
  DeleteFileW(path);throw runtime_error("Python is required for automatic profiles.");
 }
 WaitForSingleObject(pi.hProcess,INFINITE);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
 ifstream stream{Path(path)};Analysis result;string state;
 if(batch){
  string line;getline(stream,line);
  if(line.empty()){stream.close();DeleteFileW(path);throw runtime_error("Folder analysis failed. Check recompile/build.log.");}
  auto count=stoul(line);getline(stream,batch->warning);
  for(size_t i=0;i<count;i++){
   Analysis a;getline(stream,line);auto rel=fs::u8path(line);
   require(!rel.empty()&&!rel.has_root_path()&&*rel.begin()!=L"..","Invalid disc path.");
   getline(stream,state);a.ready=state=="1";
   getline(stream,a.profile);getline(stream,a.payload);getline(stream,a.hint);
   require(bool(stream),"Incomplete folder scan");
   batch->games.emplace_back(source/rel,a);
  }
  stream.close();DeleteFileW(path);
  require(count!=0,batch->warning);
  return {};
 }
 getline(stream,state);getline(stream,result.summary);getline(stream,result.hint);getline(stream,result.profile);getline(stream,result.payload);getline(stream,result.cue);
 stream.close();DeleteFileW(path);
 require(!result.summary.empty(),"Analysis failed. Check recompile/build.log.");
 result.ready=state=="1";return result;
}
void build(Path source,Path dst){
 require(lower(dst.extension().string())==".exe","Select an EXE destination.");
 require(!fs::exists(dst),"File already exists. Choose a different name.");

 if(toolchain()){
  auto dir=self.parent_path();
  wstring command=L"python.exe -I \""+(dir/"recompile"/"rebuild.py").wstring()+L"\" \""+source.wstring()+L"\" \""+dst.wstring()+L"\"";
  STARTUPINFOW info{sizeof(info)};PROCESS_INFORMATION pi{};
  require(CreateProcessW(nullptr,command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,dir.c_str(),&info,&pi),"Cannot run Python compiler driver.");
  WaitForSingleObject(pi.hProcess,INFINITE);DWORD rc=1;GetExitCodeProcess(pi.hProcess,&rc);
  CloseHandle(pi.hProcess);CloseHandle(pi.hThread);
  require(!rc&&fs::exists(dst),"Native compilation failed. See recompile/build.log.");
 }else{
  auto game=inspect(source);
  // Portable cache contains compiled code only. Its profile must match the entire input.
  auto res=FindResourceW(nullptr,MAKEINTRESOURCEW(101),RT_RCDATA);
  require(res,"Native code missing.");
  auto p=LockResource(LoadResource(nullptr,res));
  auto n=SizeofResource(nullptr,res);
  auto file=CreateFileW(dst.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
  require(file!=INVALID_HANDLE_VALUE,"Cannot create output file.");
  DWORD len=0,count=DWORD(game.body.size()-0x922c);
  bool ok=WriteFile(file,p,n,&len,nullptr)&&len==n&&WriteFile(file,game.body.data()+0x922c,count,&len,nullptr)&&len==count;
  CloseHandle(file);
  if(!ok){DeleteFileW(dst.c_str());throw runtime_error("Failed writing native build.");}
 }
}

