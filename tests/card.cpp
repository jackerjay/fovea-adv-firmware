// Portable device-side C1 checks. No hardware, network or user files.
#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "CardCopy.hpp"
namespace fs=std::filesystem;
using namespace dot;
using namespace dot::card;
struct Memory {
  bool enabled=false;
  int commits=0;
  template<class Alive>
  Result store(const uint8_t*,const uint8_t *body,size_t n,Alive alive){
    assert(alive());
    if(!body){enabled=true;return Ok;}
    assert(enabled && n==3&&!memcmp(body,"abc",3));++commits;return Ok;
  }
};
int main(){
  Receiver<Memory> rx;
  uint8_t data[198]={},ack[ackSize];
  auto request=[&](Op op,size_t size,uint32_t ms=100){
    data[0]=op;
    rx.receive(data,size,ack,ms,[]{return true;});
    return ack[1];
  };
  data[1]=1;
  put32(data+25,3);
  assert(request(Start,29)==Stale);
  assert(!request(Open,9));
  assert(!request(Start,29));
  assert(request(Commit,9)==Invalid);
  assert(!rx.armed&&!rx.body);
  auto start=[&](){
    data[1]=1;put32(data+25,3);
    assert(request(Open,9)==Ok&&request(Start,29)==Ok);
    put32(data+9,0);memcpy(data+13,"abc",3);
  };
  start(); data[1]=9;
  assert(request(Data,16)==Stale);
  start(); assert(request(Data,17)==Invalid);
  start(); assert(request(Data,16,6200)==Stale);
  start(); data[14]=0;assert(request(Data,16)==Invalid);
  start(); put32(data+9,1);assert(request(Data,15)==Invalid);
  start(); assert(request(Data,16)==Ok);assert(request(Data,16)==Invalid);
  start(); assert(request(Data,16)==Ok);assert(request(Close,9)==Ok);
  assert(request(Commit,9)==Stale&&rx.storage.commits==0);
  start(); assert(request(Data,16)==Ok&&get32(ack+10)==3);
  assert(request(Commit,9)==Ok&&rx.storage.commits==1);
  assert(request(Commit,9)==Invalid&&rx.storage.commits==1);
  assert(request(Open,9)==Ok);
  put32(data+25,limit+1);assert(request(Start,29)==Invalid);
  assert(request(Open,198)==Invalid);
  char dir[]="/tmp/fovea-c1-XXXXXX";
  assert(mkdtemp(dir));
  fs::path root=dir;
  uint8_t id[16]={};
  std::vector<uint8_t> buf(limit,65);
  auto alive=[](){return true;};
  assert(writeFile(dir,id,nullptr,0,alive)==Ok&&fs::is_empty(root/"FOVEA"));
  assert(writeFile(dir,id,buf.data(),limit,alive)==Ok);
  auto final=root/"FOVEA"/(std::string(32,'0')+".txt");
  assert(fs::file_size(final)==limit);
  assert(writeFile(dir,id,buf.data(),1,alive)==IO);
  assert(fs::file_size(final)==limit);
  id[0]=1;
  auto other=root/"FOVEA"/("01"+std::string(30,'0')+".tmp");
  std::ofstream(other)<<"user";
  assert(writeFile(dir,id,buf.data(),limit,alive)==IO&&fs::file_size(other)==4);
  id[0]=2;
  int before=6;
  assert(writeFile(dir,id,buf.data(),limit,[&](){return --before>0;})==Stale);
  assert(std::distance(fs::directory_iterator(root/"FOVEA"),fs::directory_iterator{})==2);
  fs::remove_all(root);
  puts("PASS C1 device: grant, offsets, timeout, revocation, 64 KiB readback, collision and partial cleanup");
}
