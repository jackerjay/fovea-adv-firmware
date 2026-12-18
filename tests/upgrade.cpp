// Host peer for the production Mac transfer loop. Simulate only flash, button,
// clock and signature validation. The receiver and progress logic are real.
#include <cassert>
#include <cstdio>
#include <vector>
#include <CommonCrypto/CommonDigest.h>
#include "Upgrade.hpp"
using namespace dot;
namespace dot {
extern "C" void box(int,int,int,int,int){}
extern "C" void segment(int,int,int,int,int){}
extern "C" void label(int,int,int,int,const char*){}
extern "C" void field(int,int,int,int,int){}
extern "C" int activeKey(int){return 0;}
extern "C" int amplitude(int){return 0;}
}
struct Storage {
    int starts=0,switched=0,restarts=0;
    std::vector<uint8_t> bytes,readback;
    bool check(const uint8_t *p){return p[52]!=0;}
    bool begin(uint32_t){starts++;return true;}
    bool write(const uint8_t *p,size_t n){bytes.insert(bytes.end(),p,p+n);return true;}
    bool finish(){return true;}
    bool read(uint32_t off,uint32_t n){
        assert(off==readback.size()&&n<=4096&&off+n<=bytes.size());
        readback.insert(readback.end(),bytes.begin()+off,bytes.begin()+off+n);
        return true;
    }
    bool commit(const uint8_t *expected){
        uint8_t sha[32];CC_SHA256(readback.data(),CC_LONG(readback.size()),sha);
        if(memcmp(sha,expected,sizeof(sha)))return false;
        ++switched;return true;
    }
    void abort(){assert(!switched);}
    void restart(){assert(switched==1);++restarts;}
};

int main(int argc,char **argv){
    Upgrade<Storage> u;
    using U=Upgrade<Storage>;
    uint8_t data[256]{1},out[6]{};
    if(argc>1&&!strcmp(argv[1],"build")){
        printf("%u\n",unsigned(firmwareBuild));
        return 0;
    }
    if(argc>1&&!strcmp(argv[1],"peer")){
        uint32_t now=0;
        while(int n=getchar()+1){
            n--;
            if(fread(data,1,n,stdin)!=size_t(n))return 2;
            now+=u.state==U::Ask?400:2;
            u.poll(now,true,u.state==U::Ask,false);
            u.receive(data,n,out,now,true);
            fwrite(out,1,6,stdout);fflush(stdout);
            if(u.state==U::Reboot){
                u.poll(now+800,false,false,false);
                assert(u.store.restarts==1);
                return 0;
            }
        }
        return u.store.switched?3:0;
    }
    memcpy(data+1,"FADV8M01",8);put32(data+9,firmwareBuild);put32(data+13,512);
    data[53]=1;
    u.receive(data,129,out,0,true);assert(out[1]==6&&!u.active());
    put32(data+9,firmwareBuild+1);
    u.receive(data,129,out,0,false);assert(out[1]==5&&!u.active());
    data[53]=0;u.receive(data,129,out,0,true);assert(out[1]==6&&!u.active());
    data[53]=1;
    u.receive(data,129,out,0,true);assert(u.state==U::Ask);
    u.poll(10,true,true,false);assert(!u.store.starts);
    u.poll(400,true,false,true);assert(u.state==U::Error&&!u.store.starts);
    u.poll(2400,true,false,false);assert(!u.active());
    u.receive(data,129,out,2500,true);
    u.poll(3000,true,true,false);assert(u.store.starts==1);
    uint8_t bad[]={3,1,0,0,0,42};
    u.receive(bad,sizeof(bad),out,3100,true);
    assert(u.state==U::Error&&u.store.bytes.empty());
    u.poll(5100,true,false,false);
    u.receive(data,129,out,5200,true);u.poll(5700,true,true,false);
    u.poll(5800,false,false,false);assert(u.state==U::Error&&!u.store.switched);
    u.poll(8000,true,false,false);u.receive(data,129,out,8100,true);
    u.poll(12000,true,false,false);assert(u.state==U::Error&&!u.store.switched);
    Progress p{UpgradeStep::Write,1,3};
    assert(p.percent()==33);
    p.total=0;assert(p.percent()==-1);
    p.count=4;p.total=3;assert(p.percent()==-1);
    startup::Intro intro;intro.begin(0xfffffffc);
    assert(!intro.dismiss(120,false)&&intro.dismiss(1600,false)&&!intro.visible);
}
