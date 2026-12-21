#define NOMINMAX
#define RP_EMU
#include <windows.h>
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <thread>
#include <chrono>
#include <map>
#include <vector>
#include <algorithm>
#include <xinput.h>
#include <shlobj.h>
#include "../native/package.hpp"
namespace keysUI {
using U=uint32_t;
U r[32];
#include "controls.hpp"
}
Path source, testDir;
string gameID;
struct Step{int start,end,mask;};
vector<Step> script;
string saveTest,slotTest,videoTest,textureTest;
bool resumeGame=false,loadBrowser=false;
int limitFrames=1800;
string resolveImage(){
 uint64_t kind;
 if(lower(source.extension().string())==".cue"){
  // Never open absolute paths from an imported cue. Resolve single-track
  // data sheets locally, including old drive letters and renamed dumps.
  require(fs::file_size(source)<1048576,"Invalid CUE size");
  ifstream file(source);string line,leaf;int files=0,tracks=0;bool data=false;
  while(getline(file,line)){
   if(line.substr(0,3)=="\xef\xbb\xbf")line.erase(0,3);
   istringstream row(line);string key;row>>key;
   if(lower(key)=="file"){
    files++;string name;
    if(!getline(row,name,'"')||!getline(row,name,'"'))continue;
    leaf=fs::u8path(name).filename().u8string();
   }
   if(lower(key)=="track"){tracks++;string n,mode;row>>n>>mode;data=lower(mode).find("mode")==0;}
  }
  if(files==1&&tracks==1&&data){
   Path bin=source.parent_path()/fs::u8path(leaf);
   if(leaf.empty()||!fs::is_regular_file(bin))bin=Path(source).replace_extension(".bin");
   require(fs::canonical(bin).parent_path()==fs::canonical(source.parent_path()),"Missing local track");
   require(lower(bin.extension().string())==".bin"||lower(bin.extension().string())==".iso"||lower(bin.extension().string())==".img","Invalid local track");
   source=bin;
  }
 }
 if(lower(source.extension().string())==".img"){
  require(fs::is_regular_file(source)&&fs::file_size(source)>=32768,"Missing or incomplete IMG");
 }else inputs(source,kind);
 return source.u8string();
}
#include "disc_icons.hpp"
#include "../native/player.hpp"
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR,int){
 SetProcessDPIAware();
 int n;auto args=CommandLineToArgvW(GetCommandLineW(),&n);
 try{
  require(n>=3,"Choose a game from RetroPort.");
  self=fs::absolute(args[0]);source=fs::absolute(args[1]);gameID=Path(args[2]).string();
  require(!gameID.empty()&&gameID.size()<=64&&gameID.find_first_not_of("0123456789abcdef")==string::npos,"Invalid library ID");
  resumeGame=n>=4&&wstring(args[3])==L"--continue";
  loadBrowser=n>=4&&wstring(args[3])==L"--slots";
  testing=n>=4&&wstring(args[3])==L"--test";
  if(testing){
   if(n>=5)limitFrames=stoi(args[4]);
   testDir=self.parent_path()/"tests"/"compat"/source.extension().string().substr(1);
   if(n>=6){
    ifstream steps{Path(args[5])};Step step;
    if(n>=8&&wstring(args[6])==L"--texture-test"){
     textureTest=Path(args[7]).string();
     require(textureTest=="before"||textureTest=="after","Invalid texture test");
    }
    if(n>=8&&wstring(args[6])==L"--video-test"){
     videoTest=Path(args[7]).string();
     require(videoTest=="switch"||videoTest=="restore"||videoTest=="icons"||videoTest=="pause","Invalid display test");
    }
    if(n>=8&&wstring(args[6])==L"--slot-test"){
     slotTest=Path(args[7]).string();
     require(slotTest=="write"||slotTest=="read","Invalid slot test");
     resumeGame=slotTest=="read";
    }
    if(n>=8&&wstring(args[6])==L"--save-test"){
     saveTest=Path(args[7]).string();
     require(saveTest=="write"||saveTest=="read","Invalid save test");
    }
    while(steps>>step.start>>step.end>>step.mask)script.push_back(step);
    testDir=testDir/"icons";
    if(n>=7&&wstring(args[6])==L"--model")testDir=self.parent_path()/"tests"/"compat"/gameID;
   }
   if(!saveTest.empty())testDir=self.parent_path()/"tests"/"saves"/gameID;
   if(!slotTest.empty())testDir=self.parent_path()/"tests"/"slots"/gameID;
   if(!videoTest.empty())testDir=self.parent_path()/"tests"/"display"/gameID;
   if(!textureTest.empty())testDir=self.parent_path()/"tests"/"texture"/gameID/textureTest;
   fs::create_directories(testDir);
   logFile.open(testDir/(!videoTest.empty()?videoTest+".log":!slotTest.empty()?slotTest+".log":saveTest.empty()?"compat-test.log":saveTest+".log"));
  }
  HANDLE lock=testing?nullptr:CreateMutexW(nullptr,FALSE,(L"Local\\RetroPortDisc-"+Path(gameID).wstring()).c_str());
  require(testing||(lock&&GetLastError()!=ERROR_ALREADY_EXISTS),"This disc is already running.");
  return play({});
 }catch(exception& e){
  if(testing)logFile<<"ERROR "<<e.what()<<endl;
  else MessageBoxA(nullptr,e.what(),"RetroPort",MB_ICONERROR);
  return 1;
 }
}
