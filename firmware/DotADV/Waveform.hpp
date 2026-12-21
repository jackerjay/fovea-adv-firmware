#pragma once
#include "FirmwareView.hpp"
#include "Theme.hpp"

namespace dot::wave {
constexpr unsigned tailMs=280;

// The display reads only the peak percentages already calculated by Capture.
// Attack and decay follow elapsed time, independent of USB/BLE packet size.
struct Meter {
  unsigned last=0;
  int level=0;
  void sample(unsigned time,int peak){
    const unsigned dt=time-last;
    last=time;
    if(!dt)return;
    const int target=peak*300/(peak+18);
    const int delta=target-level;
    const int tau=delta>0?34:116;
    const int step=dt>400?400:int(dt);
    const int change=(delta*step)/(step+tau);
    level+=change?change:(delta>0?1:delta<0?-1:0);
  }
};

struct Frame {
  unsigned elapsed=0,tail=0;
  int level=0;
  bool g0=true;
};

// 256 phase units per turn. A parabolic sine approximation keeps the
// 240x135 render loop integer-only and needs no sample or frame buffer.
inline int sine(int phase){
  unsigned p=unsigned(phase)&255;
  int x=p&127;
  int v=(x*(128-x)+16)/32;
  return p>=128?-v:v;
}
inline void trace(int x,int y,int width,int height,int style,unsigned ms,int ink,int second){
  const int phase=int(ms*244/1000);
  int lastY=y,otherY=y;
  for(int i=0;i<=width;i++){
    if(style==ThinBars && i%4)continue;
    const int u=i*256/width;
    const int edge=sine(u/2);
    const int amp=height*edge*(32+edge*3/4);
    if(style==ThinBars){
      int a=sine(u*2+phase/2),b=sine(u*4-phase);
      const int h=((amp/128)*(4096+(a*a)/2+(b*b)/4)+(1<<20))>>21;
      box(x+i,y-h,1,2*h+1,ink);
      continue;
    }
    auto point=[&](int value,int color,int &previous){
      // amp is Q14 and value is Q14. Reduce before multiplying.
      int dy=(amp/128)*value;
      int next=y+(dy+(dy<0?-(1<<20):(1<<20)))/(1<<21);
      if(i)segment(x+i-1,previous,x+i,next,color);
      previous=next;
    };
    if(style==Flow){
      point(74*sine(u*73/25+phase*21/25)+22*sine(u*19/4-phase),second,otherY);
      point(110*sine(u*10/3-phase)+24*sine(u*23/4+phase*7/10),ink,lastY);
    }else{
      point(100*sine(u*36/5-phase)+24*sine(u*62/5+phase)+18*sine(u*74/5-phase*35/100),ink,lastY);
    }
  }
}
inline void choices(const CompanionTheme &t){
  const int cursor=motion.focus(menu.draftWave*22);
  label(10,24,1,menu.saveFailed?panelBar.error:t.ink,
        menu.saveFailed?ui("保存失败","Save failed"):ui("语音波形","Waveform"));
  band(4,43+cursor,229,21,t.accent);
  for(int i=0;i<WaveCount;i++){
    const int y=45+22*i;
    const bool on=cursor-22*i<11&&22*i-cursor<11;
    const int c=on?selectedInk:t.ink;
    label(14,y,1,c,waveName(i));
    trace(113,y+8,84,7,i,on?motion.ms%64000:0,c,on?t.key:t.muted);
    if(menu.wave==i){
      segment(213,y+8,216,y+11,c);segment(216,y+11,223,y+4,c);
    }
  }
  label(8,116,1,t.accent,ui("Esc 返回","Esc Back"));
  label(123,116,1,panelBar.ink,ui("↑↓选 Enter存","Enter save"));
}
}
