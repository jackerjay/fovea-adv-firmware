#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

// Device OTA consumes only the canonical tested.json emitted by channel.py.
// No redirects, URLs, paths or free-form strings are taken from the channel.
namespace dot::air {
constexpr uint32_t slotBytes=0x330000;
constexpr size_t headerBytes=128, maxManifest=1536;
constexpr char domain[]="Fovea ADV firmware channel v1"; // signed with the trailing NUL
struct Release {
  uint32_t build=0,length=0;
  uint8_t version[3]{},image[32]{},package[32]{};
  bool path(char *dst,size_t capacity)const{
    int n=snprintf(dst,capacity,"firmware-v%u.%u.%u-%lu/Fovea-ADV-%u.%u.%u.fadv",
      version[0],version[1],version[2],(unsigned long)build,version[0],version[1],version[2]);
    return n>0&&size_t(n)<capacity;
  }
  bool matches(const uint8_t *h)const{
    auto number=[](const uint8_t *p){
      return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;
    };
    if(memcmp(h,"FADV8M01",8)||number(h+8)!=build||number(h+12)!=length||
       memcmp(h+16,image,32)||memcmp(h+48,version,3)||h[51]||h[52]<8||h[52]>72)return false;
    for(size_t i=53+h[52];i<headerBytes;++i)if(h[i])return false;
    return true;
  }
};

// Strict field order and encoding are part of schema 1. Reject an unknown
// schema, extra keys, a second copy of a key or any non-canonical integer.
struct Cursor {
  const char *p,*end;
  bool eat(const char *s){
    size_t n=strlen(s);
    if(size_t(end-p)<n||memcmp(p,s,n))return false;
    p+=n;return true;
  }
  bool number(uint32_t &value){
    if(p==end||*p<'0'||*p>'9')return false;
    if(*p=='0'){value=0;++p;return true;}
    value=0;
    while(p<end&&*p>='0'&&*p<='9'){
      uint32_t digit=*p++-'0';
      if(value>(UINT32_MAX-digit)/10)return false;
      value=value*10+digit;
    }
    return true;
  }
  bool hex(uint8_t *bytes,size_t n){
    if(size_t(end-p)<2*n)return false;
    for(size_t i=0;i<n;++i){
      unsigned byte=0;
      for(int j=0;j<2;++j){
        char c=*p++;
        if(c>='0'&&c<='9')byte=byte*16+c-'0';
        else if(c>='a'&&c<='f')byte=byte*16+c-'a'+10;
        else return false;
      }
      bytes[i]=uint8_t(byte);
    }
    return true;
  }
  bool version(uint8_t *dst){
    for(int i=0;i<3;i++){
      uint32_t part;
      if((i&&!eat("."))||!number(part)||part>255)return false;
      dst[i]=uint8_t(part);
    }
    return true;
  }
};

// Verify the exact signed slice against the embedded public key before
// interpreting it. Verifier also checks the advertised key ID.
template<class Verifier>
bool parse(const char *data,size_t n,Verifier &verifier,Release &out){
  out={};
  if(!data||n<10||n>maxManifest||data[n-2]!='}'||data[n-1]!='\n')return false;
  Cursor c{data,data+n-2};
  if(!c.eat("{\"signature\":\""))return false;
  const char *sig=c.p;
  while(c.p<c.end&&*c.p!='"')++c.p;
  size_t len=size_t(c.p-sig);
  if(len<12||len>96||len%4||!c.eat("\",\"signed\":"))return false;
  if(!verifier.channel(c.p,size_t(c.end-c.p),sig,len))return false;
  Release r;
  uint8_t key[8],discard[32],v[3];
  uint32_t zip=0;
  if(!c.eat("{\"board\":\"Cardputer-ADV\",\"build\":")||!c.number(r.build)||!r.build||
     !c.eat(",\"channel\":\"tested\",\"keyID\":\"")||!c.hex(key,8)||!verifier.keyID(key)||
     !c.eat("\",\"layout\":\"default_8MB\",\"licenseSHA256\":\"")||!c.hex(discard,32)||
     !c.eat("\",\"notesSHA256\":\"")||!c.hex(discard,32)||
     !c.eat("\",\"package\":\"Fovea-ADV-")||!c.version(r.version)||
     !c.eat(".fadv\",\"packageSHA256\":\"")||!c.hex(r.package,32)||
     !c.eat("\",\"protocol\":1,\"schema\":1,\"sha256\":\"")||!c.hex(r.image,32)||
     !c.eat("\",\"size\":")||!c.number(r.length)||r.length<=256||r.length>slotBytes||
     !c.eat(",\"version\":\"")||!c.version(v)||memcmp(v,r.version,3)||
     !c.eat("\",\"zipSHA256\":\"")||!c.hex(discard,32)||
     !c.eat("\",\"zipSize\":")||!c.number(zip)||!zip||zip>slotBytes+65536||
     !c.eat("}")||c.p!=c.end)return false;
  out=r;return true;
}
} // namespace dot::air
