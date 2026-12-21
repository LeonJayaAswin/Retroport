#pragma once
namespace slots {
constexpr int count=6,tw=192,th=144;
constexpr size_t bytes=tw*th*sizeof(uint32_t);
Path path(const Path& root,const string& id,int i){
 return root/(id+(i?".slot"+to_string(i):".quick"));
}
int latest(const Path& root,const string& id){
 int index=-1;
 auto newest=fs::file_time_type::min();
 for(int i=0;i<count;i++){
  error_code ec;auto p=path(root,id,i);
  if(!fs::is_regular_file(p,ec))continue;
  auto stamp=fs::last_write_time(p,ec);
  if(!ec&&stamp>newest){newest=stamp;index=i;}
 }
 return index;
}
}
