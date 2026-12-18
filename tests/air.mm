// Host verifier uses Apple's independent implementation of P-256 and SHA-256.
// The network, SD slot, flash, clock and reboot are private test doubles.
#import <Foundation/Foundation.h>
#import <Security/Security.h>
#include <CommonCrypto/CommonDigest.h>
#include <cassert>
#include <fstream>
#include <vector>
#include <string>
#include "AirUpdate.hpp"
using namespace dot::air;
using Bytes=std::vector<uint8_t>;

Bytes load(const char *file){
  std::ifstream f(file,std::ios::binary);assert(f);
  return Bytes(std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>());
}
struct SHA {
  CC_SHA256_CTX ctx;
  bool begin(){return CC_SHA256_Init(&ctx);}
  bool add(const void *p,size_t n){return CC_SHA256_Update(&ctx,p,CC_LONG(n));}
  bool equal(const uint8_t *expected){
    uint8_t digest[32];return CC_SHA256_Final(digest,&ctx)&&!memcmp(digest,expected,32);
  }
};
struct Crypto {
  SecKeyRef pub;
  uint8_t fingerprint[32]{};
  explicit Crypto(const Bytes &der){
    assert(der.size()==91&&der[26]==4);
    CC_SHA256(der.data(),CC_LONG(der.size()),fingerprint);
    NSDictionary *attrs=@{(__bridge NSString*)kSecAttrKeyType:(__bridge id)kSecAttrKeyTypeECSECPrimeRandom,
                         (__bridge NSString*)kSecAttrKeyClass:(__bridge id)kSecAttrKeyClassPublic};
    NSData *point=[NSData dataWithBytes:der.data()+26 length:65];
    pub=SecKeyCreateWithData((__bridge CFDataRef)point,(__bridge CFDictionaryRef)attrs,nullptr);
    assert(pub);
  }
  ~Crypto(){CFRelease(pub);}
  bool verify(NSData *plain,NSData *sig){
    return sig&&SecKeyVerifySignature(pub,kSecKeyAlgorithmECDSASignatureMessageX962SHA256,
          (__bridge CFDataRef)plain,(__bridge CFDataRef)sig,nullptr);
  }
  bool channel(const char *data,size_t count,const char *text,size_t n){
    NSMutableData *message=[NSMutableData dataWithBytes:domain length:sizeof(domain)];
    [message appendBytes:data length:count];
    NSData *b64=[NSData dataWithBytes:text length:n];
    NSData *sig=[[NSData alloc] initWithBase64EncodedData:b64 options:0];
    return [[sig base64EncodedDataWithOptions:0] isEqualToData:b64]&&verify(message,sig);
  }
  bool keyID(const uint8_t *value)const{return !memcmp(fingerprint,value,8);}
  bool check(const uint8_t *header){
    return verify([NSData dataWithBytes:header length:52],[NSData dataWithBytes:header+53 length:header[52]]);
  }
};
struct Fixture {
  using Hash=SHA;
  Crypto &keys;
  const Bytes &manifest,&packet;
  std::string name;
  Gate policy{Mode::Ask,true,true,true};
  Result media=Result::Ready;
  uint32_t clock=10,remembered=0;
  Stage stage=Stage::Idle,interrupt=Stage::Idle;
  bool mounted=false,wifi=false,removed=false,committed=false,aborted=false,damage=false,lostPower=false;
  size_t mounts=0,attempts=0,gets=0,begins=0,pos=0,cursor=0;
  const Bytes *stream=nullptr;
  Bytes file,slot;
  Hash flash;
  Fixture(Crypto &k,const Bytes &m,const Bytes &p,std::string path):keys(k),manifest(m),packet(p),name(path){}
  Gate gate()const{return policy;}
  uint32_t now()const{return clock;}
  void progress(Stage s,uint32_t cur,uint32_t total){
    assert(cur<=total);stage=s;
    if(stage==interrupt)policy.idle=false;
    if(stage==Stage::Write&&lostPower)policy.power=false;
    if(stage==Stage::Write||stage==Stage::Ask||stage==Stage::Countdown||stage==Stage::Verify)assert(!wifi);
  }
  bool poll()const{return policy.check()==Result::Ready&&mounted&&!removed;}
  bool sameCard()const{return mounted&&!removed;}
  bool keyID(const uint8_t *v){return keys.keyID(v);}
  bool channel(const char *p,size_t n,const char *s,size_t l){return keys.channel(p,n,s,l);}
  Result acquire(uint32_t space){
    assert(!wifi&&space>slotBytes);++mounts;mounted=media==Result::Ready;return media;
  }
  void release(){mounted=false;file.clear();}
  bool connect(){assert(poll());++attempts;wifi=true;return true;}
  void disconnect(){wifi=false;}
  int get(const char *path){
    assert(poll()&&wifi);
    assert((gets==0&&!strcmp(path,"tested.json"))||(gets==1&&path==name));
    stream=gets++?&packet:&manifest;pos=0;return int(stream->size());
  }
  bool receive(uint8_t *dst,size_t n){
    assert(wifi&&stream);if(pos+n>stream->size())return false;
    memcpy(dst,stream->data()+pos,n);pos+=n;return true;
  }
  bool endResponse()const{return pos==stream->size();}
  bool create(size_t){assert(mounted);file.clear();return true;}
  bool append(const uint8_t *p,size_t n){file.insert(file.end(),p,p+n);return true;}
  bool flush(){return !wifi;}
  bool reopen(size_t n){cursor=0;return mounted&&file.size()==n;}
  bool read(uint8_t *dst,size_t n){
    if(cursor+n>file.size())return false;
    memcpy(dst,file.data()+cursor,n);cursor+=n;return true;
  }
  bool finishRead()const{return cursor==file.size();}
  bool check(const uint8_t *h){return keys.check(h);}
  bool begin(uint32_t){assert(!wifi&&mounted);++begins;slot.clear();return true;}
  bool write(const uint8_t *p,size_t n){slot.insert(slot.end(),p,p+n);return true;}
  bool finish(){if(damage)slot.back()^=1;return flash.begin();}
  bool read(uint32_t offset,uint32_t n){return flash.add(slot.data()+offset,n);}
  bool remember(uint32_t b){remembered=b;return true;}
  bool commit(const uint8_t *expected){assert(remembered);return committed=flash.equal(expected);}
  void abort(){aborted=true;}
};

