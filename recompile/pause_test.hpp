// Drive the real message handler across successive paused event-loop iterations.
using namespace videoMode;
static int stage=0;
static uint64_t frozen=0,audioAtPause=0;
auto key=[&](int k){SendMessageW(window,WM_KEYDOWN,k,0);};
 auto click=[&](int i){
  SendMessageW(window,WM_LBUTTONDOWN,0,MAKELPARAM(videoMode::left+keysUI::overlay.W/2,videoMode::top+pauseUI::firstY()+48*i+15));
 };
auto slotClick=[&](int i){
 auto r=playerSave::bounds(i);
 SendMessageW(window,WM_LBUTTONDOWN,0,MAKELPARAM(videoMode::left+r.left+32,videoMode::top+r.top+32));
};
if(frame==0)command(Original);
// Keep the last 300 frames for pause and restore checks after the input script reaches play.
const int checkpoint=limitFrames-301;
if(frame==checkpoint-1){
 command(Fullscreen);command(Enhanced);
}
if(frame==checkpoint){
 if(stage==0){
  frozen=ramHash();audioAtPause=audioFrames;
  require(mode==Fullscreen&&!GetMenu(window),"Fullscreen setup failed");
  key(VK_ESCAPE);
  SendMessageW(window,WM_KEYDOWN,VK_ESCAPE,1<<30);
  require(paused&&!quit,"Escape failed");
 }else{
  require(paused&&ramHash()==frozen&&audioFrames==audioAtPause,"Simulation advanced while paused");
  switch(stage){
   case 1:key(VK_DOWN);key(VK_DOWN);key(VK_DOWN);key(VK_RIGHT);break;
   case 2:require(mode==Windowed&&GetMenu(window),"Windowed failed");key(VK_RIGHT);break;
   case 3:require(mode==Borderless&&!GetMenu(window),"Borderless failed");key(VK_RIGHT);break;
   case 4:require(mode==Fullscreen&&!GetMenu(window),"Fullscreen failed");key(VK_DOWN);key(VK_RIGHT);break;
   case 5:require(quality==Learned,"AI textures failed");key(VK_DOWN);key(VK_RETURN);key(VK_RETURN);key(VK_DOWN);key(VK_RETURN);break;
   case 6:require(pauseUI::warning&&!quit&&pauseUI::row==0,"Unsafe quit");key(VK_ESCAPE);break;
   case 7:require(!pauseUI::warning&&paused&&!quit,"Cancel failed");key(VK_DOWN);key(VK_RETURN);break;
   case 8:require(playerSave::browser&&playerSave::saving,"Save browser failed");key(VK_ESCAPE);break;
   case 9:require(!playerSave::browser&&paused,"Back failed");click(1);break;
   case 10:slotClick(1);break;
   case 11:require(pauseHashes[1]==frozen,"First save failed");key(VK_ESCAPE);
    require(!paused,"Resume failed");logFile<<"PASS frozen RAM and audio, display modes, AI, cancel and resume"<<endl;break;
   default:throw runtime_error("Pause test stalled");
  }
 }
 stage++;
}
if(frame==checkpoint+120||frame==checkpoint+200||frame==checkpoint+250){
 require(mode==Fullscreen&&!GetMenu(window),"Lost fullscreen");
 if(!paused){
  key(VK_ESCAPE);click(frame==checkpoint+120?1:2);
 }else{
  require(playerSave::browser||(frame==checkpoint+120&&stage==13),"Missing slot picker");
  if(frame==checkpoint+120&&stage==12){
   slotClick(2);
  }else if(frame==checkpoint+120){
   require(pauseHashes[2]&&pauseHashes[2]!=pauseHashes[1],"Second save failed");
   key(VK_ESCAPE);
  }else{
   auto& a=playerSave::tiles[1];auto& b=playerSave::tiles[2];
   require(a.thumb==expectedPreview[1]&&b.thumb==expectedPreview[2]&&!a.thumb.empty()&&!b.thumb.empty()&&!a.date.empty()&&!b.date.empty(),"Bad thumbnails");
   require(a.thumb!=b.thumb,"Identical previews. Check the input script and gameplay checkpoint.");
   logFile<<"PASS both previews match captured frames, distinct="<<(a.thumb!=b.thumb)<<endl;
   if(frame==checkpoint+200)slotClick(1);
   else{
    for(int j=0;j<6&&playerSave::selected!=2;j++)key(VK_RIGHT);
    key(VK_RETURN);
   }
  }
  stage++;
 }
}
if(frame==limitFrames-1){
 require(stage==16&&audioFrames>audioAtPause&&ramHash()!=frozen,"Game did not resume");
 key(VK_ESCAPE);
 click(6);require(pauseUI::warning&&!quit,"Mouse warning failed");
 click(0);require(!pauseUI::warning&&paused&&!quit,"Mouse cancel failed");
 click(6);click(1);require(quit,"Confirmed quit failed");
 logFile<<"PASS resumed 300 frames and confirmed mouse quit"<<endl;
}

