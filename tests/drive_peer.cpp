// Integration-only adapter. The production C++ manager handles the exact
// USB fragments / LAN records, crypto transcript, commands and filesystem.
// Substitute OpenSSL for ESP-IDF's GCM backend, a private directory for SD
// and inherited socket descriptors for the radio. No hardware or saved keys.
#include <openssl/evp.h>
#include <cstdlib>
#include <cassert>
#include <algorithm>
#include <string>
#include <unistd.h>
#include <atomic>
#include "BridgeProof.hpp"
#include "DriveFiles.hpp"
#include "AirConfig.hpp"
#define FOVEA_TEST_DRIVE 1
struct mbedtls_gcm_context { uint8_t key[32]; };
enum {MBEDTLS_GCM_ENCRYPT,MBEDTLS_CIPHER_ID_AES};
void mbedtls_gcm_init(mbedtls_gcm_context*){}
void mbedtls_gcm_free(mbedtls_gcm_context*){}
int mbedtls_gcm_setkey(mbedtls_gcm_context *c,int,const uint8_t *k,int){memcpy(c->key,k,32);return 0;}
int aes(mbedtls_gcm_context *key,bool encrypt,const uint8_t *iv,const uint8_t *in,size_t n,uint8_t *out,uint8_t *tag){
  EVP_CIPHER_CTX *ctx=EVP_CIPHER_CTX_new();assert(ctx);int len=0;
  assert(EVP_CipherInit_ex(ctx,EVP_aes_256_gcm(),nullptr,key->key,iv,encrypt)==1);
  assert(EVP_CipherUpdate(ctx,out,&len,in,n)==1&&len==int(n));
  if(!encrypt)assert(EVP_CIPHER_CTX_ctrl(ctx,EVP_CTRL_GCM_SET_TAG,16,tag)==1);
  bool ok=EVP_CipherFinal_ex(ctx,out+n,&len)==1;
  if(encrypt)assert(EVP_CIPHER_CTX_ctrl(ctx,EVP_CTRL_GCM_GET_TAG,16,tag)==1);
  EVP_CIPHER_CTX_free(ctx);return ok?0:-1;
}
int mbedtls_gcm_crypt_and_tag(mbedtls_gcm_context *ctx,int,size_t n,uint8_t *iv,int,void*,int,uint8_t *in,uint8_t *out,int,uint8_t *tag){
  return aes(ctx,true,iv,in,n,out,tag);
}
int mbedtls_gcm_auth_decrypt(mbedtls_gcm_context *ctx,size_t n,uint8_t *iv,int,void*,int,uint8_t *tag,int,uint8_t *in,uint8_t *out){
  return aes(ctx,false,iv,in,n,out,tag);
}
struct sdmmc_cid_t {unsigned serial=1,mfg_id=1,oem_id=1,date=1,revision=1;char name[8]{};};
struct sd {sdmmc_cid_t cid;};
namespace dot::card{
struct Volume {
  static inline const char *root=nullptr;
  sd media;
  sd *card=nullptr;
  Result mount(){card=&media;return Ok;}
  bool close(){card=nullptr;return true;}
};
}
enum {ESP_OK=0,WIFI_OFF,WIFI_STA,WL_CONNECTED,WIFI_AUTH_OPEN,pdTRUE,pdPASS};
int esp_vfs_fat_info(const char*,uint64_t *total,uint64_t *free){*total=1ULL<<34;*free=1ULL<<33;return ESP_OK;}
uint32_t esp_random(){return arc4random();}
void esp_fill_random(uint8_t *p,int n){arc4random_buf(p,n);}
uint32_t millis(){static uint32_t stamp=0;return ++stamp;}
void delay(int){}
using TaskHandle_t=void*;
int xTaskCreate(void(*)(void*),const char*,int,void *ptr,int,void **worker){
  *worker=ptr;return pdPASS;
}
void xTaskNotifyGive(void*){}
void ulTaskNotifyTake(int,int){}
int pdMS_TO_TICKS(int n){return n;}
namespace dot::air {
struct Shared {Settings settings;};
inline Shared shared;
inline bool save(const Settings &s,bool){shared.settings=s;return s.valid();}
}
struct IPAddress {
  int v[4];
  IPAddress(int a,int b,int c,int d):v{a,b,c,d}{}
  int operator[](size_t i){return v[i];}
};
struct {
  bool joined=true;
  int status(){return joined?WL_CONNECTED:WIFI_OFF;}
  IPAddress localIP(){return {192,168,1,60};}
  void disconnect(bool,bool){joined=false;}
  void persistent(bool){}
  void setAutoReconnect(bool){}
  bool mode(int){return true;}
  int getMode(){return WIFI_STA;}
  int scanNetworks(bool,bool,bool,int){return 3;}
  std::string SSID(int i){return i<2?"网络":"Open";}
  int encryptionType(int i){return i==2?WIFI_AUTH_OPEN:123;}
  int RSSI(int){return -44;}
  void scanDelete(){}
  void begin(const char*,const char *password){joined=!strcmp(password,"example1");}
} WiFi;
struct WiFiClient{
  bool live=false;
  operator bool() const{return live;}
  void stop(){live=false;}
  bool connected(){return live;}
  size_t write(uint8_t *p,size_t n){return ::write(1,p,n);}
  int read(uint8_t *p,size_t n){int k=::read(0,p,n);if(!k)_exit(0);return k;}
  bool available(){return true;}
};
struct WiFiServer {
  WiFiServer(unsigned,int){}
  void end(){}
  void begin(){}
  void setNoDelay(bool){}
  bool hasClient(){return true;}
  WiFiClient accept(){return {true};}
};
#include "DrivePort.hpp"
#include "Face.hpp"
#include "Theme.hpp"
#include "DriveMenu.hpp"
std::string display;
extern "C" void box(int,int,int,int,int){}
extern "C" void segment(int,int,int,int,int){}
extern "C" int activeKey(int){return 0;}
extern "C" int amplitude(int){return 0;}
extern "C" void field(int,int,int,int,int){}
extern "C" void label(int,int,int,int,const char *s){display+=s;}
static void suspendTest(){
  using namespace dot;
  drive::Manager m;
  assert(m.park()); // no worker yet
  m.restoreLink();assert(!m.worker); // no saved network
  auto original=air::shared.settings;
  strcpy(air::shared.settings.ssid,"Test");
  strcpy(air::shared.settings.pass,"example1");
  WiFi.joined=false;
  m.restoreLink();
  assert(m.worker&&m.busy&&m.restore);
  assert(!m.park()&&!m.acknowledgePark());
  m.step();assert(WiFi.joined&&!m.restore);
  assert(m.acknowledgePark()&&m.park());
  m.resumeWork();assert(!m.acknowledgePark());
  m.files.fd=99;assert(!m.park()&&!m.acknowledgePark());
  m.files.fd=-1;
  m.wire->rx=42;m.touched=millis();
  assert(!m.acknowledgePark());
  m.wire->rx=0;m.usb=1;
  assert(!m.acknowledgePark()&&!m.park());
  m.usb=0;m.local=2;assert(!m.park());
  m.local=0;assert(!m.park()&&m.acknowledgePark()&&m.park());
  m.resumeWork();delete m.wire;
  drive::Manager offline;
  strcpy(air::shared.settings.pass,"unavailable");
  offline.restoreLink();offline.step();
  assert(!WiFi.joined&&!offline.restore&&!strcmp(air::shared.settings.pass,"unavailable"));
  assert(!offline.park()&&offline.acknowledgePark());
  delete offline.wire;
  WiFi.joined=true;air::shared.settings=original;
}
static void panelTest(){
  using namespace dot;
  auto &m=drive::manager;
  auto &v=drive::panel;
  m.worker=&m;
  auto press=[&](int k){return v.act(keyMask(k),keyMask(k));};
  auto apply=[&](){m.step();assert(v.poll());};
  v.begin();apply();press(Return);apply();
  assert(v.view==drive::Panel::Networks&&v.found==1);
  press(Return);assert(v.view==drive::Panel::Password);
  for(int i=0;i<8;i++)press(A);
  v.draw(companionThemes[12]);
  assert(display.find("********")!=std::string::npos&&display.find("aaaaaaaa")==std::string::npos);
  assert(!press(Grave));
  for(auto c:v.pass)assert(!c);
  assert(press(Grave));m.worker=nullptr;
}
int main(int argc,char **argv){
  assert(argc==3);suspendTest();
  dot::card::Volume::root=argv[1];
  auto &d=dot::drive::manager;
  d.files.disk.root=argv[1];
  dot::BridgeProof link;
  memset(link.session,17,32);link.verified=true;
  d.wire=new dot::drive::Remote;
  d.sync(link);d.step();panelTest();d.permitted=true;d.ticket=d.serial;
  if(!strcmp(argv[2],"lan")){while(true)d.tcp();}
  uint8_t head[2];
  while(fread(head,1,2,stdin)==2){
    d.length=dot::get16(head);assert(d.length&&d.length<=sizeof(d.request));
    assert(fread(d.request,1,d.length,stdin)==d.length);
    if(!d.packet())return 2;
    dot::put16(head,d.count);
    assert(fwrite(head,1,2,stdout)==2&&fwrite(d.reply,1,d.count,stdout)==d.count);
    fflush(stdout);
  }
}
