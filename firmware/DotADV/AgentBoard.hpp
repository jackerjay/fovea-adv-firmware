#pragma once
#include "Desk.hpp"

namespace dot {
// All screen state is ephemeral. Fixed slots keep the selected task stable
// when a hook changes the ordering while the user is reading its history.
struct AgentBoard {
  static constexpr int capacity=12,history=6;
  struct Item { AgentMessage message; uint32_t at; };
  struct Task {
    uint32_t key=0;
    int used=0;
    Item items[history]{};
    const AgentMessage &head() const{return items[0].message;}
    int rank() const {
      constexpr int order[]={5,0,1,4,3,2};
      return key?order[head().state]:5;
    }
  };
  Task slots[capacity]{};
  int order[capacity]{},count=0,source=0,slot=-1,event=0,part=0;
  bool log=false;
  int zone=unknownZone;
  const AgentMessage &latest() const{return slots[order[0]].head();}
  int total(int src,int state=0) const{
    int n=0;
    for(int i=0;i<count;i++){
      const auto &t=slots[order[i]];
      if((!src||t.head().source==src)&&(!state||(t.key&&t.head().state==state)))++n;
    }
    return n;
  }
  int groups(int *out) const{
    int n=0;
    for(int i=1;i<=3;i++)if(total(i))out[n++]=i;
    return n;
  }
  int tasks(int *out) const{
    int n=0;
    for(int rank=0;rank<=5;rank++)for(int i=0;i<count;i++){
      int k=order[i];
      if(slots[k].head().source==source&&slots[k].rank()==rank)out[n++]=k;
    }
    return n;
  }
  static int position(const int *keys,int n,int current){
    for(int i=0;i<n;i++)if(keys[i]==current)return i;
    return 0;
  }
  void move(bool inside,int step){
    if(!count)return;
    part=0;
    if(inside&&log){
      const int n=slots[slot].used;
      event=(event+n+step)%n;
    }else{
      int keys[capacity];
      if(inside){
        int n=tasks(keys);
        slot=keys[(position(keys,n,slot)+n+step)%n];
      }else{
        int n=groups(keys);
        source=keys[(position(keys,n,source)+n+step)%n];
        slot=-1;
      }
      event=0;
    }
  }
  void push(const AgentMessage &m,uint32_t id=0,uint32_t stamp=0){
    if(!m.source){
      count=source=part=event=0;slot=-1;log=false;
      for(auto &t:slots)t={};
      return;
    }
    if(m.source>3||m.state>5)return;
    int pos=0;
    while(pos<count){
      auto &t=slots[order[pos]];
      if(t.key==id && t.head().source==m.source)break;
      ++pos;
    }
    if(pos==count){
      if(count<capacity){order[pos]=count;++count;}
      else{
        pos=count-1;
        for(int i=count-1;i>=0;i--)if(slots[order[i]].rank()>1){pos=i;break;}
        if(slot==order[pos]){slot=-1;event=part=0;log=false;}
      }
      slots[order[pos]]={};
    }
    const int k=order[pos];
    for(int i=pos;i>0;i--)order[i]=order[i-1];
    order[0]=k;
    auto &t=slots[k];t.key=id;
    if(!(t.used&&m.state==1&&t.head().state==1&&!strcmp(t.head().text,m.text))){
      if(t.used<history)t.used++;
      for(int i=t.used-1;i>0;i--)t.items[i]=t.items[i-1];
      if(slot==k&&log&&event>0&&event<t.used-1)++event;
    }
    t.items[0]={m,stamp};
    if(!total(source)||!source)source=m.source;
    if(slot<0)move(true,0);
  }
};
}
