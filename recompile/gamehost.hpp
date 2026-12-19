// Windows replacements for Tetrade's PSn00bSDK engine calls.
using U=uint32_t;
using I=int32_t;
U r[32],lo,hi;
int64_t product;
constexpr U dataStart=0x1922c,dataLen=634880-0x922c;
uint8_t arena[2097152];
uint8_t* ptr(U addr,U size=1){
 U i=addr&0x7fffffff;
 if(i>=sizeof arena||size>sizeof arena-i)throw runtime_error("Out of range game data "+to_string(addr));
 return arena+i;
}
template<class T>T load(U addr){T v;memcpy(&v,ptr(addr,sizeof(T)),sizeof(T));return v;}
template<class T>void store(U addr,T v){memcpy(ptr(addr,sizeof(T)),&v,sizeof(T));}
void divide(U a,U b,bool sign){
 if(!b)throw runtime_error("Invalid division");
 if(sign){lo=int64_t(I(a))/I(b);hi=int64_t(I(a))%I(b);}
 else{lo=a/b;hi=a%b;}
}
U rng=1,heap=0x800e0000;
void host_seed(){rng=r[4];}
void host_random_value(){rng=rng*1103515245u+12345u;r[2]=(rng>>16)&32767;}
void host_allocate(){r[2]=heap;heap+=(r[4]+7)&~7u;if(heap>0x80180000)throw runtime_error("Heap exhausted");}
void host_timer(){store<U>(r[4],0);}
U arg(int n){return load<U>(r[29]+4*n);}
struct Texture{int w,h;vector<U> pixels;};
map<U,Texture> images;
map<U,U> textures;
struct Font{U img;int size;string chars;};
map<U,Font> fonts;
struct Draw{U img;int x,y,sx,sy,w,h;U color;};
vector<Draw> draws;
U canvas[240][320];
int topScore=0,scoreCalls=0;
void host_texture(){
 U p=r[4];textures[r[5]]=p;
 U mode=load<U>(p+4)&3,clut=p+20,q=p+8+load<U>(p+8);
 if(load<U>(p)!=16||mode>1)throw runtime_error("Invalid indexed TIM");
 auto& t=images[p];t.w=load<uint16_t>(q+8)*(4>>mode);t.h=load<uint16_t>(q+10);
 t.pixels.resize(t.w*t.h);
 for(int i=0;i<t.w*t.h;i++){
  int idx=mode?*ptr(q+12+i):(*ptr(q+12+i/2)>>(4*(i&1)))&15;
  U c=load<uint16_t>(clut+idx*2);
  t.pixels[i]=c?0xff000000|((c&31)<<19)|((c&992)<<6)|((c&31744)>>7):0;
 }
}
void sprite(U p,U img,int x,int y,int w,int h){
 store<U>(p,img);store<U>(p+4,x|(y<<8)|(w<<16)|(U(h)<<24));
 store<U>(p+8,0);store<U>(p+12,0);
}
void host_sprite(){
 U img=textures.at(r[5]);auto& t=images.at(img);sprite(r[4],img,0,0,t.w,t.h);
}
void host_sheet(){
 U img=textures.at(arg(5)),cols=arg(4);
 for(U i=0;i<r[7];i++)sprite(r[4]+32*i,img,i%cols*r[5],i/cols*r[6],r[5],r[6]);
}
void host_draw(){
 U p=r[4];
 draws.push_back({load<U>(p),load<I>(p+8),load<I>(p+12),*ptr(p+4),*ptr(p+5),*ptr(p+6),*ptr(p+7),0});
}
void host_rectangle(){
 U c=r[4];
 draws.push_back({0,I(r[5]),I(r[6]),0,0,I(r[7]),I(arg(4)),0xff000000u|((c&255)<<16)|(c&65280)|((c>>16)&255)});
}
void host_font(){fonts[r[4]]={textures.at(r[6]),I(r[7]),string((char*)ptr(r[5]),arg(5))};}
void letters(Font f,int x,int y,string text){
 int n=f.size,cols=images.at(f.img).w/n;
 for(char c:text){
  auto idx=f.chars.find(c);
  if(idx!=string::npos)draws.push_back({f.img,x,y,int(idx%cols)*n,int(idx/cols)*n,n,n,0});
  x+=n;
 }
}
struct Prompt{int x,y,player,action=0;};
vector<Prompt> prompts;
void host_text(){
 string s=(char*)ptr(r[7]);int x=r[5],y=r[6];auto f=fonts.at(r[4]);
 if(s=="%6d"||s=="%2d"){
  int val=arg(4);
  if(s=="%6d"&&scoreCalls++==0)topScore=val;
  char buf[32];snprintf(buf,sizeof buf,s=="%6d"?"%6d":"%2d",val);s=buf;
 }else if(s=="Random Generator: %3s ")s="Random Generator: "+string((char*)ptr(arg(4)));
#ifdef RP_PROFILE
 else if(int act=actionFor(r[7]);act>=0){
  if(f.size==16)prompts.push_back({x<160?80:240,y,x<160?0:1,act});
  else prompts.push_back({x+int(s.size())*4,y+4,0,act});
  return;
 }
 else if(s=="PRESS")return;
#else
 else if(s=="Press Start"){prompts.push_back({160,y+4,0});return;}
 else if(s=="PRESS")return;
 else if(s=="START"){prompts.push_back({x<160?80:240,y,x<160?0:1});return;}
#endif
 letters(f,x,y,s);r[2]=0;
}
void compose(){
 memset(canvas,0,sizeof canvas);
 for(auto i=draws.rbegin();i!=draws.rend();++i){
  auto& d=*i;Texture* t=d.img?&images.at(d.img):nullptr;
  for(int y=0;y<d.h;y++)for(int x=0;x<d.w;x++){
   if(U(d.x+x)>=320||U(d.y+y)>=240)continue;
   U c=d.color;
   if(t){
    if(d.sx+x>=t->w||d.sy+y>=t->h)continue;
    c=t->pixels[(d.sy+y)*t->w+d.sx+x];
   }
   if(c)canvas[d.y+y][d.x+x]=c;
  }
 }
 draws.clear();scoreCalls=0;
}
struct Clip{vector<short> pcm;int rate;};
map<U,Clip> clips;
struct Voice{U id;double cursor;double speed;};
vector<Voice> voices;
int peak=0;
void host_load_sound(){
 U id=r[4],p=r[5];auto& c=clips[id];U bytes=_byteswap_ulong(load<U>(p+12));
 c.rate=_byteswap_ulong(load<U>(p+16));store<U>(id+8,c.rate);
 static int table[][2]={{0,0},{60,0},{115,-52},{98,-55},{122,-60}};
 int a=0,b=0;
 for(U i=0;i+16<=bytes;i+=16){
  auto q=ptr(p+48+i,16);int filter=q[0]>>4,shift=q[0]&15;if(filter>4)break;
  for(int j=0;j<28;j++){
   int v=(q[2+j/2]>>(4*(j%2)))&15;if(v>=8)v-=16;
   int s=(v*4096>>shift)+((a*table[filter][0]+b*table[filter][1]+32)>>6);
   b=a;a=clamp(s,-32768,32767);c.pcm.push_back(short(a));
  }
 }
 if(c.pcm.empty())throw runtime_error("Empty VAG");
}
constexpr U music=0x800aaba0+0x458;
void host_stop_sound(){voices.erase(remove_if(voices.begin(),voices.end(),[](auto v){return v.id==music;}),voices.end());}
void host_pitch(){for(auto& v:voices)if(v.id==music)v.speed=double(r[5])/44100;}
void host_play_sound(){
 U id=r[4];if(id==music)host_stop_sound();
 voices.push_back({id,0,clips.at(id).rate/44100.0});r[2]=0;
}
struct Audio{
 HWAVEOUT h{};WAVEHDR headers[8]{};short samples[8][735]{};int slot=0;
 void init(){
  WAVEFORMATEX w{WAVE_FORMAT_PCM,1,44100,88200,2,16,0};
  if(waveOutOpen(&h,WAVE_MAPPER,&w,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)h=nullptr;
 }
 void mix(){
  auto& header=headers[slot];if(header.dwFlags&WHDR_INQUEUE)return;
  if(h&&(header.dwFlags&WHDR_PREPARED))waveOutUnprepareHeader(h,&header,sizeof header);
  for(auto& sample:samples[slot]){
   int sum=0;
   for(auto& v:voices){
    auto& pcm=clips.at(v.id).pcm;
    if(v.cursor>=pcm.size()&&v.id==music)v.cursor=0;
    if(v.cursor<pcm.size()){
     int volume=load<I>(v.id+12);if(volume>16383)volume=16383;
     sum+=pcm[size_t(v.cursor)]*volume/20000;v.cursor+=v.speed;
    }
   }
   sample=short(clamp(sum,-32768,32767));peak=max(peak,abs(int(sample)));
  }
  voices.erase(remove_if(voices.begin(),voices.end(),[](auto v){return v.id!=music&&v.cursor>=clips.at(v.id).pcm.size();}),voices.end());
  if(!h)return;
  header={};header.lpData=(char*)samples[slot];header.dwBufferLength=1470;
  waveOutPrepareHeader(h,&header,sizeof header);waveOutWrite(h,&header,sizeof header);slot=(slot+1)%8;
 }
 ~Audio(){if(h){waveOutReset(h);for(auto& b:headers)waveOutUnprepareHeader(h,&b,sizeof b);waveOutClose(h);}}
} audio;
