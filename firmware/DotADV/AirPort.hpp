#pragma once
#if defined(ARDUINO) && defined(FOVEA_DIRECT)
#include "AirShared.hpp"
#include "Clock.hpp"
#include "CardStorage.hpp"
#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_sntp.h>
#include <mbedtls/base64.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <Preferences.h>
#include <atomic>

namespace dot::air {
// A Wi-Fi update can borrow a station already waiting for SNTP. Only the
// worker that started the client stops it when its job is done.
inline bool startNetworkClock(){
  if(validUTC(time(nullptr)) || esp_sntp_enabled())return false;
  configTime(0,0,"pool.ntp.org","time.cloudflare.com");
  return true;
}
struct Digest {
  mbedtls_sha256_context ctx{};
  Digest(){mbedtls_sha256_init(&ctx);}
  ~Digest(){mbedtls_sha256_free(&ctx);}
  bool begin(){return mbedtls_sha256_starts(&ctx,0)==0;}
  bool add(const void *ptr,size_t n){return mbedtls_sha256_update(&ctx,(const uint8_t*)ptr,n)==0;}
  bool finish(uint8_t out[32]){return mbedtls_sha256_finish(&ctx,out)==0;}
  bool equal(const uint8_t expected[32]){
    uint8_t actual[32];
    return finish(actual)&&!memcmp(actual,expected,sizeof(actual));
  }
};
struct Verifier {
  static constexpr uint8_t pub[]=FOVEA_OTA_KEY;
  bool keyID(const uint8_t *v)const{
    uint8_t id[32];
    return mbedtls_sha256(pub,sizeof(pub),id,0)==0&&!memcmp(id,v,8);
  }
  bool channel(const char *body,size_t n,const char *encoded,size_t count)const{
    uint8_t sig[72],canonical[97],hash[32];
    size_t len=0,chars=0;
    Digest sha;
    if(mbedtls_base64_decode(sig,sizeof(sig),&len,(const uint8_t*)encoded,count)||len<8||
       mbedtls_base64_encode(canonical,sizeof(canonical),&chars,sig,len)||chars!=count||
       memcmp(canonical,encoded,count)||!sha.begin()||!sha.add(domain,sizeof(domain))||
       !sha.add(body,n)||!sha.finish(hash))return false;
    mbedtls_pk_context key;mbedtls_pk_init(&key);
    bool ok=mbedtls_pk_parse_public_key(&key,pub,sizeof(pub))==0&&
      mbedtls_pk_verify(&key,MBEDTLS_MD_SHA256,hash,sizeof(hash),sig,len)==0;
    mbedtls_pk_free(&key);return ok;
  }
};

struct Port:Verifier {
  using Hash=Digest;
  card::Volume volume{};
  sdmmc_cid_t expected{};
  uint32_t lastProbe=0;
  char temp[56]{};
  int fd=-1;
  bool created=false,wifi=false,clockStarted=false;
  esp_http_client_handle_t client=nullptr;
  Gate gate()const{
    return {shared.settings.mode,!shared.cancel.load(),shared.power.load(),shared.settings.complete()};
  }
  uint32_t now()const{return millis();}
  void progress(Stage s,uint32_t pos,uint32_t size){
    if(s==Stage::Ask||s==Stage::Countdown)return; // publish after the version is ready
    shared.progress(s,pos,size);
  }
  bool poll(){
    if(shared.cancel.load()||!shared.power.load()||!volume.card)return false;
    if(now()-lastProbe>=1000){
      lastProbe=now();
      uint8_t sector[512];
      if(volume.card->csd.sector_size!=sizeof(sector)||
         sdmmc_read_sectors(volume.card,sector,0,1)!=ESP_OK)return false;
    }
    return true;
  }
  bool sameCard(){
    // Reinitialize the card and compare the CID before each operation.
    if(fd!=-1||!volume.card||!volume.close()||volume.mount()!=card::Ok)return false;
    return card::sameCard(volume.card->cid,expected);
  }
  bool closeFile(){
    if(fd<0)return true;
    int f=fd;fd=-1;return ::close(f)==0;
  }
  void release(){
    closeFile();
    if(created&&sameCard())unlink(temp);
    created=false;volume.close();
  }
  Result acquire(uint32_t minimum){
    auto mounted=volume.mount();
    if(mounted!=card::Ok)return mounted==card::Busy?Result::Busy:Result::NoCard;
    expected=volume.card->cid;
    uint64_t total=0,available=0;
    if(!expected.serial||esp_vfs_fat_info(volume.root,&total,&available)!=ESP_OK)return Result::NoCard;
    if(available<minimum)return Result::Full;
    constexpr const char *dir="/advcard/ADVOTA";
    if(mkdir(dir,0700)&&errno!=EEXIST)return Result::ReadOnly;
    snprintf(temp,sizeof(temp),"%s/%08lx.tmp",dir,(unsigned long)esp_random());
    fd=open(temp,O_WRONLY|O_CREAT|O_EXCL,0600);
    if(fd<0)return errno==ENOSPC?Result::Full:Result::ReadOnly;
    created=true;
    uint8_t verify=0;
    if(!append((const uint8_t*)"A",1)||!flush()||!reopen(1)||!read(&verify,1)||
       verify!='A'||!finishRead())return Result::ReadOnly;
    if(!sameCard())return Result::Changed;
    if(unlink(temp))return Result::ReadOnly;
    created=false;return Result::Ready;
  }
  bool create(uint32_t){
    fd=open(temp,O_WRONLY|O_CREAT|O_EXCL,0600);
    created=fd>=0;return created;
  }
  bool append(const uint8_t *p,size_t n){return fd>=0&&::write(fd,p,n)==ssize_t(n);}
  bool flush(){return !fsync(fd)&&closeFile();}
  bool reopen(uint32_t length){
    struct stat st{};
    if(!created||fd>=0||stat(temp,&st)||!S_ISREG(st.st_mode)||st.st_size!=off_t(length))return false;
    fd=open(temp,O_RDONLY);return fd>=0;
  }
  bool read(uint8_t *p,size_t n){return fd>=0&&::read(fd,p,n)==ssize_t(n);}
  bool finishRead(){uint8_t c;return ::read(fd,&c,1)==0&&closeFile();}
  bool connect(){
    if(!poll())return false;
    WiFi.persistent(false);
    // A manually joined station belongs to file transfer. Borrow it for
    // the signed check, and only power down a station opened by this job.
    wifi=WiFi.status()!=WL_CONNECTED||WiFi.SSID()!=shared.settings.ssid;
    if(wifi){
      if(!WiFi.mode(WIFI_STA))return false;
      WiFi.setAutoReconnect(false);
      if(!poll())return false;
      WiFi.begin(shared.settings.ssid,shared.settings.pass);
    }
    uint32_t start=now();
    while(WiFi.status()!=WL_CONNECTED){
      if(!poll()||now()-start>15000)return false;
      delay(120);
    }
    if(!poll())return false;
    if(!validUTC(time(nullptr))){
      clockStarted=startNetworkClock();
      while(!validUTC(time(nullptr))){
        if(!poll()||now()-start>25000)return false;
        delay(120);
      }
    }
    return poll();
  }
  void disconnect(){
    if(client){esp_http_client_cleanup(client);client=nullptr;}
    if(clockStarted){esp_sntp_stop();clockStarted=false;}
    if(wifi){WiFi.disconnect(true,false);WiFi.mode(WIFI_OFF);wifi=false;}
  }
  int get(const char *path){
    char url[240];
    if(!poll()||!wifi||client||snprintf(url,sizeof(url),"https://%s/%s",shared.settings.origin,path)>=int(sizeof(url)))return -1;
    esp_http_client_config_t cfg{};
    cfg.url=url;cfg.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.disable_auto_redirect=true;cfg.timeout_ms=5000;
    cfg.buffer_size=2048;cfg.buffer_size_tx=768;
    client=esp_http_client_init(&cfg);
    if(!client||!poll()||esp_http_client_open(client,0)!=ESP_OK)return -1;
    auto len=esp_http_client_fetch_headers(client);
    if(esp_http_client_get_status_code(client)!=200||len<=0||len>int64_t(slotBytes+headerBytes)||
       esp_http_client_is_chunked_response(client))return -1;
    return int(len);
  }
  bool receive(uint8_t *dst,size_t size){
    while(size&&poll()){
      int got=esp_http_client_read(client,(char*)dst,size);
      if(got<=0||size_t(got)>size)return false;
      dst+=got;size-=got;
    }
    return size==0;
  }
  bool endResponse(){
    bool ok=client&&esp_http_client_is_complete_data_received(client);
    if(client){esp_http_client_cleanup(client);client=nullptr;}
    return ok;
  }
  bool remember(uint32_t build){
    Preferences prefs;
    if(!prefs.begin("adv-wifi",false))return false;
    bool ok=prefs.putUInt("pending",build)==sizeof(build)&&prefs.getUInt("pending",0)==build;
    prefs.end();
    if(ok)shared.failedBuild=build;
    return ok;
  }
};
} // namespace dot::air
#endif
