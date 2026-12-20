// Native services corresponding to the recovered PSn00bSDK drawing and pad APIs.
U objects=0x80040000;
int created=0;
int paddleY,ballX,ballY;
void host_initGraph(){}
void host_initInput(){}
void host_setBgColor(){}
void host_readPad(){
 r[2]=0x80030000;
 store<uint16_t>(r[2]+2,uint16_t(~current[0]));
}
void host_isConnected(){r[2]=1;}
void primitive(U w,U h){
 U addr=objects+32*created++;
 store<uint16_t>(addr+8,r[4]);store<uint16_t>(addr+10,r[5]);
 store<uint16_t>(addr+12,w);store<uint16_t>(addr+14,h);
 r[2]=addr;
}
void host_createTile(){primitive(r[6],r[7]);}
void host_createTile16(){primitive(16,16);}
void host_createLine(){primitive(1,240);}
void host_sortPrim(){
 U addr=r[4];
 int x=load<int16_t>(addr+8),y=load<int16_t>(addr+10);
 int w=load<uint16_t>(addr+12),h=load<uint16_t>(addr+14);
 if(addr==objects)paddleY=y;
 if(addr==objects+64){ballX=x;ballY=y;}
 draws.push_back({0,x,y,0,0,w,h,0xffffffff});
}
void host_FntPrint(){points[r[5]==0x80013fdc?0:1]=int(r[6]);}
void host_FntFlush(){}
void host_display(){host_present();}

void checkPong(){
 auto key=[](int k){SendMessageW(window,WM_KEYDOWN,k,0);SendMessageW(window,WM_KEYUP,k,0);};
 if(frame==0){
  key(VK_F1);
  XINPUT_GAMEPAD testPad{};
  testPad.bLeftTrigger=255;testPad.bRightTrigger=255;
  if(padButtons(testPad)!=3072)throw runtime_error("Trigger mapping");
  auto padTap=[](U mask){simPad=mask;input();simPad=0;input();};
  padTap(8);padTap(4096);padTap(2048);settings(false);
  if(pads[0]!=2048||padName(pads[0])!="RT"||!xbox)throw runtime_error("Controller capture");
  padTap(8192);
  if(editing)throw runtime_error("Xbox menu close");
  key(VK_F1);
  SendMessageW(window,WM_LBUTTONDOWN,0,MAKELPARAM(overlay.W/2+30,(overlay.H-500)/2+103));
  SendMessageW(window,WM_LBUTTONUP,0,0);
  if(!capture||padColumn)throw runtime_error("Click binding");
  report<<"PASS: mouse selection, controller navigation, LT/RT mapping and saved RT prompt"<<endl;
  SendMessageW(window,WM_LBUTTONDOWN,0,0);SendMessageW(window,WM_LBUTTONUP,0,0);
  key(VK_RIGHT);key(VK_RETURN);simPad=4096;input();simPad=0;input();
  key(VK_ESCAPE);settings(false);
  if(keys[0]!=VK_LBUTTON||pads[0]!=4096)throw runtime_error("Rebind failed");
  SendMessageW(window,WM_LBUTTONDOWN,0,0);
 }
 if(frame==12){
  if(paddleY!=48)throw runtime_error("Mouse movement mismatch: "+to_string(paddleY));
  SendMessageW(window,WM_LBUTTONUP,0,0);
  SendMessageW(window,WM_KEYDOWN,VK_DOWN,0);
 }
 if(frame==24){
  if(paddleY!=72)throw runtime_error("Keyboard movement mismatch");
  SendMessageW(window,WM_KEYUP,VK_DOWN,0);simPad=4096;
 }
 if(frame==50){
  if(paddleY!=20)throw runtime_error("Xbox movement mismatch");
  simPad=0;
 }
 if(frame==65)press(VK_DOWN);
 if(frame==140)down[VK_DOWN]=false;
 if(frame==6||frame==40||frame==599)snapshot();
 if(frame%60==0||frame==599)report<<frame<<" paddle="<<paddleY<<" ball="<<ballX<<","<<ballY<<" score="<<points[0]<<":"<<points[1]<<endl;
 if(frame==599){
  if(points[1]<=0||created!=4||paddleY!=144)throw runtime_error("Expected a point for the CPU");
  report<<"PASS: original paddle, AI opponent, scoring, keyboard, mouse and simulated Xbox"<<endl;
  throw Done{};
 }
}
