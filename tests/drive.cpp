// Real DriveFiles operations on a disposable directory. No USB, BLE or SD.
#include <cassert>
#include <filesystem>
#include <fstream>
#include <vector>
#include "DriveFiles.hpp"
#include "AirConfig.hpp"
namespace fs=std::filesystem;
using namespace dot;
using namespace dot::drive;
struct Disk {
  const char *root=nullptr;
  bool available=true,same=true;
  uint32_t serial=1;
  Code mount(bool check){return !available?Missing:(!check&&!same)?Changed:OK;}
  bool capacity(uint64_t &size,uint64_t &free){size=1ULL<<36;free=1ULL<<30;return true;}
  uint32_t random(){return ++serial;}
  bool present(){return same;}
  bool close(){return true;}
};

int main(){
  char temp[]="/tmp/fadv-files.XXXXXX";assert(mkdtemp(temp));
  fs::path base(temp);
  Files<Disk> f;f.disk.root=temp;
  uint8_t out[plain]{};
  size_t n=0;uint32_t token=0;
  auto cmd=[&](int op,std::string body="",Code want=OK){
    std::vector<uint8_t> req(op==Mount?1:5);
    req[0]=op;if(op!=Mount)put32(&req[1],token);
    req.insert(req.end(),body.begin(),body.end());
    n=f.request(req.data(),req.size(),out);
    assert(n>0&&n<=plain&&out[0]==want);
    if(op==Mount&&want==OK)token=get32(out+1);
  };
  auto u32=[](uint32_t v){uint8_t s[4];put32(s,v);return std::string((char*)s,4);};
  f.disk.available=false;cmd(Mount,"",Missing);f.disk.available=true;cmd(Mount);
  assert(token&&n==21&&get32(out+9)==16&&get32(out+13)==1u<<30);
  cmd(Folder,"目录");
  for(auto bad:{"../bad",".","/","x/../a","x//y","C:\\bad","a. ","foo\\b","./a"})cmd(Folder,bad,Invalid);
  fs::create_directory_symlink("/tmp",base/"link");cmd(Remove,"link",Invalid);fs::remove(base/"link");
  cmd(Upload,u32(1u<<31)+"huge",Full);
  std::string data(block,0);for(size_t i=0;i<block;i++)data[i]=char(i);
  cmd(Upload,u32(block+1)+"目录/log.bin");
  cmd(Write,data);assert(!fs::exists(base/"目录/log.bin"));
  cmd(Finish,"",Invalid);assert(fs::is_empty(base/"目录"));
  cmd(Upload,u32(block+1)+"目录/log.bin");cmd(Write,data);cmd(Write,"X");cmd(Finish);
  cmd(Upload,u32(0)+"目录/log.bin",Exists);
  cmd(Download,"目录/log.bin");assert(n==5&&get32(out+1)==block+1);
  cmd(Read);assert(n==block+1&&!memcmp(out+1,data.data(),block));cmd(Read);assert(n==2&&out[1]=='X');cmd(Finish);
  cmd(List,u32(0)+"目录");
  assert(out[1]==0&&out[2]==0&&out[7]==7&&get32(out+3)==block+1);
  cmd(Remove,"目录",NotEmpty);
  cmd(Move,std::string("目录/log.bin")+char(0)+"moved.bin");
  cmd(Remove,"目录");cmd(Remove,"moved.bin");
  cmd(Upload,u32(4)+"partial");cmd(Write,"A");cmd(drive::Abort);assert(fs::is_empty(base));
  cmd(Upload,u32(0)+"empty");cmd(Finish);cmd(Download,"empty");cmd(Finish);
  cmd(Remove,"empty");f.disk.same=false;cmd(Folder,"no",Changed);cmd(Folder,"no",Stale);
  f.disk.same=true;cmd(Mount);token--;cmd(Remove,"foo",Stale);token++;
  for(int i=0;i<200;i++)std::ofstream(base/("sample-very-long-name-"+std::to_string(i)));
  unsigned total=0;
  do{
    cmd(List,u32(total));
    for(size_t i=2;i<n;i+=6+out[i+5]){assert(i+6+out[i+5]<=n);++total;}
  }while(out[1]);
  assert(total==200);
  fs::remove_all(base);
  air::Settings s;strcpy(s.ssid,"家里 Wi-Fi");assert(s.valid());
  strcpy(s.ssid,"\xC0\x80");assert(!s.valid());
  strcpy(s.ssid,"\n");assert(!s.valid());
  puts("PASS FAD1 card operations, interruption, stale session, pagination and UTF-8 SSIDs");
}
