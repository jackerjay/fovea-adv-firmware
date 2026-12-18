#pragma once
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
  int page=-1,pet=-1,state=-1,index=-1;
  Slide cursor,list,detail;
  bool fresh=true;
  void begin(unsigned time,int view,int theme,int status){
    ms=time;
    if(view!=page){
      page=view;entered=ms;index=-1;fresh=true;
      detail.snap(0,time);
    }
    if(theme!=pet||state!=status){pet=theme;state=status;changed=ms;}
  }
  // t is constrained to 0..160. Self-contained, so the menu is usable
  // immediately, even on hardware without a sprite buffer.
  int inset(int distance=12) const{
    unsigned t=ms-entered;
    if(t>=160)return 0;
    int n=160-int(t);
    return (distance*n*n+12800)/25600;
  }
  int focus(int dest,int first=0){
    if(fresh){cursor.snap(dest,ms);list.snap(first,ms);fresh=false;}
    list.to(first,ms);
    return cursor.to(dest,ms);
  }
  int change(int item){
    if(index!=item){
      if(index>=0)detail.snap(item>index?9:-5,ms);
      index=item;
    }
    return detail.to(0,ms);
  }
  bool moving(unsigned time) const {
    return time-entered<190 || (cursor.start!=cursor.end&&time-cursor.since<190)
      || (detail.start!=detail.end&&time-detail.since<190)
      || (list.start!=list.end&&time-list.since<190);
  }
};
inline Motion motion;
}

