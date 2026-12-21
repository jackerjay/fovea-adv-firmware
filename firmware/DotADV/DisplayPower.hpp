#pragma once
#include <stdint.h>

namespace dot::power {
// Stored outside Config v1. Both preferences change atomically in one NVS byte.
enum Mode : uint8_t { Balanced, Saver, AlwaysOn };
enum class Stage : uint8_t { Bright, Dim, Off, Sleep };
constexpr uint8_t delays[]={30,60,120,0};
struct Policy {
  Mode mode=Balanced;
  uint8_t timer=1;
  uint8_t packed()const{return uint8_t(mode)|(timer<<2);}
  static Policy decode(uint8_t v){
    if((v&3)>AlwaysOn||(v>>2)>=sizeof(delays))return {};
    return {Mode(v&3),uint8_t(v>>2)};
  }
  Stage after(uint32_t idle)const{
    if(mode==AlwaysOn)return Stage::Bright;
    const unsigned minutes=delays[timer];
    if(minutes&&idle>=minutes*60000U)return Stage::Sleep;
    if(idle>=(mode==Saver?60000U:120000U))return Stage::Off;
    if(idle>=(mode==Saver?15000U:30000U))return Stage::Dim;
    return Stage::Bright;
  }
};
struct Menu {
  Policy saved;
  enum View { Closed, Display, Timeout } view=Closed;
  int row=0;
  bool error=false;
  void open(){view=Display;row=saved.mode;error=false;}
  void back(){
    if(view==Timeout){view=Display;row=3;}
    else view=Closed;
    error=false;
  }
  void move(int d){
    const int count=view==Display&&saved.mode==AlwaysOn?3:4;
    row=(row+count+d)%count;error=false;
  }
  template<class Store> void enter(Store &prefs,bool writable){
    if(view==Display&&row==3){view=Timeout;row=saved.timer;error=false;return;}
    auto next=saved;
    if(view==Display)next.mode=Mode(row);else next.timer=row;
    if(next.packed()!=saved.packed()&&(!writable||prefs.putUChar("dispPower",next.packed())!=1)){
      error=true;return;
    }
    saved=next;back();
  }
};
constexpr uint8_t normal=148,dimmed=38;
struct Idle {
  uint32_t last=0,woke=0,released=0;
  Stage stage=Stage::Bright;
  bool reconnecting=false,consumeG0=false;
  void begin(uint32_t now,bool fromSleep){
    last=woke=released=now;stage=Stage::Bright;
    reconnecting=consumeG0=fromSleep;
  }
  // Ignore the wake edge even if the board's button debounce initially reads
  // released. A long hold never becomes a recording when the bridge returns.
  bool trigger(bool raw,uint32_t now){
    if(!consumeG0)return raw;
    if(raw)released=now;
    else if(now-released>=100)consumeG0=false;
    return false;
  }
  Stage poll(const Policy &policy,uint32_t now,bool keepBright,bool busy){
    if(keepBright)last=now;
    auto next=policy.after(now-last);
    return busy&&next==Stage::Sleep?Stage::Off:next;
  }
};
}
