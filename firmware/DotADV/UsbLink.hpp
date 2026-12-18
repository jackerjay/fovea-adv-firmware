#pragma once
#include "BridgeProof.hpp"
#include "Desk.hpp"
#ifdef ARDUINO
#include <USBCDC.h>
#include "UpdateStore.hpp"
#include "CardStorage.hpp"
#include "AirPort.hpp"
#include "DrivePort.hpp"
#endif
namespace dot {
// The CDC port is untrusted until the Mac proves possession of the *current*
// BLE session. A new nonce is mandatory after DTR loss, timeout or reauth.
template<class Port>
struct Wired {
  Port port;
#if defined(ARDUINO) || defined(FOVEA_TEST_CARD)
  card::CardTask copies;
#endif
  bool challenge=false,online=false;
  uint32_t received=0,issued=0,last=0,hello=0;
  uint8_t nonce[16]{},key[32]{},rx[224]{},tx[496]{};
  size_t used=0;
#ifdef FOVEA_DIRECT
  uint8_t upgrade[199]{};
  size_t upgradeSize=0;
  uint32_t session=0;
#endif
  void init(){
    port.enableReboot(false);port.setRxBufferSize(2048);port.setTxTimeoutMs(12);port.begin();
  }
  void reset(){
#ifdef FOVEA_DRIVE
    drive::manager.detach();
#endif
#if defined(ARDUINO) || defined(FOVEA_TEST_CARD)
    copies.reset();
#endif
#ifdef FOVEA_DIRECT
    ++session;upgradeSize=0;
#endif
    challenge=online=false;used=issued=received=last=0;
    memset(key,0,sizeof(key));
  }
  bool send(uint8_t kind,const uint8_t *data,size_t n){
    if(!challenge || !port || n>464 || (!online && kind))return false;
    tx[0]='U';tx[1]='4';put16(tx+2,n);tx[4]=kind;put32(tx+5,++issued);
    if(n)memcpy(tx+9,data,n);
    uint8_t hash[32];
    if(!digest(key,tx,n+9,hash))return false;
    memcpy(tx+n+9,hash,16);
    const size_t written=port.write(tx,n+25);
    if(written==n+25)return true;
    // A full CDC queue can skip a heartbeat, display fragment or SD receipt.
    // Zero bytes left the device, so the next packet is still aligned.
    // Partial packets and all required messages invalidate the session.
    if(!written && port && (kind==1 || kind==6 || kind==8))return false;
    reset();return false;
  }
  template<class Random,class Reply>
  void poll(BridgeProof &link,Desk &desk,int level,uint32_t now,Random random,Reply reply){
#ifdef FOVEA_DRIVE
    auto &files=drive::manager;
    files.sync(link);
    if(files.revoke.exchange(false))copies.reset();
    if(files.usb.load()==2){
      if(online&&link.verified&&files.ticket==files.usbEpoch.load())send(9,files.reply,files.count);
      files.usb=0;
    }
#endif
    if(!link.verified || !port){if(challenge)reset();return;}
    if(online && uint32_t(now-last)>1450)reset();
#if defined(ARDUINO) || defined(FOVEA_TEST_CARD)
    auto cardReply=[this](const uint8_t *p,size_t n){send(8,p,n);};
    copies.poll(cardReply);
#endif
    if(!challenge){
      random(nonce,16);
      if(!digest(link.session,nonce,16,key))return;
      challenge=true;hello=now-450;
    }
    if(!online && uint32_t(now-hello)>=450){hello=now;if(!send(0,nonce,16))return;}
    for(int budget=640;budget>0 && challenge && port.available();--budget){
      int b=port.read();if(b<0)break;
      if(!used && b!='H')continue;
      if(used==1 && b!='4'){used=b=='H';continue;}
      rx[used++]=b;
      if(used<4)continue;
      size_t n=get16(rx+2);
      if(n+25>sizeof(rx)){used=0;continue;}
      if(used<n+25)continue;
      used=0;
      uint8_t hash[32];
      uint32_t seq=get32(rx+5);
      if(seq<=received || !digest(key,rx,n+9,hash) || !sameProof(hash,rx+n+9,16))continue;
      received=seq;
      if(rx[4]==1 && !n){
        last=now;online=true;
        uint8_t summary[33];
        memcpy(summary,desk.state,16);memcpy(summary+16,desk.routes,16);
        summary[32]=(level<0 || level>100)?255:level;
        send(1,summary,sizeof(summary));
      }else if(online){
#if defined(ARDUINO) || defined(FOVEA_TEST_CARD)
        if(rx[4]==8){
          bool idle=desk.state[7]==0;
#ifdef FOVEA_DIRECT
          idle=idle&&!update.active()&&!upgradeSize&&!air::shared.running();
#endif
#ifdef FOVEA_DRIVE
          idle=idle&&!files.ejected&&files.pause();
#endif
          copies.submit(rx+9,n,idle,cardReply);
          card::wipe(rx+9,n);
        }
#endif
#ifdef FOVEA_DIRECT
#ifdef FOVEA_DRIVE
        if(rx[4]==9&&n){
          if(!files.permitted||!files.submit(rx+9,n)){
            uint8_t error=0xff;send(9,&error,1);
          }
        }
#endif
        if(rx[4]==7&&n&&!upgradeSize){
          memcpy(upgrade,rx+9,n);upgradeSize=n;
        }
#endif
        if(rx[4]==2 && n==12 && rx[9]==1)reply(rx+9);
        if(rx[4]==3 && !n)send(3,(uint8_t*)&desk.current,sizeof(Config));
        if(rx[4]==4)desk.command(rx+9,n,now,true);
        if(rx[4]==5 && !n)send(5,desk.result,9);
      }
    }
  }
};
}
