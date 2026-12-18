#pragma once
#include "Radio.hpp"
namespace dot {
// The microphone task owns the two recording buffers. It never uses BLE.
// Requeue completed buffers only while the local physical gate is open.
struct Capture {
  struct Frame {int16_t pcm[320];};
  Frame scratch[2]{};
  QueueHandle_t q=nullptr;
  std::atomic<bool> run{false},error{false};
  int samples=320;
  int level[30]{};
  uint32_t sid=0,started=0;
  uint16_t next=0;
  Ima ima;
  static void release(void *ctx,void *data,size_t){
    auto &a=*static_cast<Capture*>(ctx);
    if(!a.run)return;
    if(xQueueSend(a.q,data,0)!=pdTRUE) {a.error=true;return;}
    if(a.run && !M5Cardputer.Mic.record((int16_t*)data,a.samples) && a.run)a.error=true;
  }
  void init(){
    q=xQueueCreate(9,sizeof(Frame));
    auto &mic=M5Cardputer.Mic;
    mic.end();auto cfg=mic.config();cfg.sample_rate=16000;
    mic.config(cfg);mic.setBufferReleaseCallback(this,release);
  }
  void halt(){
    run=false;M5Cardputer.Mic.end();
  }
  void discard(){
    if(q){Frame f{};while(xQueueReceive(q,&f,0)==pdTRUE){}xQueueReset(q);}
    memset(scratch,0,sizeof(scratch));memset(level,0,sizeof(level));ima={};
  }
  bool start(int size){
    if(!size||!q)return false;
    discard();
    samples=size;next=0;error=false;sid=esp_random()|1;started=millis();
    auto &mic=M5Cardputer.Mic;
    if(!mic.begin())return false;
    run=true;
    if(!mic.record(scratch[0].pcm,samples) || !mic.record(scratch[1].pcm,samples)){
      halt();discard();return false;
    }
    return true;
  }
  bool pump(Radio &radio){
    Frame f;
    while(xQueueReceive(q,&f,0)==pdTRUE){
      int top=0;
      for(int i=0;i<samples;i++){int v=abs(int(f.pcm[i]));if(v>top)top=v;}
      memmove(level,level+1,29*sizeof(int));level[29]=top>=22000?100:top/220;
      {
        uint8_t data[176];int len=ima.pack(data,f.pcm,samples,sid,next);
        if(!radio.send(data,len))return false;
      }
      next++;
      if(run)break;
    }
    return !error;
  }
};
}
