#pragma once
#include <initializer_list>
#include "Keys.hpp"
#include "Codec.hpp"
#include "Clock.hpp"
#include "Mirror.hpp"
namespace dot {
struct Config {
  uint8_t version=1,mode=0,pet=12,policy=0;
  uint32_t rev=1,hold=0,type=0;
  KeyMap map;
  void voice(const VoiceProfiles &p){
    mode=p.typeless;hold=p.hold.pack();type=p.type.pack();
  }
  Config(){voice(VoiceProfiles{});}
  VoiceProfiles profiles()const{return {MicKey::unpack(hold),MicKey::unpack(type),bool(mode)};}
  bool valid()const{
    auto p=profiles();
    return version==1&&rev&&mode<2&&pet<13&&policy<=2&&map.valid()
       && p.hold.pack()==hold && p.type.pack()==type && p.type.active();
  }
  void summary(uint8_t *p)const{
    p[0]=1;p[1]=14;put32(p+2,rev);
    for(auto v:{hold,type}){
      p[6]=v>>16;p[7]=v>>8;p[8]=v;p[9]=0;p+=4;
    }
  }
};
static_assert(sizeof(Config)==464,"config v1 layout");

struct AgentMessage {
  uint8_t source=0,state=0;
  char text[84]{};
};
struct Desk {
  Config current,staging;
  uint8_t state[16]{},routes[16]{},result[9]{};
  uint32_t tx=0,serial=0,since=0;
  uint16_t offset=0;
  bool waiting=false;
  AgentMessage pending;
  uint32_t pendingTask=0,pendingAt=0;
  bool news=false;
  Viewer viewer;
  ClockSample clock;
  void reset(){
    viewer={};
    offset=0;tx=serial=0;waiting=false;pending={};pendingTask=pendingAt=0;news=true;
    memset(result,0,sizeof(result));
  }
  void answer(uint8_t status){
    put32(result,tx);result[4]=status;put32(result+5,current.rev);
    waiting=false;offset=0;
  }
  // Authenticated, strictly ordered fragments, revision checked a second time
  // by the foreground loop at the actual persistence boundary.
  void command(const uint8_t *p,size_t n,uint32_t now,bool usb=false){
    if(n<5)return;
    uint32_t id=get32(p+1);
    if(p[0]==4 && n==5){viewer={id,now,usb};return;}
    if(p[0]==5){clock.receive(p,n,now);return;}
    const bool task=p[0]==6;
    const size_t header=task?11:7;
    if((task||p[0]==3)&&n>=header&&n<=90&&p[5]<=(task?3:2)&&p[6]<=5){
      if(task&&(!p[5]||!p[6]||!get32(p+7)))return;
      pendingTask=task?get32(p+7):0;pendingAt=id;
      pending={};pending.source=p[5];pending.state=p[6];
      if(n>header)memcpy(pending.text,p+header,n-header);
      news=true;return;
    }
    if(!id||waiting)return;
    if(p[0]==1 && n>7){
      unsigned pos=get16(p+5),amount=n-7;
      if(!pos){tx=id;offset=0;since=now;}
      if(tx!=id||pos!=offset||pos+amount>sizeof(Config)||now-since>10000)return;
      memcpy(reinterpret_cast<uint8_t*>(&staging)+pos,p+7,amount);
      offset+=amount;
    }else if(p[0]==2 && n==5 && id==tx){
      if(offset!=sizeof(Config)||now-since>10000||!staging.valid()){answer(2);return;}
      if(staging.rev!=current.rev){answer(3);return;}
      waiting=true;
    }
  }
  template<class Store>
  bool persist(Store &store,Config candidate){
    if(!candidate.valid()||candidate.rev!=current.rev||current.rev==UINT32_MAX)return false;
    candidate.rev++;
    if(store.putBytes("cfg4",&candidate,sizeof(candidate))!=sizeof(candidate))return false;
    current=candidate;
    return true;
  }
  template<class Store>
  bool commit(Store &store,bool idle,uint32_t now){
    if(!waiting)return false;
    if(!idle||now-since>10000){answer(4);return false;}
    if(staging.rev!=current.rev){answer(3);return false;}
    bool ok=persist(store,staging);answer(ok?1:5);return ok;
  }
  template<class Store>
  void load(Store &store,VoiceProfiles legacy){
    Config saved;
    if(store.getBytesLength("cfg4")==sizeof(saved)&&store.getBytes("cfg4",&saved,sizeof(saved))==sizeof(saved)&&saved.valid())
      current=saved;
    else {current=Config{};current.voice(legacy);}
  }
};
}
