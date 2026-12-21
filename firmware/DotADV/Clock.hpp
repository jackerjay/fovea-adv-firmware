#pragma once
#include "Codec.hpp"
#include <stddef.h>
#ifdef ARDUINO_ARCH_ESP32
#include <sys/time.h>
#include <time.h>
#endif

namespace dot {
constexpr int16_t unknownZone=INT16_MAX;
inline bool validZone(int16_t minutes){return minutes>=-720&&minutes<=840;}
inline bool validUTC(int64_t utc){return utc>=1704067200 && utc<4102444800LL;} // 2024..2099

// Only the authenticated command handlers write this mailbox. No NVS or
// system clock calls while holding the transport lock.
struct ClockSample {
  uint32_t value=0,at=0;
  int16_t zone=unknownZone;
  bool pending=false;
  void receive(const uint8_t *p,size_t n,uint32_t now){
    if(n!=5 && n!=7)return;
    uint32_t v=get32(p+1);
    if(n==5 && v<86400)*this={v,now,unknownZone,true};
    if(n==7 && validUTC(v)){
      int16_t minutes=int16_t(get16(p+5));
      if(validZone(minutes))*this={v,now,minutes,true};
    }
  }
};

struct SystemRTC {
#ifdef ARDUINO_ARCH_ESP32
  int64_t read()const{return time(nullptr);}
  bool set(int64_t utc){
    timeval tv{};
    tv.tv_sec=utc;
    return settimeofday(&tv,nullptr)==0;
  }
#else
  // Host controller tests must never set the computer's clock.
  int64_t utc=0;
  int64_t read()const{return utc;}
  bool set(int64_t v){utc=v;return true;}
#endif
};

struct DeviceClock {
  uint32_t seconds=86400,anchor=0,checked=0;
  int16_t zone=unknownZone,saved=unknownZone;
  bool valid()const{return seconds<86400;}
  template<class Store> void load(Store &store){
    auto minutes=store.getShort("clockZone",unknownZone);
    if(validZone(minutes))zone=saved=minutes;
  }
  // Save only a changed offset, never a timestamp. Retry failed writes
  // on the next host sample rather than on every iteration of the UI.
  template<class Store> void save(Store &store){
    if(zone!=saved && validZone(zone) && store.putShort("clockZone",zone)==sizeof(zone))saved=zone;
  }
  template<class RTC> void tick(RTC &rtc,uint32_t now,ClockSample sample){
    if(sample.pending){
      uint32_t elapsed=(now-sample.at)/1000;
      int64_t utc=int64_t(sample.value)+elapsed;
      if(sample.zone!=unknownZone && !validUTC(utc))return;
      anchor=sample.at+elapsed*1000;
      checked=now;
      zone=sample.zone;
      if(zone==unknownZone){
        seconds=(sample.value+elapsed)%86400;
        return;
      }
      // The ESP system clock and TLS always use UTC. Apply the signed
      // local offset only when computing the panel's time of day.
      if(rtc.read()!=utc && !rtc.set(utc))zone=unknownZone;
      seconds=(utc+sample.zone*60)%86400;
      return;
    }
    if(zone!=unknownZone && now-checked>=200){
      checked=now;
      int64_t utc=rtc.read();
      if(validUTC(utc)){
        seconds=(utc+zone*60)%86400;
        anchor=now;
        return;
      }
    }
    // A legacy sender only knows wall time. Move the anchor forward so
    // a millis() wrap after 49 days cannot reset the time of day.
    if(valid() && now-anchor>=1000){
      uint32_t elapsed=(now-anchor)/1000;
      anchor+=elapsed*1000;
      seconds=(seconds+elapsed)%86400;
    }
  }
};
}
