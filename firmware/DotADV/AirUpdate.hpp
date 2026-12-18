#pragma once
#include "AirRelease.hpp"

namespace dot::air {
enum class Mode:uint8_t { Off, Ask, Automatic };
enum class Stage:uint8_t { Idle, Card, Network, Check, Download, ReadBack, Ask, Countdown, Write, Verify, Restart };
enum class Result:uint8_t {
  Ready, Disabled, Busy, NoCard, ReadOnly, Full, Changed, Offline, BadChannel, Current,
  Rejected, Interrupted, BrokenFile, FailedWrite, Aborted, LowPower, FailedBefore, Expired
};
struct Gate {
  Mode mode=Mode::Off;
  bool idle=false, power=false, configured=false;
  Result check()const{
    if(!configured||(mode!=Mode::Ask&&mode!=Mode::Automatic))return Result::Disabled;
    if(!power)return Result::LowPower;
    return idle?Result::Ready:Result::Busy;
  }
};

// A candidate exists only in RAM. The presence of a file on a freshly
// inserted card never authorizes even the first byte of a flash transaction.
struct Candidate {
  Release release{};
  Mode mode=Mode::Off;
  uint32_t found=0;
  bool ready()const{return mode!=Mode::Off&&release.build;}
  void clear(){*this={};}
};
constexpr uint32_t approvalMs=60000, countdownMs=15000;
constexpr size_t chunk=2048;

// IO supplies one exclusive card lease, bounded HTTPS streams and progress.
// poll() must cancel when the user intervenes or the original card is lost.
// The network is torn down before flash writes or user interaction.
template<class IO>
struct Process {
  IO &io;
  uint8_t buffer[chunk];
  Candidate candidate{};
  explicit Process(IO &adapter):io(adapter){}
  Process(const Process &)=delete;
  Process &operator=(const Process &)=delete;
  Result close(Result reason){
    candidate.clear();
    io.disconnect();
    io.release();
    return reason;
  }
  Result copy(const Release &r){
    char name[72];
    if(!r.path(name,sizeof(name)))return Result::BadChannel;
    const uint32_t size=headerBytes+r.length;
    if(!io.poll()||!io.sameCard())return Result::Interrupted;
    if(!io.create(size))return Result::BrokenFile;
    if(io.get(name)!=int(size))return Result::Rejected;
    uint32_t offset=0;
    while(offset<size){
      if(!io.poll())return Result::Interrupted;
      size_t n=size-offset;
      if(n>chunk)n=chunk;
      if(!io.receive(buffer,n))return Result::Offline;
      if(!io.poll()||!io.append(buffer,n))return Result::BrokenFile;
      offset+=n;
      io.progress(Stage::Download,offset,size);
    }
    if(!io.endResponse())return Result::Offline;
    io.disconnect();
    if(!io.flush())return Result::BrokenFile;
    return Result::Ready;
  }
  // Two independent passes over the card. The first one precedes consent.
  // The second binds what is flashed to the manifest even after a long wait.
  template<class Store>
  Result readBack(const Release &r,Store &store,bool flashing){
    if(!io.poll()||!io.sameCard())return Result::Changed;
    if(!io.reopen(headerBytes+r.length))return Result::BrokenFile;
    typename IO::Hash package,image;
    if(!io.read(buffer,headerBytes)||!r.matches(buffer)||!store.check(buffer)||
       !package.begin()||!image.begin()||!package.add(buffer,headerBytes))return Result::Rejected;
    if(!io.poll())return Result::Interrupted;
    if(flashing&&!store.begin(r.length))return Result::FailedWrite;
    for(uint32_t offset=0;offset<r.length;){
      if(!io.poll())return Result::Interrupted;
      size_t n=r.length-offset;
      if(n>chunk)n=chunk;
      if(!io.read(buffer,n)||!image.add(buffer,n)||!package.add(buffer,n))return Result::BrokenFile;
      if(!offset&&(buffer[0]!=0xe9||buffer[12]!=9||buffer[13]||buffer[23]!=1))return Result::Rejected;
      if(flashing&&(!io.poll()||!store.write(buffer,n)))return Result::FailedWrite;
      offset+=n;
      io.progress(flashing?Stage::Write:Stage::ReadBack,offset,r.length);
    }
    if(!io.finishRead()||!image.equal(r.image)||!package.equal(r.package))return Result::BrokenFile;
    return Result::Ready;
  }
  template<class Store>
  Result fetch(Store &store,uint32_t current,uint32_t failedBuild){
    if(candidate.ready())return Result::Busy;
    const auto gate=io.gate();
    if(gate.check()!=Result::Ready)return gate.check();
    io.progress(Stage::Card,0,0);
    auto status=io.acquire(slotBytes+headerBytes+65536);
    if(status!=Result::Ready)return close(status);
    if(!io.poll()||!io.sameCard())return close(Result::Interrupted);
    io.progress(Stage::Network,0,0);
    if(!io.connect())return close(Result::Offline);
    if(!io.poll()||!io.sameCard())return close(Result::Interrupted);
    io.progress(Stage::Check,0,0);
    int n=io.get("tested.json");
    if(n<=0||n>int(maxManifest)||!io.receive(buffer,n)||!io.endResponse())return close(Result::BadChannel);
    Release r;
    if(!parse(reinterpret_cast<const char*>(buffer),n,io,r))return close(Result::BadChannel);
    if(r.build<=current)return close(Result::Current);
    if(r.build<=failedBuild)return close(Result::FailedBefore);
    status=copy(r);
    if(status==Result::Ready)status=readBack(r,store,false);
    if(status!=Result::Ready)return close(status);
    if(!io.poll()||!io.sameCard())return close(Result::Interrupted);
    candidate={r,gate.mode,io.now()};
    io.progress(gate.mode==Mode::Ask?Stage::Ask:Stage::Countdown,0,r.length);
    return Result::Ready;
  }
  template<class Store>
  Result install(Store &store,bool approved,bool cancel){
    if(!candidate.ready())return Result::Disabled;
    if(cancel)return close(Result::Aborted);
    const auto gate=io.gate();
    if(gate.mode!=candidate.mode||gate.check()!=Result::Ready)return close(Result::Interrupted);
    const uint32_t elapsed=io.now()-candidate.found;
    if(elapsed>=approvalMs)return close(Result::Expired);
    if(candidate.mode==Mode::Ask?!approved:elapsed<countdownMs)return Result::Busy;
    auto r=candidate.release;
    candidate.clear();
    auto abort=[&](Result why){store.abort();return close(why);};
    auto status=readBack(r,store,true);
    if(status!=Result::Ready)return abort(status);
    if(!io.poll()||!store.finish())return abort(Result::FailedWrite);
    for(uint32_t pos=0;pos<r.length;){
      if(!io.poll())return abort(Result::Interrupted);
      uint32_t n=r.length-pos;
      if(n>4096)n=4096;
      if(!store.read(pos,n))return abort(Result::FailedWrite);
      pos+=n;
      io.progress(Stage::Verify,pos,r.length);
    }
    if(!io.poll()||!io.sameCard()||!io.remember(r.build))return abort(Result::Interrupted);
    // commit() compares SHA-256 of the flashed slot before selecting it.
    if(!io.poll()||!store.commit(r.image))return abort(Result::FailedWrite);
    io.progress(Stage::Restart,r.length,r.length);
    return close(Result::Ready);
  }
};
} // namespace dot::air
