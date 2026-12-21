// Deterministic host tests. No access to the computer's clock or network.
#include <cassert>
#include <cstdio>
#include "Desk.hpp"
#include "Version.hpp"
using namespace dot;
struct Store {
  int16_t value=unknownZone;
  bool fail=false;
  unsigned writes=0;
  int16_t getShort(const char *key,int16_t){
    assert(!strcmp(key,"clockZone"));return value;
  }
  size_t putShort(const char *key,int16_t minutes){
    assert(!strcmp(key,"clockZone"));
    ++writes;if(fail)return 0;
    value=minutes;return 2;
  }
};
struct BadRTC {
  int64_t read()const{return 0;}
  bool set(int64_t){return false;}
};
int main(){
  assert(firmwareInfo[14]&1);
  constexpr uint32_t midnight=1704067200u;
  Desk desk;Store prefs;SystemRTC rtc;DeviceClock panel;
  const auto revision=desk.current.rev;
  auto send=[&](uint32_t epoch,int16_t minutes,uint32_t now,size_t len=7,bool usb=true){
    uint8_t packet[8]={5};put32(packet+1,epoch);put16(packet+5,uint16_t(minutes));
    desk.command(packet,len,now,usb);
  };
  auto step=[&](uint32_t now){
    panel.tick(rtc,now,desk.clock);
    if(desk.clock.pending)panel.save(prefs);
    desk.clock.pending=false;
    assert(!desk.viewer.active(now)&&desk.current.rev==revision&&!desk.waiting);
  };
  panel.load(prefs);
  step(400);assert(!panel.valid());
  // UTC alone is insufficient without the offset of the user's Mac.
  rtc.utc=midnight;step(800);assert(!panel.valid());
  send(midnight-1,0,800);send(4102444800u,0,800);
  send(midnight,-721,800);send(midnight,841,800);
  send(86400,0,800,5);send(midnight,0,800,6);send(midnight,0,800,8);
  assert(!desk.clock.pending&&!prefs.writes);
  send(midnight,-210,900,7,false);
  send(0,0,900,7); // invalid packet cannot displace a queued sample
  step(1000);
  assert(panel.seconds==73800&&prefs.value==-210&&prefs.writes==1);
  desk.reset();rtc.utc+=12600;step(1300);
  assert(panel.seconds==0); // no connection and no viewer
  send(midnight+12600,-210,1300);step(1400);
  assert(prefs.writes==1&&rtc.utc==midnight+12600);
  send(midnight,345,1600);step(3800); // delayed by active G0
  assert(rtc.utc==midnight+2 && panel.seconds==20702&&prefs.writes==2);
  // Cold start never replays a timestamp. Wi-Fi can later supply UTC.
  rtc.utc=0;panel={};panel.load(prefs);step(4300);
  assert(!panel.valid());
  rtc.utc=midnight+60;step(4700);
  assert(panel.seconds==20760&&prefs.writes==2);
  prefs.fail=true;
  send(midnight,480,4800);step(4800);step(4900);
  assert(panel.seconds==28800&&prefs.writes==3);
  prefs.fail=false;send(midnight,480,5000);step(5000);
  assert(prefs.value==480&&prefs.writes==4);
  // Keep rolling for an old Mac. Advance through multiple millis() wraps.
  uint32_t at=0xffffff00u;
  send(86399,0,at,5,false);step(at);
  assert(panel.seconds==86399);desk.reset();step(at+1000);
  assert(panel.seconds==0&&rtc.utc==midnight&&prefs.writes==4);
  for(unsigned day=1;day<=110;day++){
    step(at+1000+day*86400000u);assert(panel.seconds==0);
  }
  send(0,0,at,5);step(at);assert(panel.valid()&&panel.seconds==0);
  BadRTC bad;
  send(midnight,-720,at);panel.tick(bad,at,desk.clock);panel.tick(bad,at+1000,{});
  assert(panel.seconds==43201);
  printf("PASS UTC, offsets, Wi-Fi cold start, legacy clock, wrap, NVS and invalid packets\n");
}
