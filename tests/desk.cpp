#include <cassert>
#include <deque>
#include <vector>
#include "UsbLink.hpp"
#include "AgentBoard.hpp"
#include "Version.hpp"
using namespace dot;
struct Store {
  Config saved;
  int writes=0;
  bool fail=false;
  size_t putBytes(const char *name,const void *src,size_t n){
    assert(!strcmp(name,"cfg4") && n==sizeof(saved));
    if(fail)return 0;
    writes++;memcpy(&saved,src,n);return n;
  }
  size_t getBytesLength(const char*){return writes?sizeof(saved):0;}
  size_t getBytes(const char*,void *p,size_t n){memcpy(p,&saved,n);return n;}
};
struct SerialPort {
  std::deque<uint8_t> in;
  std::vector<uint8_t> out;
  bool dtr=true;
  size_t capacity=512;
  operator bool(){return dtr;}
  int available(){return in.size();}
  int read(){int b=in.front();in.pop_front();return b;}
  size_t write(const uint8_t *p,size_t n){
    if(n>capacity)n=capacity;
    out.assign(p,p+n);return n;
  }
  void host(uint8_t kind,uint32_t seq,const uint8_t *data,size_t n,const uint8_t *key,bool corrupt=false){
    uint8_t b[256]={'H','4'},hash[32];put16(b+2,n);b[4]=kind;put32(b+5,seq);
    if(n)memcpy(b+9,data,n);
    digest(key,b,n+9,hash);if(corrupt)hash[0]^=1;
    in.insert(in.end(),b,b+n+9);in.insert(in.end(),hash,hash+16);
  }
};
static void taskPackets(){
  assert(firmwareInfo[14]&2);
  Desk desk;
  AgentBoard d;
  uint8_t p[90]={6,25,0,0,0,1,1,0x57,0x13,0,0,'R','e','a','d'};
  auto send=[&](int source,int id,int state,bool usb){
    p[5]=source;p[6]=state;put32(p+7,id);
    desk.news=false;desk.command(p,15,123,usb);if(!desk.news)return;
    d.push(desk.pending,desk.pendingTask,desk.pendingAt);
  };
  send(0,555,1,true);send(1,0,1,false);send(4,42,1,true);send(1,42,6,false);
  assert(!desk.news&&!d.count);
  send(1,0x1357,1,true);send(1,0x1357,1,false);
  assert(d.total(0,1)==1&&d.count==1&&d.slots[0].used==1);
  assert(d.slots[0].items[0].at==25&&!strcmp(d.latest().text,"Read"));
  send(1,0x1357,2,false);send(1,0x2568,1,false);send(2,0x1357,1,true);send(3,0x4567,4,true);
  int keys[12];
  assert(d.total(0,1)==2&&d.total(0,2)==1&&d.groups(keys)==3&&d.tasks(keys)==2);
  assert(d.slots[keys[0]].key==0x2568&&d.slots[keys[1]].key==0x1357);
  d.move(true,0);d.log=true;d.move(true,1);
  assert(d.event==1&&d.slots[d.slot].items[1].message.state==1);
  send(2,0x1357,4,true);send(1,0x1357,4,false);
  assert(d.total(0,1)==1&&!d.total(0,2)&&d.source==1&&d.event==2&&d.slots[d.slot].key==0x1357);
  for(int i=0;i<32;i++)send(3,100+i,4,true);
  assert(d.count==12&&d.total(0,1)==1);
  desk.reset();d.push(desk.pending,desk.pendingTask,desk.pendingAt);
  assert(!d.count&&!d.latest().source&&!d.log);
  d.push({1,1,"Shell"});d.push({1,1,"Read"});
  assert(d.count==1&&!d.total(0,1)&&d.slots[0].used==2);
  puts("PASS keyed USB/BLE tasks, grouping, stable selection, history, capacity, reset and legacy");
}
int main(){
  taskPackets();
  Desk d;Store store;VoiceProfiles legacy;legacy.typeless=true;
  d.load(store,legacy);
  assert(d.current.valid() && d.current.mode==1 && d.current.rev==1 && !store.writes);
  Config next=d.current;
  next.map.values[0][15]=0x2f1;next.map.values[2][16]=0x3f1;
  next.map.values[3][17]=0x806;next.map.values[2][18]=0;
  next.map.values[0][19]=0x1f2;
  auto send=[&](Config c,int id,int size=464){
    uint8_t b[157]={1};put32(b+1,id);
    for(int i=0;i<size;i+=150){
      int n=size-i<150?size-i:150;put16(b+5,i);memcpy(b+7,(uint8_t*)&c+i,n);
      d.command(b,7+n,100);
    }
    b[0]=2;d.command(b,5,200);
  };
  send(next,1,463);assert(!d.waiting && d.result[4]==2);
  send(next,2);assert(!d.commit(store,false,240) && d.result[4]==4);
  store.fail=true;send(next,3);assert(!d.commit(store,true,220)&&d.result[4]==5);
  store.fail=false;
  send(next,4);assert(d.commit(store,true,220) && get32(d.result)==4 && d.result[4]==1);
  send(next,5);assert(!d.waiting && d.result[4]==3 && store.writes==1);
  auto bad=d.current;bad.map.values[1][Return]=0;send(bad,6);
  assert(!d.waiting&&d.result[4]==2);
  bad=d.current;bad.type=0xd2000000;assert(!bad.valid());
  bad=d.current;bad.map.values[0][Fn]=4;assert(!bad.valid());
  bad=d.current;bad.map.values[3][27]=0x4f1;assert(!bad.valid());
  bad=d.current;bad.map.values[0][2]=0x7f2;assert(!bad.valid());
  Desk boot;boot.load(store,{});assert(boot.current.rev==2 && boot.current.mode==1 && boot.current.type==0xd2000519);
  uint8_t summary[14];boot.current.summary(summary);
  assert(get32(summary+2)==2 && summary[11]==5 && summary[12]==25);
  Keyboard k;auto press=[&](Mask m){return k.read(m,boot.current.map);};
  Mask a=keyMask(15),b=keyMask(16),c=keyMask(17);
  assert(press(a|keyMask(18))==Report{} && k.active==2);
  press(a);press(a|b);auto r=press(a|b|c);assert(k.active==3&&r.mod==8&&r.keys[0]==6);
  assert(press(a|c)==r&&k.active==2);
  assert(press(c)==r&&k.active==0);assert(press(0)==Report{});
  press(keyMask(19));assert(k.action==NavKey);press(keyMask(19));assert(!k.action);
  press(0);assert(press(a|b|c)==r && k.active==3);
  press(keyMask(Fn)|a|b);assert(k.active==1);
  press(0);assert(!k.active);
  // Fn is a momentary switch too, not a permanent priority override.
  // Q reveals L2 and the earlier physical key 5 then reveals L3.
  auto &layers=boot.current.map;
  layers.values[1][15]=0x2f1;
  layers.values[2][5]=0x3f1;
  layers.values[2][17]=0x819;
  layers.values[3][1]=0x519;
  const Mask fn=keyMask(Fn),five=keyMask(5),one=keyMask(1);
  assert(press(fn)==Report{} && k.active==1);
  assert(press(fn|a)==Report{} && k.active==2);
  auto paste=press(fn|a|c);assert(paste.mod==8&&paste.keys[0]==25&&k.active==2);
  assert(press(a|c)==paste&&k.active==2);
  assert(press(c)==paste&&k.active==0);
  assert(press(0)==Report{});
  for(Mask first : {fn,a,five}){
    Mask held=fn|a|five;
    auto chord=press(held|one);
    assert(k.active==3&&chord.mod==5&&chord.keys[0]==25&&!chord.keys[1]);
    held&=~first;
    assert(press(held|one)==chord);
    assert(k.active==(first==five?2:3));
    assert(press(held)==Report{});
    assert(press(0)==Report{}&&k.active==0&&k.depth==0);
  }
  // Priority follows physical ordering on later scans and never revives
  // an already released switch. Repeated scans cannot grow the stack.
  press(a);assert(k.active==2);press(fn|a);assert(k.active==1);
  press(a);assert(k.active==2);press(0);
  KeyMap cycle;
  for(int j=0;j<4;j++)for(int i=0;i<56;i++)if(!reservedKey(j,i))
    cycle.values[j][i]=(j==2?0x3f1:0x2f1);
  assert(cycle.valid());
  for(int j=0;j<100;j++){
    assert(k.read(keyMask(56)-1,cycle)==Report{}&&k.depth==56);
    assert(k.read(keyMask(56)-1,cycle)==Report{}&&k.depth==56);
    assert(k.read(0,cycle)==Report{}&&k.depth==0&&k.active==0);
  }
  Wired<SerialPort> wire;BridgeProof proof;
  int receipts=0,nonce=0;
  auto poll=[&](uint32_t now){
    wire.poll(proof,d,0,now,[&](uint8_t *p,size_t n){memset(p,++nonce,n);},
              [&](const uint8_t *){receipts++;});
  };
  poll(1);assert(!wire.challenge);
  proof.verified=true;proof.session[0]=43;poll(100);
  auto &port=wire.port;assert(port.out.size()==41&&port.out[4]==0&&!wire.online);
  // Golden tags from the independent Mac implementation with test session 2b00...00.
  const uint8_t deviceTag[]={0x44,0x45,0x97,0x49,0x12,0xce,0x75,0xa7,0xdf,0x3e,0x84,0x29,0x6c,0x8f,0xa2,0xd7};
  assert(!memcmp(port.out.data()+25,deviceTag,16));
  uint8_t key[32];digest(proof.session,port.out.data()+9,16,key);
  port.host(1,1,nullptr,0,key,true);poll(107);assert(!wire.online);
  const uint8_t macBeat[]={0x48,0x34,0,0,1,1,0,0,0,0x8c,0x1f,0xc4,0xca,0xc2,0x04,0x9f,0xc3,0x9a,0xb9,0xa9,0x04,0x66,0x43,0x14,0x27};
  port.in.insert(port.in.end(),macBeat,macBeat+sizeof(macBeat));
  poll(110);assert(wire.online&&port.out.size()==58&&port.out[41]==0);
  // Verify the new command on an authenticated copy, without disturbing
  // the voice sequence on the original port.
  {
    auto peer=wire;
    Desk local;
    auto drive=[&](uint32_t t){
      peer.poll(proof,local,0,t,[](uint8_t*,size_t){assert(false);},[](const uint8_t*){assert(false);});
    };
    uint8_t sample[7]={5};put32(sample+1,1704067200);put16(sample+5,uint16_t(-210));
    peer.port.host(4,2,sample,7,key,true);drive(111);
    assert(!local.clock.pending);
    peer.port.host(4,2,sample,7,key);drive(112);
    assert(local.clock.pending && local.clock.value==1704067200 && local.clock.zone==-210);
    local.clock.pending=false;
    peer.port.host(4,2,sample,7,key);drive(113);assert(!local.clock.pending);
    peer.port.host(4,3,sample,7,key);drive(114);
    assert(local.clock.pending&&!local.viewer.active(114));
  }
  uint8_t packet[12]={1,Drained};port.host(2,2,packet,12,key);poll(116);
  port.host(2,2,packet,12,key);poll(121);assert(receipts==1);
  port.host(3,3,nullptr,0,key);poll(125);assert(port.out.size()==489&&port.out[4]==3);
  // A full CDC queue may leave no room for a preview fragment or one
  // heartbeat. The next heartbeat can still confirm this exact session.
  port.capacity=0;
  assert(!wire.send(6,packet,sizeof(packet)) && wire.online);
  port.host(1,4,nullptr,0,key);poll(470);assert(wire.online&&port.out.empty());
  port.capacity=64;
  port.host(1,5,nullptr,0,key);poll(830);assert(wire.online&&port.out.size()==58&&nonce==1);
  auto partial=wire;
  partial.port.capacity=5;
  assert(!partial.send(6,packet,sizeof(packet))&&!partial.online);
  for(int kind: {2,3,5,7}){
    auto required=wire;
    required.port.capacity=0;
    assert(!required.send(kind,packet,sizeof(packet))&&!required.online);
  }
  poll(2281);assert(!wire.online);
  port.host(1,6,nullptr,0,key);poll(2290);assert(!wire.online);
  port.dtr=false;poll(2291);assert(!wire.challenge);
  d.reset();assert(d.news && !d.pending.source && !d.waiting && !d.serial);
}
