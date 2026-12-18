#pragma once
#include "Codec.hpp"
#include <stdlib.h>
#include <string.h>

namespace dot {
// One RGB332 frame, independent of the camera, microphone and audio queue.
// A literal has 1..128 bytes. A run of 3..130 copies has its high bit set.
constexpr size_t lcdPixels=240*135, lcdBound=lcdPixels+(lcdPixels+127)/128;
constexpr uint16_t lcdHeader=18;
// A Wi-Fi worker can leave enough free RAM but no 32 KiB contiguous block.
// Keep a complete compressed snapshot, allocating just the pages it needs.
struct FrameBuffer {
  static constexpr size_t chunk=1024;
  uint8_t *parts[(lcdBound+chunk-1)/chunk]{};
  size_t count=0;
  explicit operator bool() const {return count>0;}
  void trim(size_t bytes){
    while(count*chunk>=bytes+chunk){
      free(parts[--count]);parts[count]=nullptr;
    }
  }
  bool append(size_t &offset,const uint8_t *p,size_t n){
    if(n>lcdBound-offset)return false;
    while(n){
      size_t i=offset/chunk,at=offset%chunk;
      if(i==count){
        parts[i]=static_cast<uint8_t*>(malloc(chunk));
        if(!parts[i])return false;
        ++count;
      }
      size_t len=chunk-at<n?chunk-at:n;
      memcpy(parts[i]+at,p,len);
      offset+=len;p+=len;n-=len;
    }
    return true;
  }
  void read(size_t offset,uint8_t *out,size_t n) const {
    while(n){
      size_t at=offset%chunk,len=chunk-at<n?chunk-at:n;
      memcpy(out,parts[offset/chunk]+at,len);
      offset+=len;out+=len;n-=len;
    }
  }
};
inline size_t packLCD(const uint8_t *p,FrameBuffer &out,size_t n){
  size_t i=0,w=0;
  while(i<n){
    size_t run=1;
    while(i+run<n && run<130 && p[i]==p[i+run])++run;
    if(run>=3){
      uint8_t pair[]={uint8_t(128+run-3),p[i]};
      if(!out.append(w,pair,2))return 0;
      i+=run;
    }else{
      size_t start=i++;
      while(i<n && i-start<128){
        if(i+2<n && p[i]==p[i+1] && p[i]==p[i+2])break;
        ++i;
      }
      uint8_t length=uint8_t(i-start-1);
      if(!out.append(w,&length,1)||!out.append(w,p+start,i-start))return 0;
    }
  }
  return w;
}
inline uint32_t frameHash(const uint8_t *p,size_t n){
  uint32_t h=2166136261u;
  for(size_t i=0;i<n;++i)h=(h^p[i])*16777619u;
  return h;
}
// Renewed only by a signed management command. Session reset invalidates
// both the viewer token and pending fragments, even over the same USB port.
struct Viewer {
  uint32_t token=0,renewed=0;
  bool usb=false;
  bool active(uint32_t now)const{return token && uint32_t(now-renewed)<2700;}
};
struct Mirror {
  FrameBuffer encoded;
  uint8_t packet[464]{};
  uint32_t token=0,last=0,sent=0,hash=0,probe=0;
  uint16_t sequence=0,size=0,offset=0;
  bool usb=false;
  ~Mirror(){stop();}
  void stop(){
    encoded.trim(0);
    token=0;size=offset=0;
  }
  template<class Send>
  void poll(Viewer viewer,uint32_t now,const uint8_t *frame,uint8_t page,uint8_t pet,
            int available,Send send){
    if(!viewer.active(now)||!frame){stop();return;}
    if(viewer.token!=token||viewer.usb!=usb){
      token=viewer.token;usb=viewer.usb;offset=size=0;
      last=now-1500;probe=now-1500;sent=now-25;
    }
    // A physical page or theme change supersedes any partially sent old frame.
    if(packet[12]!=page || packet[13]!=pet){offset=size=0;probe=now-1500;}
    if(available<=lcdHeader || (!usb&&now-sent<12))return;
    if(!size){
      if(now-probe<(usb?115u:520u))return;
      probe=now;
      uint32_t next=frameHash(frame,lcdPixels);
      if(next==hash && now-last<1150 && packet[12]==page && packet[13]==pet)return;
      size=packLCD(frame,encoded,lcdPixels);offset=0;
      encoded.trim(size);
      if(!size)return; // No partial transmission or hash update on allocation failure.
      hash=next;last=now;
      packet[0]=0xf5;packet[1]=1;put32(packet+2,token);put16(packet+6,++sequence);
      put16(packet+10,size);packet[12]=page;packet[13]=pet;put32(packet+14,hash);
    }
    if(available>int(sizeof(packet)))available=sizeof(packet);
    int n=available-lcdHeader;
    if(n>size-offset)n=size-offset;
    put16(packet+8,offset);encoded.read(offset,packet+lcdHeader,n);
    sent=now;
    if(send(packet,lcdHeader+n)){
      offset+=n;
      if(offset==size)size=offset=0;
    }
  }
};
}