int main(int argc,char **argv){
  @autoreleasepool {
    assert(argc>=6);
    Crypto keys(load(argv[1]));
    auto manifest=load(argv[2]),packet=load(argv[3]);
    std::string name=argv[4];
    auto decode=[&](const Bytes &b,Release &r){
      return parse(reinterpret_cast<const char*>(b.data()),b.size(),keys,r);
    };
    Release r;
    assert(decode(manifest,r));
    char path[72];assert(r.path(path,sizeof(path))&&path==name);
    for(int i=5;i<argc;i++){Release invalid;assert(!decode(load(argv[i]),invalid));}
    for(size_t i=0;i<manifest.size();++i){
      Release bad;
      assert(!parse(reinterpret_cast<const char*>(manifest.data()),i,keys,bad));
    }
    for(int i=0;i<6;i++){
      Fixture f(keys,manifest,packet,name);
      if(i==0)f.policy.mode=Mode::Off;
      if(i==1)f.policy.configured=false;
      if(i==2)f.policy.idle=false;
      if(i==3)f.policy.power=false;
      if(i==4)f.policy.mode=Mode(99);
      if(i==5)f.policy={};
      Process<Fixture> job(f);
      assert(job.fetch(f,1,0)!=Result::Ready&&!f.mounts&&!f.attempts&&!f.gets&&!f.begins);
    }
    for(auto e:{Result::NoCard,Result::ReadOnly,Result::Full,Result::Busy}){
      Fixture f(keys,manifest,packet,name);f.media=e;Process<Fixture> job(f);
      assert(job.fetch(f,1,0)==e&&f.mounts==1&&!f.attempts&&!f.gets&&!f.begins);
    }
    for(int i=0;i<2;i++){
      Fixture f(keys,manifest,packet,name);Process<Fixture> job(f);
      assert(job.fetch(f,i?1:r.build,i?r.build:0)==(i?Result::FailedBefore:Result::Current));
      assert(f.gets==1&&!f.wifi&&!f.mounted&&!f.begins);
    }
    for(auto i:{0,1,2,3,4}){
      Bytes bad=packet;
      if(i==0)bad.pop_back();
      if(i==1)bad[53]^=1;
      if(i==2)bad[8]^=1;
      if(i==3)bad.back()^=1;
      if(i==4)bad.push_back(0);
      Fixture f(keys,manifest,bad,name);Process<Fixture> job(f);
      assert(job.fetch(f,1,0)!=Result::Ready&&!f.mounted&&!f.wifi&&!f.begins);
    }
    for(int i=0;i<12;i++){
      Fixture f(keys,manifest,packet,name);Process<Fixture> job(f);
      if(i==0)f.interrupt=Stage::Download;
      if(i==1)f.interrupt=Stage::ReadBack;
      if(i==2)f.interrupt=Stage::Write;
      if(i==3)f.interrupt=Stage::Verify;
      if(i==4)f.lostPower=true;
      if(i==5)f.damage=true;
      if(i==10)f.policy.mode=Mode::Automatic;
      auto status=job.fetch(f,1,0);
      if(i>=2){
        assert(status==Result::Ready&&f.gets==2&&!f.wifi&&!f.begins);
        assert(job.install(f,false,false)==Result::Busy&&!f.begins);
        if(i==6)f.clock+=approvalMs;
        if(i==7)f.removed=true;
        if(i==8)f.file.back()^=1;
        if(i==9)f.policy.mode=Mode::Off;
        if(i==11)f.file[53]^=1;
        status=job.install(f,true,i==10);
      }
      assert(status!=Result::Ready&&status!=Result::Busy&&!f.committed&&!f.mounted&&!f.wifi);
      assert(!f.begins||f.aborted);
      assert(job.install(f,true,false)==Result::Disabled);
    }
    for(auto mode:{Mode::Ask,Mode::Automatic}){
      Fixture f(keys,manifest,packet,name);Process<Fixture> job(f);
      f.policy.mode=mode;f.clock=0xfffffff0;
      assert(job.install(f,true,false)==Result::Disabled);
      assert(job.fetch(f,1,0)==Result::Ready&&f.gets==2&&!f.wifi);
      assert(job.fetch(f,1,0)==Result::Busy);
      f.clock+=countdownMs-1;
      assert(job.install(f,false,false)==Result::Busy&&!f.begins);
      f.clock++;
      assert(job.install(f,mode==Mode::Ask,false)==Result::Ready);
      assert(!f.mounted&&!f.wifi&&f.committed&&f.remembered==r.build&&f.begins==1);
      assert(f.slot==Bytes(packet.begin()+headerBytes,packet.end()));
      assert(job.install(f,true,false)==Result::Disabled);
    }
    printf("PASS tested build %u, %u bytes: P-256, SD and Wi-Fi gates, recheck, cancel, power, corrupt card/flash, ask and automatic\n",
      r.build,r.length);
  }
}
