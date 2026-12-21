#pragma once
#include <stdint.h>
#include <string.h>
// LCD pixels and monotonic milliseconds. Input always targets the model,
// even if the highlighted row is still travelling to its last selection.
namespace dot {
struct Slide {
  int start=0,end=0;
  unsigned since=0;
  void snap(int value,unsigned now){start=end=value;since=now;}
  int at(unsigned now) const {
    const unsigned elapsed=now-since;
    if(elapsed>=160 || start==end)return end;
    const int t=160-int(elapsed);
    const int remainder=(start-end)*t*t*t;
    return end+(remainder+(remainder<0?-2048000:2048000))/4096000;
  }
  int to(int value,unsigned now){
    if(end!=value){start=at(now);end=value;since=now;}
    return at(now);
  }
};
struct Motion {
  unsigned ms=0,entered=0,changed=0;
  int page=-1,pet=-1,state=-1;
  int sub=0,depth=0,sign=0,direction=0;
  Slide cursor,list,column;
  bool fresh=true;
  void begin(unsigned time,int view,int theme,int status,int section=0,int level=0){
    ms=time;
    if(view!=page||section!=sub){
      sign=page<0?0:direction?direction:level<depth?-1:1;
      direction=0;depth=level;sub=section;
      page=view;entered=ms;fresh=true;
      cursor.snap(0,time);list.snap(0,time);column.snap(0,time);
    }
    if(theme!=pet||state!=status){pet=theme;state=status;changed=ms;}
  }
  // t is constrained to 0..160. Self-contained, so the menu is usable
  // immediately, even on hardware without a sprite buffer.
  int inset(int distance=12) const{
    return Slide{distance,0,entered}.at(ms);
  }
  // Move only newly rendered RGB332 content. Never retain a prior page
  // (which might contain a private network or an approval prompt).
  void present(uint8_t *pixels) const{
    const int dx=sign*inset();
    if(!dx||!pixels)return;
    for(int y=21;y<113;y++){
      auto *p=pixels+y*240;
      uint8_t bg=p[0];
      if(dx>0){memmove(p+dx,p,240-dx);memset(p,bg,dx);}
      else{memmove(p,p-dx,240+dx);memset(p+240+dx,bg,-dx);}
    }
  }
  int keyColumn(int dest){
    if(fresh||column.end-dest>16||dest-column.end>16)column.snap(dest,ms);
    return column.to(dest,ms);
  }
  int focus(int dest,int first=0){
    if(fresh || dest-cursor.end>32 || cursor.end-dest>32 || first-list.end>22 || list.end-first>22){cursor.snap(dest,ms);list.snap(first,ms);fresh=false;}
    list.to(first,ms);
    return cursor.to(dest,ms);
  }
  bool moving(unsigned time) const {
    return time-entered<190 || (column.start!=column.end&&time-column.since<190) || (cursor.start!=cursor.end&&time-cursor.since<190)
      || (list.start!=list.end&&time-list.since<190);
  }
};
inline Motion motion;
}

