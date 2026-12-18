#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "Codec.hpp"
#ifdef ARDUINO
#include <mbedtls/md.h>
extern "C" {
#include <mbedtls/constant_time.h>
}
#else
#include <CommonCrypto/CommonHMAC.h>
#endif

namespace dot {
// The six hex digits are for human comparison only. Authorisation always uses
// the full per-installation key, fresh nonces and an authenticated BLE link.
inline bool digest(const uint8_t *key,const uint8_t *p,size_t n,uint8_t *out){
#ifdef ARDUINO
  auto md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  return md && mbedtls_md_hmac(md,key,32,p,n,out)==0;
#else
  CCHmac(kCCHmacAlgSHA256,key,32,p,n,out);return true;
#endif
}
inline bool sameProof(const uint8_t *a,const uint8_t *b,size_t n){
#ifdef ARDUINO
  return !mbedtls_ct_memcmp(a,b,n);
#else
  unsigned diff=0;for(size_t i=0;i<n;i++)diff|=a[i]^b[i];return !diff;
#endif
}
inline void shortId(char *out,size_t n,const char *prefix,const uint8_t *id){
  snprintf(out,n,"%s-%02X%02X%02X",prefix,id[0],id[1],id[2]);
}
struct BridgeProof {
  uint8_t device[16]{}, key[32]{}, challenge[16]{}, candidate[32]{}, tag[3]{}, proposed[3]{};
  uint8_t receipt[32]{}, session[32]{};
  bool bound=false, pending=false, verified=false, window=false;
  uint32_t openedAt=0, counter=0;
  bool fingerprint(const uint8_t *secret,uint8_t *dest) const {
    uint8_t message[23]={'D','O','T','2','/','i','d'},hash[32];
    memcpy(message+7,device,16);
    if(!digest(secret,message,sizeof(message),hash))return false;
    memcpy(dest,hash,3);return true;
  }
  void cancel(){
    window=pending=false;memset(candidate,0,32);memset(proposed,0,3);
  }
  void expire(uint32_t now){if(window && now-openedAt>=60000)cancel();}
  void resetSession(){
    verified=false;counter=0;memset(session,0,32);memset(receipt,0,32);
  }
  void reset(const uint8_t *random){
    cancel();resetSession();memcpy(challenge,random,16);
  }
  void open(uint32_t now,const uint8_t *random){reset(random);window=true;openedAt=now;}
  bool propose(const uint8_t *p,uint32_t now){
    expire(now);
    if(!window || pending || p[0]!='B' || !sameProof(p+1,challenge,16))return false;
    if(!fingerprint(p+17,proposed))return false;
    memcpy(candidate,p+17,32);pending=true;return true;
  }
  // Commit only after the local Enter key and a successful NVS write.
  void commit(const uint8_t *random){
    memcpy(key,candidate,32);memcpy(tag,proposed,3);bound=true;reset(random);
  }
  bool authenticate(const uint8_t *p,const uint8_t *next){
    if(!bound || window || p[0]!='A')return false;
    uint8_t message[53]={'D','O','T','2','A'},hash[32],newSession[32];
    memcpy(message+5,device,16);memcpy(message+21,challenge,16);memcpy(message+37,p+1,16);
    if(!digest(key,message,sizeof(message),hash) || !sameProof(hash,p+17,32))return false;
    message[4]='S';if(!digest(key,message,sizeof(message),newSession))return false;
    message[4]='D';if(!digest(key,message,sizeof(message),receipt))return false;
    memcpy(session,newSession,32);memcpy(challenge,next,16);counter=0;verified=true;return true;
  }
  // control = original 12-byte header + LE counter + first 16 HMAC bytes.
  bool accept(const uint8_t *p,size_t n){
    if(!verified || n!=32 || p[0]!=1 || get32(p+12)<=counter)return false;
    uint8_t hash[32];
    if(!digest(session,p,16,hash) || !sameProof(hash,p+16,16))return false;
    counter=get32(p+12);return true;
  }
  void status(uint8_t *out,bool ready) const {
    memcpy(out,"DOT2",4);out[4]=bound|(window<<1)|(pending<<2)|(verified<<3)|(ready<<4);
    memcpy(out+5,device,16);memcpy(out+21,challenge,16);
    memcpy(out+37,pending?proposed:tag,3);memcpy(out+40,receipt,32);
  }
};
}

