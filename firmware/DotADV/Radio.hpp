#pragma once
#include <atomic>
#include <mutex>
#include <Preferences.h>
#include "UsbLink.hpp"
#include "Keys.hpp"
#include "Codec.hpp"
#include "Version.hpp"

namespace dot {
constexpr const char *serviceId="52d60001-3236-4d58-b924-a532bcdd3720";
constexpr const char *messageId="52d60002-3236-4d58-b924-a532bcdd3720";
constexpr const char *streamId ="52d60003-3236-4d58-b924-a532bcdd3720";
constexpr const char *replyId  ="52d60004-3236-4d58-b924-a532bcdd3720";
constexpr const char *capsId   ="52d60005-3236-4d58-b924-a532bcdd3720";
constexpr const char *statusId ="52d60006-3236-4d58-b924-a532bcdd3720";
constexpr const char *proofId  ="52d60007-3236-4d58-b924-a532bcdd3720";
constexpr const char *infoId   ="52d60008-3236-4d58-b924-a532bcdd3720";
struct MatchView {
  bool bound=false, window=false, pending=false, verified=false;
  char host[10]="--";
};
// Report 1: modifiers, reserved byte, six usages. Output report includes LEDs.
static uint8_t hidMap[]={
  0x05,1,0x09,6,0xa1,1,0x85,1,0x05,7,0x19,0xe0,0x29,0xe7,0x15,0,0x25,1,
  0x75,1,0x95,8,0x81,2,0x75,8,0x95,1,0x81,1,
  0x05,8,0x19,1,0x29,5,0x75,1,0x95,5,0x91,2,0x75,3,0x95,1,0x91,1,
  0x05,7,0x19,0,0x29,0x73,0x15,0,0x25,0x73,0x75,8,0x95,6,0x81,0,0xc0
};

struct Radio : NimBLEServerCallbacks, NimBLECharacteristicCallbacks {
  NimBLEServer *server=nullptr;
  NimBLECharacteristic *kbd=nullptr,*event=nullptr,*stream=nullptr;
  NimBLECharacteristic *identity=nullptr,*proof=nullptr,*version=nullptr;
  BridgeProof link;
  Desk desk;
  Wired<USBCDC> wire;
  bool useWire=false;
  NimBLECharacteristic *state=nullptr,*voiceCfg=nullptr,*paths=nullptr,*cfg=nullptr,*receipt=nullptr,*command=nullptr;
  void resetControl(){desk.reset();wire.reset();}
  Preferences prefs;
  bool storageOK=false;
  bool serviceChangeSent=false,suspending=false;
  char name[12]="DOT ADV";
  std::mutex lock;
  using Guard=std::lock_guard<std::mutex>;
  NimBLEHIDDevice *hid=nullptr;
  std::atomic<int> conn{-1}, mtu{23}, pin{-1};
  std::atomic<bool> trusted{false}, keys{false}, events{false}, audio{false};
  std::atomic<uint32_t> opened{0}, pulse{0}, ack{0}, fail{0}, revision{0};
  std::atomic<uint16_t> lastSeq{0};
  bool pairing() const {uint32_t start=opened.load();return start && uint32_t(millis()-start)<60000;}
  bool ready() const {
    uint32_t t=pulse.load();
    return trusted && events && audio && t && uint32_t(millis()-t)<3000 && frameSamples(mtu);
  }
  void identityInit(){
    storageOK=prefs.begin("dotmac",false);
    if(!storageOK || prefs.getBytesLength("device")!=16 || prefs.getBytes("device",link.device,16)!=16){
      esp_fill_random(link.device,16);
      storageOK=storageOK && prefs.putBytes("device",link.device,16)==16;
    }
    shortId(name,sizeof(name),"DOT",link.device);
    if(storageOK && prefs.getBytesLength("bridge")==32 && prefs.getBytes("bridge",link.key,32)==32)
      link.bound=link.fingerprint(link.key,link.tag);
  }
  void clearProof(){
    Guard guard(lock);uint8_t nonce[16];esp_fill_random(nonce,16);link.reset(nonce);resetControl();pulse=0;
  }
  MatchView inspect(){
    Guard guard(lock);link.expire(millis());
    MatchView m{link.bound,link.window,link.pending,link.verified};
    if(link.pending || link.bound)shortId(m.host,sizeof(m.host),"M",link.pending?link.proposed:link.tag);
    return m;
  }
  bool startBinding(){
    Guard guard(lock);
    if(!trusted || !storageOK || conn<0)return false;
    uint8_t nonce[16];esp_fill_random(nonce,16);link.open(millis(),nonce);resetControl();
    pulse=0;return true;
  }
  void cancelBinding(){Guard guard(lock);link.cancel();}
  bool confirmBinding(){
    Guard guard(lock);link.expire(millis());
    if(!trusted || !link.pending || prefs.putBytes("bridge",link.candidate,32)!=32){
      link.cancel();return false;
    }
    uint8_t nonce[16];esp_fill_random(nonce,16);link.commit(nonce);resetControl();pulse=0;return true;
  }
  void advertise(){
    auto adv=NimBLEDevice::getAdvertising();
    if(conn>=0)return;
    if(pairing() || NimBLEDevice::getNumBonds()) {
      if(!adv->isAdvertising())adv->start();
    } else if(adv->isAdvertising()) adv->stop();
  }
  void pair(bool enable) {
    opened=enable?millis():0;pin=-1;
    if(!enable && !trusted && conn>=0)server->disconnect(conn);
    advertise();
  }
  void onConnect(NimBLEServer *s,NimBLEConnInfo &info) override {
    if(conn>=0 || (!pairing() && !NimBLEDevice::isBonded(info.getIdAddress()))) {
      s->disconnect(info);return;
    }
    clearProof();conn=info.getConnHandle();mtu=info.getMTU();
    s->updateConnParams(conn,12,24,0,400);
    NimBLEDevice::startSecurity(conn);
  }
  uint32_t onPassKeyDisplay() override {
    uint32_t code=esp_random()%1000000;
    if(pairing())pin=code;
    return code;
  }
  void onAuthenticationComplete(NimBLEConnInfo &info) override {
    if(conn!=info.getConnHandle())return;
    if(!info.isAuthenticated() || !info.isEncrypted() || !info.isBonded() || info.getSecKeySize()!=16) {
      trusted=false;server->disconnect(info);return;
    }
    mtu=info.getMTU();trusted=true;opened=0;pin=-1;revision++;
    // R2 bonds can cache only the original six DOT2 characteristics. NimBLE's
    // registration-time indication precedes the encrypted reconnect. Announce
    // the change again to the bonded peer, once per boot until the new STATE is read.
    if(storageOK && !serviceChangeSent && prefs.getUChar("gattRev",0)<2){
      serviceChangeSent=true;
      server->sendServiceChangedIndication();
    }
  }
  void onMTUChange(uint16_t size,NimBLEConnInfo &info) override {if(conn==info.getConnHandle())mtu=size;}
  void onDisconnect(NimBLEServer*,NimBLEConnInfo &info,int) override {
    if(conn!=info.getConnHandle())return;
    trusted=false;keys=false;events=false;audio=false;pulse=0;ack=0;
    clearProof();fail=0;mtu=23;pin=-1;conn=-1;revision++;
  }
  void onSubscribe(NimBLECharacteristic *c,NimBLEConnInfo &info,uint16_t val) override {
    if(conn!=info.getConnHandle())return;
    if(c==kbd){keys=(val&1);revision++;}
    if(c==event)events=(val&2);
    if(c==stream)audio=(val&1);
    if(!events||!audio)pulse=0;
  }
  void onRead(NimBLECharacteristic *c,NimBLEConnInfo &info) override {
    if(c==event || c==stream || c==kbd)return;
    Guard guard(lock);uint8_t data[72]{};
    bool allowed=trusted && conn==info.getConnHandle() && info.isEncrypted() && info.isAuthenticated() && storageOK;
    if(c==version){
      c->setValue(allowed && link.verified?firmwareInfo:data,sizeof(firmwareInfo));
      return;
    }
    if(c!=identity){
      if(!allowed || !link.verified){c->setValue(data,0);return;}
      if(c==state){
        if(prefs.getUChar("gattRev",0)<2)prefs.putUChar("gattRev",2);
        c->setValue(desk.state,16);
      }else if(c==paths)c->setValue(desk.routes,16);
      else if(c==voiceCfg){desk.current.summary(data);c->setValue(data,14);}
      else if(c==cfg)c->setValue((uint8_t*)&desk.current,sizeof(Config));
      else if(c==receipt)c->setValue(desk.result,9);
      return;
    }
    if(allowed){
      link.expire(millis());link.status(data,ready());
    }
    c->setValue(data,sizeof(data));
  }
  void onWrite(NimBLECharacteristic *c,NimBLEConnInfo &info) override {
    if(!trusted || conn!=info.getConnHandle() || !info.isEncrypted() || !info.isAuthenticated())return;
    Guard guard(lock);
    if(!storageOK||suspending)return;
    auto v=c->getValue();auto p=v.data();
    if(c==proof){
      if(v.size()!=49)return;
      link.expire(millis());
      if(p[0]=='B')link.propose(p,millis());
      else if(p[0]=='A'){
        uint8_t next[16];esp_fill_random(next,16);
        if(link.authenticate(p,next)){resetControl();pulse=0;}
      }
      return;
    }
    if(c==command){
      uint8_t hash[32];size_t n=v.size();
      if(!link.verified||n<27||n>192||p[0]!='F'||p[1]!='4'||get32(p+2)<=desk.serial||
         !digest(link.session,p,n-16,hash)||!sameProof(hash,p+n-16,16))return;
      desk.serial=get32(p+2);desk.command(p+6,n-22,millis());return;
    }
    if(!link.accept(p,v.size()))return;
    control(p);
  }
  void control(const uint8_t *p){
    uint32_t id=get32(p+2);
    if(p[1]==Beat && events && audio && !get16(p+10))pulse=millis();
    if(p[1]==Drained) {lastSeq=get16(p+6);ack=id;}
    if(p[1]==Failed)fail=id;
  }
  bool poll(int level,uint32_t now){
    Guard guard(lock);
    wire.poll(link,desk,level,now,esp_fill_random,[this](const uint8_t *p){
      if(useWire && (p[1]==Drained||p[1]==Failed))control(p);
    });
    return wire.online;
  }
  Viewer viewer(uint32_t now,int &space){
    Guard guard(lock);
    auto v=desk.viewer;
    if(!trusted||!link.verified||!v.active(now))return {};
    if(v.usb){
      if(!wire.online)return {};
      space=wire.port.availableForWrite()-25;
    }else {space=mtu.load()-3;if(space>244)space=244;}
    return v;
  }
  bool displayPacket(Viewer v,const uint8_t *data,size_t size){
    Guard guard(lock);
    if(!trusted||!link.verified||desk.viewer.token!=v.token||desk.viewer.usb!=v.usb||
       !desk.viewer.active(millis()))return false;
    if(v.usb)return wire.online && wire.send(6,data,size);
    return conn>=0 && state->notify(data,size,conn.load());
  }
  void emit(bool snapshot,bool routes){
    int id=conn.load();
    if(id<0||!trusted||!inspect().verified)return;
    if(snapshot)state->notify(desk.state,16,id);
    if(routes)paths->notify(desk.routes,16,id);
  }
  bool keyReport(const Report &r) {
    int id=conn.load();
    return id>=0 && trusted && keys && kbd->notify((const uint8_t*)&r,8,id);
  }
  bool signal(Kind k,uint32_t id,uint16_t seq=0,uint16_t n=0){
    int peer=conn.load();if(peer<0 || !ready())return false;
    uint8_t buf[12];packet(buf,k,id,seq,n);
    if(useWire){Guard guard(lock);return wire.send(2,buf,sizeof(buf));}
    return event->indicate(buf,sizeof(buf),peer);
  }
  bool send(const uint8_t *buf,int size){
    if(useWire){Guard guard(lock);return wire.send(2,buf,size);}
    int id=conn.load();
    return id>=0 && ready() && size<=mtu-3 && stream->notify(buf,size,id);
  }
  void init(){
    NimBLEDevice::init("DOT ADV");
    identityInit();NimBLEDevice::setDeviceName(name);
    NimBLEDevice::setMTU(247);
    NimBLEDevice::setSecurityAuth(true,true,true);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
    server=NimBLEDevice::createServer();server->setCallbacks(this,false);
    hid=new NimBLEHIDDevice(server);
    hid->setManufacturer("DOT");hid->setHidInfo(0,2);hid->setReportMap(hidMap,sizeof(hidMap));
    kbd=hid->getInputReport(1);kbd->setCallbacks(this);hid->getOutputReport(1);
    auto svc=server->createService(serviceId);
    using P=NIMBLE_PROPERTY;
    event=svc->createCharacteristic(messageId,P::INDICATE,12);event->setCallbacks(this);
    stream=svc->createCharacteristic(streamId,P::NOTIFY,176);stream->setCallbacks(this);
    const auto securedWrite=P::WRITE|P::WRITE_ENC|P::WRITE_AUTHEN;
    svc->createCharacteristic(replyId,securedWrite,32)->setCallbacks(this);
    identity=svc->createCharacteristic(statusId,P::READ|P::READ_ENC|P::READ_AUTHEN,72);
    proof=svc->createCharacteristic(proofId,securedWrite,49);
    identity->setCallbacks(this);proof->setCallbacks(this);
    svc->createCharacteristic(capsId,P::READ|P::READ_ENC|P::READ_AUTHEN)->setValue("DOT2/16000/IMA");
    version=svc->createCharacteristic(infoId,P::READ|P::READ_ENC|P::READ_AUTHEN,sizeof(firmwareInfo));
    version->setCallbacks(this);
    const auto read=P::READ|P::READ_ENC|P::READ_AUTHEN;
    auto add=[&](const char *id,uint32_t flags,int n){
      auto c=svc->createCharacteristic(id,flags,n);c->setCallbacks(this);return c;
    };
    state=add("52d60009-3236-4d58-b924-a532bcdd3720",read|P::NOTIFY,244);
    voiceCfg=add("52d6000a-3236-4d58-b924-a532bcdd3720",read,14);
    paths=add("52d6000b-3236-4d58-b924-a532bcdd3720",read|P::NOTIFY,16);
    cfg=add("52d6000c-3236-4d58-b924-a532bcdd3720",read,sizeof(Config));
    receipt=add("52d6000d-3236-4d58-b924-a532bcdd3720",read,9);
    command=add("52d6000e-3236-4d58-b924-a532bcdd3720",securedWrite,192);
    server->start();
    auto adv=NimBLEDevice::getAdvertising();
    adv->enableScanResponse(true);adv->setAppearance(0x03c1);
    adv->addServiceUUID(NimBLEUUID(uint16_t(0x1812)));adv->addServiceUUID(serviceId);
    adv->setName(name);advertise();
  }
};
}
