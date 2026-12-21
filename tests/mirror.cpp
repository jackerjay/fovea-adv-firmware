// Pipe real firmware fragments to test_screen.py without opening a device.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include "Desk.hpp"

using namespace dot;
int main(int argc,char **argv){
  assert(argc==3);
  int capacity=atoi(argv[1]);bool usb=capacity==464;
  uint8_t request[5]={4};put32(request+1,strtoul(argv[2],nullptr,10));
  Desk d;Mirror mirror;
  uint32_t now=0xffffff00u;
  uint8_t clock[]={5,42,0,0,0};d.command(clock,sizeof(clock),now,usb);
  assert(d.clock.value==42 && d.clock.pending && d.clock.at==now && !d.viewer.active(now));
  d.command(request,sizeof(request),now,usb);
  assert(d.viewer.active(now+2699) && !d.viewer.active(now+2700));
  assert(d.viewer.usb==usb && !d.waiting && !d.offset);
  mirror.sequence=0xfffe;
  uint8_t pixels[lcdPixels];
  for(int frame=0;frame<3;frame++){
    for(size_t i=0;i<lcdPixels;i++){
      pixels[i]=frame==0?0xe0:frame==1?uint8_t(i):uint8_t(i%140<129?i:24);
    }
    bool delivered=false,blocked=true;
    for(int iteration=0;iteration<2000&&!delivered;iteration++,now+=13){
      if(iteration%50==0)d.command(request,sizeof(request),now,usb);
      mirror.poll(d.viewer,now,pixels,10+frame,12,capacity,[&](const uint8_t *p,int n){
        assert(n<=capacity && n>lcdHeader);
        if(blocked){blocked=false;return false;}
        assert(get16(p+10)<=lcdBound);
        uint8_t size[2];put16(size,n);
        fwrite(size,1,2,stdout);fwrite(p,1,n,stdout);
        delivered=get16(p+8)+n-lcdHeader==get16(p+10);
        return true;
      });
    }
    assert(delivered && !mirror.size);
  }
  d.reset();
  mirror.poll(d.viewer,now,pixels,10,12,capacity,[](const uint8_t*,int){abort();return false;});
  assert(!mirror.encoded && !mirror.token);
}
