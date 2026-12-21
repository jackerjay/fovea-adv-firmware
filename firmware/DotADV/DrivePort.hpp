#pragma once
#if defined(FOVEA_TEST_DRIVE) || (defined(ARDUINO) && defined(FOVEA_DIRECT))
#define FOVEA_DRIVE 1
#include "DriveFiles.hpp"
#ifndef FOVEA_TEST_DRIVE
#include <mbedtls/gcm.h>
#endif
#include <mutex>
#include <new>
namespace dot::air { inline bool save(const Settings&,bool); }
namespace dot::drive {
constexpr uint16_t port=38419;
constexpr int pageID=17;
struct Disk {
  card::Volume volume;
  const char *root=card::Volume::root;
  sdmmc_cid_t expected{};
  Code mount(bool select){
    Code c=Code(volume.mount());
    if(c!=OK)return c;
    if(select)expected=volume.card->cid;
    return card::sameCard(expected,volume.card->cid)?OK:Changed;
  }
  bool capacity(uint64_t &total,uint64_t &free){
    return esp_vfs_fat_info(root,&total,&free)==ESP_OK;
  }
  uint32_t random(){return esp_random();}
  bool present(){
    auto *sd=volume.card;
    return sd&&card::sameCard(expected,sd->cid);
  }
  bool close(){return volume.close();}
};
// One GCM key per handshake. A new challenge from each side prevents replay
// even if an untrusted TCP peer repeats a previous device nonce.
struct Session {
  uint8_t key[32]{};
  uint32_t seq=0;
  bool live=false;
  void clear(){card::wipe(key,32);live=false;seq=0;}
  bool begin(const uint8_t *root,const uint8_t *host,uint8_t *out,bool tcp){
    clear();
    uint8_t salt[33]={uint8_t(tcp)};
    memcpy(salt+1,host,16);esp_fill_random(out,16);memcpy(salt+17,out,16);
    return live=digest(root,salt,sizeof(salt),key);
  }
  bool crypt(bool sending,uint8_t *data,size_t n,uint8_t *out){
    if(!live||(!sending&&++seq==0))return false;
    uint8_t iv[12]={uint8_t(sending)};
    put32(iv+8,seq);
    mbedtls_gcm_context ctx;mbedtls_gcm_init(&ctx);
    int e=mbedtls_gcm_setkey(&ctx,MBEDTLS_CIPHER_ID_AES,key,256);
    if(!e)e=sending?mbedtls_gcm_crypt_and_tag(&ctx,MBEDTLS_GCM_ENCRYPT,n,iv,12,nullptr,0,data,out,16,out+n):
      mbedtls_gcm_auth_decrypt(&ctx,n,iv,12,nullptr,0,data+n,16,data,out);
    mbedtls_gcm_free(&ctx);
    if(e)clear();
    return !e;
  }
};

struct Remote {
  uint8_t frame[sealed]{},text[sealed]{};
  Session session;
  size_t rx=0,tx=0,offset=0;
  void reset(){
    session.clear();rx=tx=offset=0;
    card::wipe(text,sizeof(text));card::wipe(frame,sizeof(frame));
  }
};
struct Manager {
  // Main loop never waits for FAT, packets, or association.
  std::atomic<bool> activity{false};
  std::atomic<bool> permitted{false},busy{false},ejected{false},revoke{false};
  std::atomic<uint32_t> epoch{1},usbEpoch{1};
  std::atomic<int> usb{0},local{0}; // idle, queued, response
  std::mutex auth;
  uint8_t key[32]{},root[32]{};
  bool accepted=false,online=false;
  uint32_t current=0,serial=0,ticket=0,touched=0,received=0;
  uint8_t request[199]{},reply[464]{},localIn[100]{},localOut[640]{};
  size_t length=0,count=0,localLen=0,localCount=0;
  TaskHandle_t worker=nullptr;
  // Only the worker knows when the last file has been closed. Hand off
  // ownership between requests, never in a mount, copy or Wi-Fi transaction.
  bool restore=false; // set before starting the worker on an EXT0 wake only
  std::atomic<int> parking{0}; // running, requested, parked
  void resumeWork(){if(parking.load())parking=0;}
  bool acknowledgePark(){
    if(parking!=1||files.open()||usb.load()||local.load()||restore)return false;
    // Do not truncate an in-flight fragmented USB request/reply.
    if(!lan&&wire&&(wire->rx||wire->offset<wire->tx)&&millis()-touched<=6000)return false;
    int expected=1;
    return parking.compare_exchange_strong(expected,2);
  }
  bool park(){
    if(!worker)return true;
    if(usb.load()||local.load()){resumeWork();return false;}
    int expected=0;
    if(parking.compare_exchange_strong(expected,1))xTaskNotifyGive(worker);
    return parking.load()==2;
  }
  Remote *wire=nullptr;
  Files<Disk> files;
  WiFiServer server{port,1};
  WiFiClient client;
  bool listening=false,lan=false;
#ifndef FOVEA_TEST_DRIVE
  std::atomic<bool> clockStarted{false};
  uint32_t clockAt=0,clockCheck=0;
  void stopClock(){
    if(clockStarted.exchange(false))esp_sntp_stop();
  }
  void pollClock(){
    if(!clockStarted || air::shared.running() || millis()-clockCheck<250)return;
    clockCheck=millis();
    if(validUTC(time(nullptr)) || clockCheck-clockAt>=25000 || WiFi.status()!=WL_CONNECTED)stopClock();
  }
#endif
  // Disable new remote work before a conflicting job checks ownership.
  bool pause(){permitted=false;return !busy.load()&&local.load()!=1&&usb.load()!=1;}
  void detach(){++usbEpoch;}
  void sync(const BridgeProof &link){
    std::lock_guard<std::mutex> lock(auth);
    if(accepted==link.verified&&(!accepted||sameProof(root,link.session,32)))return;
    accepted=link.verified;
    card::wipe(root,32);card::wipe(key,32);
    if(accepted){
      memcpy(root,link.session,32);
      accepted=digest(root,(const uint8_t*)"Fovea/Drive/1",13,key);
    }
    ++epoch;
  }
  bool start(){
    if(!worker){
      if(!wire)wire=new(std::nothrow) Remote;
      if(!wire||xTaskCreate(run,"adv-files",12288,this,1,&worker)!=pdPASS){
        delete wire;wire=nullptr;return false;
      }
    }
    return true;
  }
  void restoreLink(){
    const auto &s=air::shared.settings;
    if(worker||!s.valid()||!s.ssid[0]||strlen(s.pass)<8)return;
    restore=true;busy=true;
    if(!start()){restore=false;busy=false;}
  }
  bool submit(const uint8_t *p,size_t n){
    if(!n||n>sizeof(request)||usb.load()||!start())return false;
    memcpy(request,p,n);length=n;ticket=usbEpoch.load();
    usb=1;xTaskNotifyGive(worker);return true;
  }
  bool onDevice(const uint8_t *p,size_t n){
    if(!n||n>sizeof(localIn)||local.load()||!start())return false;
    memcpy(localIn,p,n);localLen=n;
    local=1;xTaskNotifyGive(worker);return true;
  }
  void closeClient(){
    client.stop();lan=false;wire->reset();files.cancel();
  }
  void disconnect(){
#ifndef FOVEA_TEST_DRIVE
    stopClock();
#endif
    if(listening)server.end();
    listening=false;
    WiFi.disconnect(true,false);WiFi.mode(WIFI_OFF);
  }
  bool station(){
    WiFi.persistent(false);
    if(!WiFi.mode(WIFI_STA))return false;
    WiFi.setAutoReconnect(false);return true;
  }
  size_t status(uint8_t *out){
    auto &s=air::shared.settings;
    bool up=WiFi.status()==WL_CONNECTED;
    out[0]=OK;out[1]=up;out[2]=s.ssid[0]&&s.pass[0];out[3]=uint8_t(s.mode);
    IPAddress ip=up?WiFi.localIP():IPAddress(0,0,0,0);
    for(int i=0;i<4;i++)out[4+i]=ip[i];
    size_t n=strlen(s.ssid);out[8]=n;memcpy(out+9,s.ssid,n);
    memcpy(out+9+n,s.origin,strlen(s.origin));
    return 9+n+strlen(s.origin);
  }
  size_t scan(uint8_t *out){
    const bool off=WiFi.getMode()==WIFI_OFF;
    int found=station()?WiFi.scanNetworks(false,false,false,250):-1;
    size_t used=1;
    out[0]=found<0?Failed:OK;
    for(int i=0;i<found&&used+34<=sizeof(localOut);++i){
      auto name=WiFi.SSID(i);
      if(!name.length()||name.length()>32||WiFi.encryptionType(i)==WIFI_AUTH_OPEN)continue;
      char label[33]{};memcpy(label,name.c_str(),name.length());
      if(!air::networkName(label)||strlen(label)!=name.length())continue;
      bool seen=false;
      for(size_t j=1;j<used;j+=2+out[j])
        if(out[j]==name.length()&&!memcmp(out+j+2,name.c_str(),name.length()))seen=true;
      if(seen)continue;
      out[used++]=name.length();out[used++]=uint8_t(WiFi.RSSI(i));
      memcpy(out+used,name.c_str(),name.length());used+=name.length();
    }
    WiFi.scanDelete();if(off)WiFi.mode(WIFI_OFF);
    return used;
  }
  Code network(uint8_t cmd,const uint8_t *p,size_t n,air::Settings &s,bool localUser){
    if(cmd==Leave&&!n){disconnect();return OK;}
    if(cmd==Forget&&!n){disconnect();return air::save(air::Settings{},true)?OK:IO;}
    if(cmd==Channel&&n>=1&&p[0]<=1&&n<=sizeof(s.origin)){
      if(n>1){
        if(memchr(p+1,0,n-1))return Invalid;
        memset(s.origin,0,sizeof(s.origin));memcpy(s.origin,p+1,n-1);
        if(!air::source(s.origin))return Invalid;
      }
      s.mode=p[0]?air::Mode::Ask:air::Mode::Off;
      return air::save(s,false)?OK:Invalid;
    }
    if(cmd==Join){
      if(!n||!p[0]||p[0]>32||n<9u+p[0]||n>64u+p[0]||memchr(p+1,0,n-1))return Invalid;
      memset(s.ssid,0,sizeof(s.ssid));memset(s.pass,0,sizeof(s.pass));
      memcpy(s.ssid,p+1,p[0]);memcpy(s.pass,p+1+p[0],n-1-p[0]);s.mode=air::Mode::Off;
    }else if(cmd!=Rejoin||n)return Invalid;
    if(!s.valid()||!s.ssid[0]||strlen(s.pass)<8)return Invalid;
    disconnect();
    if(!station())return Failed;
    WiFi.begin(s.ssid,s.pass);
    uint32_t t=millis();
    while(WiFi.status()!=WL_CONNECTED){
      if(millis()-t>=15000||(!localUser&&(current!=epoch.load()||serial!=usbEpoch.load()))){
        disconnect();return Offline;
      }
      delay(80);
    }
    if(!localUser&&(current!=epoch.load()||serial!=usbEpoch.load())){disconnect();return Stale;}
    if(cmd==Join&&!air::save(s,false)){disconnect();return IO;}
#ifndef FOVEA_TEST_DRIVE
    // Only after an explicit join. Never turn the radio on just for time.
    clockStarted=air::startNetworkClock();
    clockAt=millis();
#endif
    return OK;
  }
  size_t handle(const uint8_t *p,size_t n,uint8_t *out,bool device=false){
    activity=true;
    if(!n){out[0]=Invalid;return 1;}
    uint8_t op=*p;
    if(op>=Mount){
      if(op==Mount)ejected=false;
      if(ejected){out[0]=Missing;return 1;}
      if(op==Eject){
        if(files.open()||n!=5||!files.token||get32(p+1)!=files.token){out[0]=Stale;return 1;}
        files.token=0;ejected=true;revoke=true;out[0]=OK;return 1;
      }
      return files.request(p,n,out);
    }
    if(files.open()){out[0]=Busy;return 1;}
    if(op==Status&&n==1)return status(out);
    // Changing network, credentials or firmware channel requires USB or the device.
    if(lan&&!device){out[0]=Locked;return 1;}
    if(op==Scan&&n==1)return scan(out);
    auto s=air::shared.settings;
    out[0]=network(op,p+1,n-1,s,device);
    card::wipe(&s,sizeof(s));
    return out[0]==OK?status(out):1;
  }
  bool hello(const uint8_t *host,uint8_t *nonce,bool tcp){
    wire->reset();
    std::lock_guard<std::mutex> lock(auth);
    return accepted&&current==epoch.load()&&wire->session.begin(key,host,nonce,tcp);
  }
  bool execute(){
    auto &r=*wire;
    if(r.rx<=16||!r.session.crypt(false,r.frame,r.rx-16,r.text))return false;
    if(current!=epoch.load()||!permitted||(!lan&&serial!=usbEpoch.load()))return false;
    size_t n=handle(r.text,r.rx-16,r.frame);
    card::wipe(r.text,sizeof(r.text));
    bool ok=r.session.crypt(true,r.frame,n,r.text);
    card::wipe(r.frame,sizeof(r.frame));
    r.tx=n+16;r.rx=r.offset=0;
    return ok;
  }
  bool packet(){
    auto &r=*wire;
    const uint8_t flag=request[0];
    count=1;reply[0]=0xff;
    if(lan||ticket!=serial)return false;
    if(flag==0&&length==17){
      files.cancel();
      if(!hello(request+1,reply+1,false))return false;
      count=17;reply[0]=0;return true;
    }
    if(!r.session.live)return false;
    if(flag==3){
      if(length!=1||r.offset>=r.tx)return false;
    }else{
      if((flag!=1&&flag!=2)||length<2||r.offset!=r.tx||r.rx+length-1>sealed)return false;
      memcpy(r.frame+r.rx,request+1,length-1);r.rx+=length-1;
      if(flag==1){reply[0]=1;return true;}
      if(!execute())return false;
    }
    size_t n=std::min(sizeof(reply)-1,r.tx-r.offset);
    memcpy(reply+1,r.text+r.offset,n);r.offset+=n;
    reply[0]=r.offset==r.tx?2:1;count=1+n;return true;
  }
  bool readAll(uint8_t *dst,size_t n){
    uint32_t t=millis();
    while(n){
      if(millis()-t>2000||!permitted||current!=epoch.load()||!client.connected())return false;
      int k=client.read(dst,n);
      if(k<=0){delay(2);continue;}
      dst+=k;n-=k;
    }
    return true;
  }
  void tcp(){
    if(!online||WiFi.status()!=WL_CONNECTED){
      if(listening){server.end();listening=false;}
      if(lan)closeClient();
      return;
    }
    if(!listening){server.begin();server.setNoDelay(true);listening=true;}
    if(!lan){
      if(files.open()||usb.load()||!server.hasClient())return;
      client=server.accept();if(!client)return;
      lan=true;received=millis();
      uint8_t h[20]{};
      if(!readAll(h,20)||memcmp(h,"FAD1",4)||!hello(h+4,h+4,true)||client.write(h,20)!=20)closeClient();
      return;
    }
    if(!client.connected()||millis()-received>6000){closeClient();return;}
    if(!client.available())return;
    auto &r=*wire;
    uint8_t head[2];
    if(!readAll(head,2)||(r.rx=get16(head))>sealed||!readAll(r.frame,r.rx)||!execute()){closeClient();return;}
    put16(head,r.tx);
    if(client.write(head,2)!=2||client.write(r.text,r.tx)!=r.tx)closeClient();
    received=millis();
  }
  void step(){
    if(restore){
      restore=false;
      // Same one-shot join as the device menu, never persist or retry here.
      auto s=air::shared.settings;
      network(Rejoin,nullptr,0,s,true);
      card::wipe(&s,sizeof(s));
      return;
    }
    if(current!=epoch.load()){
      closeClient();files.token=0;
      std::lock_guard<std::mutex> lock(auth);
      current=epoch.load();online=accepted;
    }
    if(serial!=usbEpoch.load()){
      serial=usbEpoch.load();
      if(!lan){wire->reset();files.cancel();}
    }
    if(local.load()==1){
      closeClient();
      localCount=handle(localIn,localLen,localOut,true);
      card::wipe(localIn,sizeof(localIn));local=2;
    }else if(usb.load()==1){
      touched=millis();
      if(lan&&!client.connected())closeClient();
      if(!online||!permitted||!packet()){
        if(!lan){files.cancel();wire->reset();}
        reply[0]=0xff;count=1;
      }
      usb=2;
    }else if(permitted){
      if(!lan&&files.open()&&millis()-touched>6000){files.cancel();wire->reset();}
      tcp();
    }else if(lan||files.open()){
      closeClient();
    }
  }
  static void run(void *ptr){
    auto &q=*static_cast<Manager*>(ptr);
    for(;;){
      ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(8));
      if(q.acknowledgePark()){
        while(q.parking==2)ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(8));
        continue;
      }
      q.busy=true;
#ifndef FOVEA_TEST_DRIVE
      // The Wi-Fi menu can stay open while remote file requests are paused.
      q.pollClock();
#endif
      if(q.restore||q.permitted||q.local.load()==1||q.usb.load()==1||q.files.open()||q.lan||
         q.current!=q.epoch.load()||q.serial!=q.usbEpoch.load())q.step();
      q.busy=q.files.open();
    }
  }
};
inline Manager manager;
} // namespace dot::drive
#endif
