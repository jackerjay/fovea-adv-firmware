#pragma once
#include "Motion.hpp"
#include "DisplayPower.hpp"
// Identical drawing code is compiled for ESP32-S3 and the in-browser preview.
// The host provides primitives. Font 0 is 6x8 ASCII, 1 is 16px CJK, 2 is 2x ASCII.
namespace dot {
inline bool uiEnglish=false;
inline const char *ui(const char *zh,const char *en){return uiEnglish?en:zh;}
enum Page { Home, Live, Finishing, Settings, LinkInfo, Bind, Pair, Notice, SystemMenu, LanguageMenu };
enum Text { Primary, Secondary, Footer, Elapsed, Battery, Extra, Identity, Hint, Voice, KeyDetail, MicMode };
enum MenuItem { VoiceItem, LinkItem, LanguageItem, TypingItem, WaveItem, ItemCount, WifiItem, DisplayItem };
enum WaveStyle { Flow, Pulse, ThinBars, WaveCount };
inline const char *waveName(int style){
  return style==Pulse?ui("脉冲","Pulse"):style==ThinBars?ui("细柱","Thin bars"):ui("流线","Flow");
}
inline const char *powerName(int mode){
  return mode==power::AlwaysOn?ui("常亮","Always on"):mode==power::Saver?ui("省电","Saver"):ui("均衡","Balanced");
}
struct SystemSettings {
  power::Menu display;
  int item=VoiceItem;
  int wave=Flow,draftWave=-1;
  bool wireless=false,drive=false;
  int displayItem()const{return int(ItemCount)+int(wireless)+int(drive);}
  int count()const{return displayItem()+1;}
  bool draftEnglish=false,saveFailed=false;
};
inline SystemSettings menu;
extern "C" {
  void box(int x,int y,int w,int h,int rgb);
  void segment(int x,int y,int x2,int y2,int rgb);
  void label(int x,int y,int font,int rgb,const char* s);
  void field(int x,int y,int font,int rgb,int id);
  int activeKey(int i);
  int amplitude(int i);
}
inline void cat(int x,int y,int tick,bool rec,bool online,int ink,int accent) {
  // 20 x 16, 4px tiles. Eyes follow the local capture state.
  static const char* const art[]={
    "   ##          ##   ",
    "   #o#        #o#   ",
    "   #oo########oo#   ",
    "   #oooooooooooo#   ",
    "  #oooooOooOooooo#  ",
    "  #ooo########ooo#  ",
    " #oo##        ##oo# ",
    " #oo#          #oo# ",
    " #oo#          #oo# ",
    " #oo#          #oo# ",
    " #oo#          #oo# ",
    "  #oo##########oo#  ",
    "   #oooooooooooo#   ",
    "    ###oooooo###    ",
    "     #oo####oo#     ",
    "     ###    ###     "};
  y-=(tick%32)<15?0:2;
  for(int j=0;j<16;j++)for(int i=0;i<20;i++) {
    char c=art[j][i];if(c==' ')continue;
    box(x+i*4,y+j*4,4,4,c=='#'?ink:c=='O'?0xffd195:accent);
  }
  int blink=(!online||tick%47>44)?1:0;
  for(int i=0;i<2;i++) {
    box(x+26+22*i,y+30+4*blink,6,blink?3:11,ink);
    box(x+21+32*i,y+37,6,3,0xe99080);
    if(rec){box(x+1+i*70,y+26,8,14,0xff5550);box(x+3+i*70,y+29,4,7,ink);}
  }
  if(rec)box(x+37,y+36,6,6,ink);
  else {box(x+36,y+37,8,2,ink);box(x+38,y+39,4,2,ink);}
  if(online) {
    int sy=y+((tick/9)%2?3:7);
    box(x+79,sy,2,10,accent);box(x+75,sy+4,10,2,accent);
    box(x-2,y+17,4,4,ink);
  }
}
inline void chart(int x,int y,int w,int h,int accent) {
  for(int i=0;i<30;i++){
    int a=amplitude(i)*h/100; if(a<2)a=2;if(a>h)a=h;
    box(x+i*w/30,y+(h-a)/2,w/30-1,a,accent);
  }
}
inline void matrix(int y,int ink,int accent,int fg) {
  for(int i=0;i<56;i++){
    int x=10+(i%14)*16, v=y+(i/14)*12;
    bool down=activeKey(i);
    box(x,v,13,9,down?fg:(i==28 || i==55 || i==41?accent:ink));
    if(down)box(x+3,v+3,7,3,ink);
  }
}
// Rounded focus band and 11-pixel glyphs, all aligned to the LCD grid.
inline void band(int x,int y,int w,int h,int color){
  box(x+3,y,w-6,h,color);
  box(x+1,y+1,2,h-2,color);box(x+w-3,y+1,2,h-2,color);
  box(x,y+3,1,h-6,color);box(x+w-1,y+3,1,h-6,color);
}
// Shared four-row layout. The cursor and viewport move independently.
struct MenuList {
  int cursor,scroll;
  MenuList(int selected,int count,int accent) {
    const int first=selected>3?selected-3:0;
    cursor=motion.focus((selected-first)*22,first*22);
    scroll=motion.list.at(motion.ms);
    band(4,23+cursor,229,20,accent);
    if(count>4){
      box(236,24,2,86,0x777777);
      box(236,24+((scroll+cursor)*68+11*(count-1))/(22*(count-1)),2,18,accent);
    }
  }
  int y(int i) const{return 25+i*22-scroll;}
  bool visible(int i) const{return y(i)>=21&&y(i)<=97;}
  bool active(int i) const{return y(i)-25-cursor<11&&25+cursor-y(i)<11;}
};
inline void arrowHead(int x,int y,int ink){
  for(int i=0;i<5;i++){box(x+i,y-4+i,2,2,ink);box(x+i,y+4-i,2,2,ink);}
}
inline void optionIcon(int item,int x,int y,int c){
  auto line=[&](int a,int b,int u,int v){segment(x+a,y+b,x+u,y+v,c);};
  auto rect=[&](int a,int b,int w,int h){box(x+a,y+b,w,h,c);};
  if(item==VoiceItem){
    rect(4,0,4,6);rect(2,4,1,3);rect(9,4,1,3);rect(3,7,6,1);
    rect(5,8,2,2);rect(3,10,6,1);
  }else if(item==LinkItem){
    line(3,7,8,2);line(5,3,8,0);rect(8,0,3,1);rect(10,0,1,4);line(10,3,7,6);
    line(4,4,1,7);rect(1,7,1,4);rect(1,10,3,1);line(3,10,6,7);
  }else if(item==LanguageItem){
    line(1,10,5,0);line(6,0,10,10);rect(3,6,6,1);rect(4,0,3,2);
  }else if(item==TypingItem){
    rect(0,1,12,1);rect(0,9,12,1);rect(0,2,1,7);rect(11,2,1,7);
    for(int i=2;i<=8;i+=3)rect(i,4,2,1);
    rect(3,7,6,1);
  }else if(item==WaveItem){
    for(int i=0;i<5;i++){
      const int h=i==2?5:i%2?3:1;
      rect(1+i*2,5-h,1,h*2+1);
    }
  }else if(item==DisplayItem){
    rect(0,1,12,1);rect(0,8,12,1);rect(0,1,1,8);rect(11,1,1,8);
    rect(5,8,2,3);rect(3,10,6,1);
  }else if(item==ItemCount){
    rect(5,0,2,7);line(2,4,5,7);line(9,4,6,7);rect(1,9,10,2);
  }else{
    rect(3,1,6,1);line(2,2,0,4);line(9,2,11,4);
    rect(4,5,4,1);line(3,6,2,7);line(8,6,9,7);rect(5,9,2,2);
  }
}
inline void menuRows(bool choosing,bool usb,bool keyboard,int ink,int muted,int accent,int selectedInk,int mark){
  if(!menu.drive)motion.fresh=true;
  if(choosing){
    label(10,25,1,ink,"语言 / Language");
    const int cursor=motion.focus(menu.draftEnglish?76:48);
    band(6,cursor-4,228,24,accent);
    for(int i=0;i<2;i++){
      int y=48+i*28;
      bool covered=cursor-y<12&&y-cursor<12;
      label(14,y,1,covered?selectedInk:ink,i?"English":"简体中文");
      if(i==uiEnglish){
        int c=covered?selectedInk:mark;
        segment(213,y+8,216,y+11,c);segment(216,y+11,223,y+4,c);
      }
    }
    return;
  }
  const char *names[]={ui("语音激活键","Voice shortcut"),ui("连接详情","Connection info"),
                       ui("语言","Language"),ui("切回打字","Type"),ui("语音波形","Waveform"),
                       ui("固件更新","Firmware"),"Wi-Fi",ui("显示与省电","Display")};
  const int count=menu.count(),height=22;
  const int first=menu.item>3?menu.item-3:0;
  const int cursor=motion.focus((menu.item-first)*height,first*height);
  const int scroll=motion.list.at(motion.ms);
  const int left=menu.drive?4:6;
  band(left,23+cursor,234-left,20,accent);
  for(int i=0;i<count;++i){
    int y=25+i*height-scroll;
    if(y<18||y>99)continue;
    bool covered=y-25-cursor<11&&25+cursor-y<11;
    const int color=covered?selectedInk:muted;
    const int item=i==menu.displayItem()?int(DisplayItem):i;
    int x=menu.drive?29:13;
    if(menu.drive)optionIcon(item,10,y+2,color);
    label(x,y,1,covered?selectedInk:ink,names[item]);
    int right=menu.drive?150:146;
    if(i==VoiceItem)field(right,y,1,color,MicMode);
    if(i==LinkItem)label(right,y,1,color,keyboard?(usb?"USB":"BLE"):ui("离线","Offline"));
    if(i==LanguageItem)label(right,y,1,color,ui("简体中文","English"));
    if(i==WaveItem)label(right,y,1,color,waveName(menu.wave));
    if(item==ItemCount)label(right,y,1,color,"Wi-Fi");
    if(item==WifiItem)label(right,y,1,color,"2.4 GHz");
    if(item==DisplayItem)label(right,y,1,color,powerName(menu.display.saved.mode));
    if(i==TypingItem)label(right,y,1,color,"Fn + Enter");
  }
  if(menu.drive){
    box(236,24,2,86,muted);
    box(236,24+(scroll+cursor)*68/((count-1)*height),2,18,accent);
  }
}
inline void detailFields(int page,int ink,int muted,int accent){
  field(10,29,0,accent,Extra);
  field(10,46,page==Pair || page==Bind?2:page==Settings?0:1,ink,Primary);
  field(10,70,1,muted,Secondary);
  field(10,91,0,accent,KeyDetail);
}
extern "C" void drawFace(int theme,int page,int tick,int usb,int keyboard,int bridge,int battery,int peak) {
  int bg=theme==0?0x111521:theme==1?0xf7eed9:0x071915;
  int ink=theme==0?0xfff4df:theme==1?0x191d23:0xc6ffe3;
  int muted=theme==0?0xb1bcce:theme==1?0x575747:0x89c6ae;
  int border=theme==0?0x343b4e:theme==1?0xabac95:0x245344;
  int accent=theme==0?0xff9445:theme==1?0xc0421b:0x37ebad;
  int rec=theme==1?0xb42b18:0xff7361;
  bool recording=page==Live;
  bool online=keyboard||bridge;
  box(0,0,240,135,bg);
  // The short host label is shown only for a live, verified bridge.
  box(10,9,6,6,keyboard?accent:muted);label(21,9,0,ink,usb?"USB":keyboard?"BLE":"OFF");
  field(48,9,0,bridge?ink:muted,Identity);
  box(118,5,37,15,recording?rec:bridge?accent:border);
  label(128,9,0,recording||bridge?bg:muted,recording?"REC":"MIC");
  field(166,9,0,ink,Battery);box(199,7,27,11,ink);box(226,10,3,5,ink);box(201,9,23,7,bg);
  if(battery>0)box(202,10,21*battery/100,5,(battery<15?rec:accent));
  if(page==SystemMenu || page==LanguageMenu){
    const bool choosing=page==LanguageMenu;
    menuRows(choosing,usb,keyboard,ink,muted,accent,bg,accent);
    box(10,111,220,1,border);
    label(8,115,1,choosing&&menu.saveFailed?rec:accent,choosing?
      (menu.saveFailed?ui("保存失败","Save failed"):ui("语言","Language")):ui("系统设置","Settings"));
    label(111,115,1,ink,choosing?ui("↑↓选 Enter存","↑↓ Enter save"):ui("↑↓选择 Enter开","↑↓ Enter open"));
    return;
  }else if(page==Home) {
    if(theme==0) {
      cat(11,34,tick,false,online,ink,accent);
      label(112,36,0,accent,bridge?"MIC  /  READY":keyboard?"HID  /  ONLY":"DOT  /  LINK");
      label(111,53,1,ink,keyboard?ui("键盘就绪","Keyboard ready"):ui("键盘离线","Keys offline"));
      field(111,77,1,muted,Voice);
    } else if(theme==1) {
      box(9,25,222,2,ink);
      label(11,35,2,ink,"DOT");label(11,57,0,accent,bridge?"MIC ON":"MIC OFF");
      label(10,81,1,ink,keyboard?ui("键盘","Keyboard"):ui("离线","Offline"));
      // Arced scale. Deflection at rest shows the battery percentage.
      for(int i=0;i<=24;i++){
        int d=i-12, x=87+5*i, y=37+d*d/8;
        int length=i%4==0?10:5;segment(x,y,x-d*length/21,y+length,i>=20?accent:ink);
      }
      int d=(battery<0?0:battery)*24/100-12;
      segment(147,94,147+5*d,39+d*d/8,accent);
      segment(148,94,148+5*d,39+d*d/8,accent);box(141,91,14,6,ink);
      label(81,83,0,muted,"0");label(198,83,0,muted,"100");label(110,62,0,muted,"BAT %");
    } else {
      label(10,30,2,ink,keyboard?"KEYS":"LINK");label(155,36,0,accent,bridge?"PTT / READY":"PTT / OFF");
      matrix(55,border,accent,ink);
    }
    field(10,111,1,ink,Hint);
  } else if(recording || page==Finishing) {
    int color=recording?rec:accent;
    if(theme==0)cat(11,34,tick,recording,true,ink,color);
    int x=theme==0?108:10;
    box(x,32,6,6,color);
    label(x+11,31,0,color,page==Finishing?"DRAIN":"ON AIR");
    field(x,49,2,ink,Elapsed);
    if(theme==0)chart(x,72,120,24,color);
    else if(theme==1){
      for(int i=0;i<22;i++)box(10+10*i,81,8,16,i*100/22<peak?(i>17?rec:ink):border);
      label(121,51,1,ink,ui("输入电平","Input level"));
    }else chart(10,73,220,26,accent);
    label(10,111,1,ink,page==Finishing?ui("等待尾音播放完成","Finishing audio"):ui("松开结束      Esc 取消","Release to end   Esc cancel"));
  } else {
    detailFields(page,ink,muted,accent);
    field(10,111,1,ink,Footer);
  }
  box(10,104,220,1,border);
}
}
