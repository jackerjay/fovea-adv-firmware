// Render using the production desktop, RGB332 and 16px device font fixtures.
// Passing a second argument also records the example's raw, unscaled frames.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include "Desktop.hpp"
using namespace dot;
static uint8_t lcd[135][240];
struct Glyph { int8_t w,x,advance; uint16_t bits[16]; };
static Glyph glyphs[65536];
static size_t maxBytes=0;
static int color(int c){return ((c>>16)&224)|((c>>11)&28)|((c>>6)&3);}
namespace dot {
extern "C" void box(int x,int y,int w,int h,int c){
  if(w<=0||h<=0)return;
  assert(y>=0&&y+h<=135&&x>=0&&x+w<=240);
  for(int i=y;i<y+h;++i)memset(lcd[i]+x,color(c),w);
}
extern "C" void segment(int x,int y,int x2,int y2,int c){
  int dx=x2-x,dy=y2-y,len=std::max(abs(dx),abs(dy));
  if(!len){box(x,y,1,1,c);return;}
  for(int i=0;i<=len;i++)box(x+i*dx/len,y+i*dy/len,1,1,c);
}
static int drawText(int x,int y,int c,const char *s,bool paint){
  const auto *p=reinterpret_cast<const uint8_t*>(s);
  while(*p){
    int u=*p++;
    if(u>=0xe0){u=((u&15)<<12)|((p[0]&63)<<6)|(p[1]&63);p+=2;}
    else if(u>=0xc0){u=((u&31)<<6)|(*p++&63);}
    auto &g=glyphs[u];int width=g.advance?g.advance:8;
    if(paint)for(int r=0;r<16;r++)for(int j=0;j<width;++j)
      if((g.bits[r]>>j)&1 && x+j<232)box(x+j,y+r,1,1,c);
    x+=width;
  }
  return x;
}
extern "C" void label(int x,int y,int,int c,const char *s){drawText(x,y,c,s,true);}
extern "C" void field(int x,int y,int,int c,int id){if(id==MicMode)label(x,y,1,c,"Typeless");}
extern "C" int activeKey(int){return 0;}
extern "C" int amplitude(int){return 0;}
void alignRight(int x,int y,int c,const char *s){label(x-drawText(0,y,c,s,false),y,1,c,s);}
}
static uint32_t draw(int pet,int page,unsigned t,int state,const wave::Frame &voice={}){
  Config cfg;desktop.pet=pet;
  desktop.push({1,uint8_t(state),"Codex"},1);
  motion.begin(t,page,pet,state);
  drawDesktop(page,pet,t/110,true,true,true,88,0,cfg,"12:08",voice);
  static Mirror mirror;
  auto *pixels=reinterpret_cast<const uint8_t*>(lcd);
  size_t bytes=packLCD(pixels,mirror.encoded,sizeof(lcd));
  assert(bytes>0&&bytes<=lcdBound);
  maxBytes=std::max(maxBytes,bytes);
  return frameHash(pixels,sizeof(lcd));
}
static void voiceCheck(int pet){
  const auto &theme=companionThemes[pet];
  const int primary=color(theme.light?theme.ink:theme.accent);
  const int secondary=color(theme.light?theme.accent:theme.key);
  uint32_t previous=0;
  for(int style=0;style<WaveCount;style++){
    menu.wave=style;
    auto quiet=draw(pet,Live,1700,0,{1700,0,0,true});
    for(int x=96;x<226;x++)for(int y=52;y<108;y++){
      if(abs(y-79)>2)assert(lcd[y][x]==color(theme.bg));
    }
    auto loud=draw(pet,Live,1700,0,{1700,0,255,true});
    assert(loud!=quiet && loud!=previous);previous=loud;
    int foreground=0,contrast=0,extent=0;
    for(int x=96;x<226;x++)for(int y=52;y<108;y++){
      if(lcd[y][x]==color(theme.bg))continue;
      assert(lcd[y][x]==primary || lcd[y][x]==secondary);
      if(style==ThinBars)assert((x-96)%4==0);
      foreground+=lcd[y][x]==primary;
      contrast+=lcd[y][x]==secondary;
      extent=std::max(extent,abs(y-79));
    }
    assert(foreground>60 && extent>=10 && extent<=27);
    if(style==Flow && primary!=secondary)assert(contrast>30);
    assert(loud!=draw(pet,Live,1810,0,{1810,0,255,true}));
    draw(pet,Finishing,1980,0,{1700,wave::tailMs,255,false});
    for(int x=96;x<226;x++)for(int y=52;y<108;y++)
      if(y!=79)assert(lcd[y][x]==color(theme.bg));
    menu.draftWave=style;motion.fresh=true;
    draw(pet,SystemMenu,2100,0);
    assert(lcd[52+style*22][85]==color(theme.accent));
  }
  menu.draftWave=-1;menu.wave=Flow;motion.fresh=true;
}
int main(int argc,char **argv){
  assert(argc==2||argc==3);
  auto f=fopen(argv[1],"rb");assert(f);
  uint16_t u;
  while(fread(&u,2,1,f)==1){
    assert(fread(&glyphs[u],1,3,f)==3);assert(fread(glyphs[u].bits,2,16,f)==16);
  }
  fclose(f);
  menu.drive=menu.wireless=true;
  for(int pet=0;pet<13;++pet)for(bool en:{false,true}){
    uiEnglish=en;
    for(int state=0;state<6;state++){
      draw(pet,Home,100,state);
      auto idle=draw(pet,Home,2600,state);
      assert(idle!=draw(pet,Home,state==1?2800:3370,state));
    }
    for(int i=0;i<menu.count();++i){
      menu.item=i;
      for(unsigned dt=0;dt<=200;dt+=20)draw(pet,SystemMenu,4000+i*300+dt,1);
      int y=23+std::min(i,3)*22;
      assert(lcd[y+6][6]==color(companionThemes[pet].accent));
    }
    menu.draftEnglish=false;draw(pet,LanguageMenu,6000,1);
    menu.draftEnglish=true;draw(pet,LanguageMenu,6040,1);
    draw(pet,LanguageMenu,6080,1);
    int mid=motion.cursor.at(6080);assert(mid>48&&mid<76);
    menu.draftEnglish=false;draw(pet,LanguageMenu,6080,1);
    assert(motion.cursor.at(6080)==mid&&motion.cursor.at(6240)==48);
    voiceCheck(pet);
    for(auto view:{power::Menu::Display,power::Menu::Timeout}){
      menu.display.view=view;
      for(int i=0;i<4;++i){
        menu.display.row=i;motion.fresh=true;
        draw(pet,SystemMenu,7100+i*200,0);
        assert(lcd[30+i*22][6]==color(companionThemes[pet].accent));
      }
    }
    menu.display={};motion.fresh=true;
    drawReconnecting(pet);
    assert(lcd[0][0]==color(companionThemes[pet].bg));
  }
  motion={};
  motion.begin(10,Agents,12,1);
  motion.begin(50,NewsDetail,12,1,0,1);
  memset(lcd,0,sizeof(lcd));lcd[40][21]=lcd[20][21]=lcd[113][21]=7;
  motion.present(&lcd[0][0]);
  assert(lcd[40][33]==7&&lcd[20][21]==7&&lcd[113][21]==7);
  motion.begin(90,NewsDetail,12,1,1,2);assert(motion.inset()==12&&motion.fresh);
  motion.begin(130,NewsDetail,12,1,0,1);assert(motion.sign==-1);
  motion.begin(290,NewsDetail,12,1,0,1);assert(motion.inset()==0);
  motion.begin(310,KeyPick,12,1);
  motion.keyColumn(16);motion.focus(16);
  motion.begin(350,KeyPick,12,1);motion.keyColumn(32);
  motion.begin(390,KeyPick,12,1);
  const int mid=motion.keyColumn(32);assert(mid>16&&mid<32);
  assert(motion.keyColumn(16)==mid);
  puts("PASS nested motion direction, stable status/footer and grid reversal");
  wave::Meter meter{0xfffffff0,0};
  meter.sample(30,100);assert(meter.level>100 && meter.level<=255);
  auto level=meter.level;meter.sample(72,0);assert(meter.level>0 && meter.level<level);
  for(int i=1;i<=50;i++)meter.sample(72+42*i,0);
  assert(!meter.level);
  puts("PASS 3 waveform styles, 13 palettes, quiet baseline, audio response, tail and timer wrap");
  Slide wrap;
  wrap.snap(0,0xfffffff0);wrap.to(88,0xfffffff0);assert(wrap.at(144)==88);
  if(argc==3){
    motion={};uiEnglish=false;menu.item=0;
    f=fopen(argv[2],"wb");assert(f);
    for(int i=0;i<195;i++){
      int page=i<88?Home:i<103?Partners:i<141?SystemMenu:i<171?LanguageMenu:i<183?SystemMenu:Partners;
      int state=i<41?1:i<61?2:4;
      menu.item=i<115?0:i<127?1:2;
      menu.draftEnglish=i>=151&&i<163;
      draw(12,page,40*i,state);
      assert(fwrite(lcd,1,sizeof(lcd),f)==sizeof(lcd));
    }
    fclose(f);
  }
  printf("largest packed sample %zu bytes\n",maxBytes);
  puts("PASS 13 themes, 6 states, CJK and English, focus reversal and timer wrap");
}
