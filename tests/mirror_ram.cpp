// Exercise the real LCD transmitter with small contiguous allocations.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
static size_t budget=8192, used=0, largest=0;
static void *limited(size_t n){
  if(n>largest)largest=n;
  if(n>1024 || n+used>budget)return nullptr;
  auto p=static_cast<size_t*>(std::malloc(sizeof(size_t)+n));
  assert(p);*p=n;used+=n;return p+1;
}
static void release(void *p){
  if(!p)return;
  auto raw=static_cast<size_t*>(p)-1;used-=*raw;std::free(raw);
}
#define malloc limited
#define free release
#include "Mirror.hpp"
#undef free
#undef malloc
int main(){
  using namespace dot;
  uint8_t frame[lcdPixels]{},received[lcdBound]{};
  Mirror mirror;
  Viewer viewer{17,100,true};
  for(size_t row=0;row<135;row++)
    for(size_t i=0;i<20;i++)frame[240*row+i]=uint8_t(i+1);
  size_t bytes=0;
  auto send=[&](const uint8_t *p,int n){
    assert(get16(p+8)==bytes && n>lcdHeader && bytes+n-lcdHeader<=sizeof(received));
    memcpy(received+bytes,p+lcdHeader,n-lcdHeader);bytes+=n-lcdHeader;return true;
  };
  for(unsigned t=100;t<700;t+=4){
    mirror.poll(viewer,t,frame,0,12,464,send);
    if(bytes&&!mirror.size)break;
  }
  printf("largest allocation %zu, active %zu, delivered %zu bytes\n",largest,used,bytes);
  if(!bytes||mirror.size||bytes!=get16(mirror.packet+10))return 1;
  size_t pos=0;
  for(size_t i=0;i<bytes;){
    uint8_t code=received[i++];
    if(code&128){
      int n=3+(code&127);assert(i<bytes);
      while(n--){assert(pos<sizeof(frame)&&frame[pos]==received[i]);++pos;}
      ++i;
    }else{
      size_t n=1+code;
      assert(i+n<=bytes&&pos+n<=sizeof(frame)&&!memcmp(frame+pos,received+i,n));pos+=n;i+=n;
    }
  }
  assert(pos==lcdPixels);
  mirror.stop();assert(!used);
  // A temporary allocation failure must never send a partial or stale image.
  budget=1024;bytes=0;viewer.renewed=800;
  mirror.poll(viewer,800,frame,0,12,464,send);
  assert(!bytes&&!mirror.size);
  budget=8192;
  mirror.poll(viewer,1000,frame,0,12,464,send);
  assert(bytes);mirror.stop();assert(!used);
}
