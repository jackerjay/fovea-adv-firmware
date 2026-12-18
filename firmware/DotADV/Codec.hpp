#pragma once
#include <stdint.h>
namespace dot {
inline void put16(uint8_t *p, uint16_t v) {p[0]=v; p[1]=v>>8;}
inline uint16_t get16(const uint8_t *p) {return p[0]|(p[1]<<8);}
inline void put32(uint8_t *p, uint32_t v) {put16(p,v);put16(p+2,v>>16);}
inline uint32_t get32(const uint8_t *p) {return get16(p)|(uint32_t(get16(p+2))<<16);}
enum Kind : uint8_t { Begin=1, Audio=2, End=3, Abort=4, Beat=6, Drained=7, Failed=9 };
constexpr int header=12;
inline void packet(uint8_t *p,Kind k,uint32_t sid,uint16_t seq=0,uint16_t count=0,uint16_t flags=0){
  p[0]=1; p[1]=k;put32(p+2,sid);put16(p+6,seq);put16(p+8,count);put16(p+10,flags);
}
inline int frameSamples(int mtu) {return mtu>=179?320:mtu>=99?160:0;}
struct Ima {
  int pred=0,index=0;
  uint8_t encode(int sample) {
    static constexpr int steps[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,
      41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,
      337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,
      1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,
      8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
    static constexpr int change[8]={-1,-1,-1,-1,2,4,6,8};
    int delta=sample-pred, code=delta<0?8:0, step=steps[index], diff=step>>3;
    if(delta<0)delta=-delta;
    for(int bit=4;bit;bit>>=1,step>>=1) if(delta>=step){code|=bit;diff+=step;delta-=step;}
    pred+=(code&8)?-diff:diff;
    pred=pred>32767?32767:pred< -32768?-32768:pred;
    index+=change[code&7];
    index=index>88?88:index<0?0:index;
    return code;
  }
  int pack(uint8_t *p,const int16_t *samples,int n,uint32_t sid,uint16_t seq) {
    if(n<1 || n>320) return 0;
    packet(p, Audio,sid,seq,n);
    put16(p+12,uint16_t(pred));p[14]=index;p[15]=0;
    for(int j=0;j<n;j+=2){
      uint8_t lo=encode(samples[j]);
      p[16+j/2]=lo|((j+1<n?encode(samples[j+1]):0)<<4);
    }
    return 16+(n+1)/2;
  }
};
}
