#pragma once
#if defined(FOVEA_TEST_AIR) || (defined(ARDUINO) && defined(FOVEA_DIRECT))
#define FOVEA_AIR 1
#ifdef FOVEA_TEST_AIR
#include "AirShared.hpp"
#else
#include "AirPort.hpp"
#endif
#include "AirMenu.hpp"

namespace dot::air {
inline Panel panel;
inline std::atomic<bool> attempted{false},configured{false};
inline bool wasRunning=false,promptVisible=false;
inline uint32_t promptAt=0;
inline uint32_t lastActivity=0,lastCheck=0;
#ifdef FOVEA_TEST_AIR
inline int launches=0;
inline void load(){}
inline void bootOK(){}
inline bool save(const Settings &s,bool){
  shared.settings=s;attempted=false;configured=s.mode!=Mode::Off;return true;
}
#else
inline void load(){
  Preferences prefs;
  auto &s=shared.settings;
  if(!prefs.begin("adv-wifi",true)){s.defaultOrigin();return;}
  if(prefs.getBytesLength("network")==sizeof(s)){
    if(prefs.getBytes("network",&s,sizeof(s))!=sizeof(s)||!s.valid())s={};
  }
  s.defaultOrigin();
  configured=s.mode!=Mode::Off;
  shared.failedBuild=prefs.getUInt("pending",0);
  if(shared.failedBuild>firmwareBuild)shared.result=Result::FailedBefore;
  prefs.end();
}
inline bool save(const Settings &s,bool erase){
  if(shared.running()||!s.valid()||(s.mode!=Mode::Off&&!s.complete()))return false;
  Preferences prefs;
  if(!prefs.begin("adv-wifi",false))return false;
  bool ok=erase?(!prefs.isKey("network")||prefs.remove("network")):
                prefs.putBytes("network",&s,sizeof(s))==sizeof(s);
  prefs.end();
  if(ok){
    shared.settings=s;attempted=false;configured=s.mode!=Mode::Off;
    shared.result=s.mode==Mode::Off?Result::Disabled:Result::Ready;
  }
  return ok;
}
inline void bootOK(){
  if(shared.failedBuild&&shared.failedBuild<=firmwareBuild){
    Preferences p;
    if(p.begin("adv-wifi",false)){
      if(p.remove("pending"))shared.failedBuild=0;
      p.end();
    }
  }
}
inline Result process(){
  Port port;
  Process<Port> job(port);
  // The USB receiver is locked out for the lifetime of this worker. Reuse
  // its partition checks, signature verifier, 4 KiB read buffer and commit.
  auto &store=update.store;
  Result status=job.fetch(store,firmwareBuild,shared.failedBuild);
  if(status!=Result::Ready)return status;
  const auto &r=job.candidate.release;
  shared.version=uint32_t(r.version[0])<<16|uint32_t(r.version[1])<<8|r.version[2];
  shared.build=r.build;
  shared.progress(job.candidate.mode==Mode::Ask?Stage::Ask:Stage::Countdown,0,r.length);
  do{
    delay(35);
    auto cancelled=shared.cancel.load()||!port.poll();
    status=job.install(store,shared.approve.load(),cancelled);
  }while(status==Result::Busy);
  return status;
}
inline void run(void*){
  auto result=process();
  if(result==Result::Ready){
    delay(800);esp_restart();
  }
  shared.result=result;
  shared.stage=Stage::Idle;shared.active=false;
  vTaskDelete(nullptr);
}
#endif
inline void start(uint32_t now,bool power,bool idle){
  if(shared.running())return;
  attempted=true;lastCheck=now;
  const auto &s=shared.settings;
  Result check=Gate{s.mode,idle,power,s.complete()}.check();
  if(check!=Result::Ready){shared.result=check;return;}
  promptVisible=false;shared.cancel=false;shared.approve=false;shared.power=power;
  shared.build=0;shared.version=0;shared.progress(Stage::Card,0,0);
  shared.active=true;
#ifdef FOVEA_TEST_AIR
  ++launches;wasRunning=true;
#else
  if(xTaskCreate(run,"adv-ota",16384,nullptr,1,nullptr)!=pdPASS){
    shared.result=Result::Busy;shared.stage=Stage::Idle;shared.active=false;
  }else wasRunning=true;
#endif
}
inline bool display(int page){
  if(page==pageID)return true;
  if(!shared.running()||page!=Home||shared.cancel.load())return false;
  return shared.stage.load()>=Stage::Ask;
}
inline void draw(int theme,uint32_t now){
  const auto &t=companionThemes[theme];
  Stage step=shared.stage.load();
  if(step==Stage::Ask&&!promptVisible){promptVisible=true;promptAt=now;}
  if(step==Stage::Idle){panel.draw(t,shared.settings,shared.result.load());return;}
  uint32_t duration=step==Stage::Countdown?countdownMs:approvalMs;
  uint32_t elapsed=now-shared.since.load();
  panel.progress(t,step,shared.done.load(),shared.total.load(),shared.version.load(),
    elapsed>=duration?0:(duration-elapsed+999)/1000);
}
} // namespace dot::air
#endif
