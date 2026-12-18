#include <cassert>
#include <initializer_list>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "Keys.hpp"
#include <utility>
#include "Codec.hpp"
using namespace dot;
int main() {
    Keyboard kbd;
    auto k = [&](Mask m){return kbd.read(m);};
    assert(k(keyMask(Space)).keys[0]==44);
    assert(k(keyMask(Return)).keys[0]==40);
    assert(k(keyMask(Tab)).keys[0]==43);
    assert(k(keyMask(Opt)|keyMask(35)).mod==4);
    assert(k(keyMask(Opt)|keyMask(35)).keys[0]==11);
    assert(k(keyMask(Shift)|keyMask(50)).mod==2);
    assert(k(keyMask(Alt)|keyMask(Ctrl)).mod==9);
    assert(k(keyMask(Fn)|keyMask(Left)).keys[0]==80);
    assert(k(keyMask(Left)).keys[0]==80);
    assert(k(0)==Report{});
    assert(k(keyMask(Grave)).keys[0]==41);
    k(0);assert(k(keyMask(Fn)|keyMask(Grave)).keys[0]==53);
    assert(k(keyMask(Fn)|keyMask(Back)).keys[0]==76);
    for(auto [key,code]:{std::pair<int,int>{W,82},{A,80},{S,81},{D,79}}){
        k(0);assert(k(keyMask(Fn)|keyMask(key)).keys[0]==code);
        assert(k(keyMask(key)).keys[0]==code);
        k(0);assert(k(keyMask(key)).keys[0]==usage[key]);
    }
    for(int i:{I,G,P,U,T,Space}){k(0);assert(k(keyMask(Fn)|keyMask(i))==Report{});}
    for(int j=1;j<=12;j++){
        k(0);assert(k(keyMask(Fn)|keyMask(j)).keys[0]==57+j);
    }
    MicKey mic;
    assert(mic.usesG0()&&!mic.usesSpace()&&!mic.active());
    mic.cycle(1);assert(mic.code==104);
    mic.cycle(1);assert(mic.code==110);
    char name[32];mic.name(name,sizeof(name));assert(!strcmp(name,"F19"));
    mic.source=1;assert(!mic.usesG0()&&mic.usesSpace());
    mic=MicKey::unpack(mic.pack());assert(mic.source==1&&mic.code==110);
    assert(!mic.capture(keyMask(A),keyMask(A)));
    assert(!mic.capture(keyMask(Opt)|keyMask(Return),keyMask(Return)));
    assert(mic.capture(keyMask(Ctrl)|keyMask(Opt)|keyMask(48),keyMask(48)));
    mic.name(name,sizeof(name));assert(!strcmp(name,"Ctrl+Opt+V"));
    assert(mic.report().mod==5 && mic.report().keys[0]==25);
    assert(!MicKey::unpack(0xffffffff).active());
    for(int j=0;j<30;++j){mic.cycle(1);assert(mic.valid());}
    assert(k(0)==Report{});
    assert(frameSamples(178)==160&&frameSamples(179)==320&&frameSamples(99)==160&&frameSamples(98)==0);
    for (int n:{160,320}){
        Ima ima;
        uint8_t out[176];int16_t pcm[320];
        for(int j=0;j<6;j++){
            for(int i=0;i<n;i++)pcm[i]=int16_t(16000*std::sin((j*n+i)*6.283185307179586*440/16000));
            int size=ima.pack(out,pcm,n,12345,j);
            assert(size==n/2+16&&get32(out+2)==12345&&get16(out+6)==j&&get16(out+8)==n);
            if(std::fwrite(out,1,size,stdout)!=size_t(size))return 1;
        }
    }
}
