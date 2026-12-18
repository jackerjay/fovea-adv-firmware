#pragma once
#include <string.h>
#include "Codec.hpp"
#include "Version.hpp"
#include "FirmwareView.hpp"

namespace dot {
// Kind 7 uses the existing authenticated CDC session. The host can only
// supply sequential data for a signed application. There are no addresses.
template<class Store>
struct Upgrade {
  enum State:uint8_t { Idle,Ask,Writing,Checking,Reboot,Error };
  State state=Idle;
  Store store;
  uint32_t last=0,started=0,total=0,offset=0;
  uint8_t expected[32]{};
  uint32_t build=0;
  uint8_t reason=0;
  bool active()const{return state!=Idle;}
  void change(State to,uint32_t now){state=to;last=started=now;offset=0;}
  void fail(uint8_t why,uint32_t now){
    store.abort();reason=why;change(Error,now);
  }
  void poll(uint32_t now,bool online,bool enter,bool cancel){
    if(state==Idle)return;
    if(state==Error){if(now-started>1800)change(Idle,now);return;}
    if(state==Reboot){if(now-started>=750)store.restart();return;}
    if(!online||now-last>3500){fail(1,now);return;}
    if(state==Ask){
      if(cancel||now-started>30000){fail(2,now);return;}
      if(enter&&now-started>=350){
        if(!store.begin(total)){fail(3,now);return;}
        change(Writing,now);
      }
    }else if(state==Checking&&offset<total){
      uint32_t n=total-offset;if(n>4096)n=4096;
      if(!store.read(offset,n)){fail(4,now);return;}
      offset+=n;
    }
  }
  // Response = state, reason, completed bytes in current stage. A completed
  // write is still uncommitted until the entire flash copy verifies.
  void receive(const uint8_t *p,size_t n,uint8_t *out,uint32_t now,bool idle){
    uint8_t reject=0;
    const uint8_t op=n?p[0]:0;
    if(op==1){
      if(active()||!idle)reject=5;
      else if(n!=129||memcmp(p+1,"FADV8M01",8)||get32(p+9)<=firmwareBuild||
              get32(p+13)<=256||get32(p+13)>0x330000||!store.check(p+1))reject=6;
      else{
        build=get32(p+9);total=get32(p+13);memcpy(expected,p+17,32);
        reason=0;change(Ask,now);
      }
    }else if(state!=Reboot&&state!=Error&&state!=Idle){
      if(op==2&&n==1)last=now;
      else if(op==3&&state==Writing&&n>5&&n<=197&&get32(p+1)==offset&&n-5<=total-offset){
        if(!store.write(p+5,n-5))fail(3,now);
        else{offset+=n-5;last=now;}
      }else if(op==4&&n==1&&state==Writing&&offset==total){
        if(store.finish())change(Checking,now);else fail(4,now);
      }else if(op==5&&n==1&&state==Checking&&offset==total){
        if(store.commit(expected))change(Reboot,now);else fail(4,now);
      }else fail(op==6?2:7,now);
    }else if(state==Idle)reject=1;
    out[0]=reject?uint8_t(Error):uint8_t(state);out[1]=reject?reject:reason;
    put32(out+2,offset);
  }
  Progress progress()const{
    UpgradeStep step=state==Writing?UpgradeStep::Write:state==Checking?UpgradeStep::Verify:
      state==Ask?UpgradeStep::Confirm:state==Reboot?UpgradeStep::Restart:UpgradeStep::Failed;
    return {step,offset,total,false,build};
  }
};
}
