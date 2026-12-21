// Decode using the production run iterator. This SHA-256 covers the 0.4.14 Claude starburst and the other 12 original
// RGB332 companions in theme, state, then scanline order (including aliases).
#include <cassert>
#include <cstring>
#include <vector>
#include <CommonCrypto/CommonDigest.h>
#include "FirmwareView.hpp"

namespace dot {
extern "C" void box(int,int,int,int,int){}
extern "C" void segment(int,int,int,int,int){}
extern "C" void label(int,int,int,int,const char*){}
extern "C" void field(int,int,int,int,int){}
extern "C" int activeKey(int){return 0;}
extern "C" int amplitude(int){return 0;}
}

int main(){
  std::vector<uint8_t> pixels;
  for(const auto &tile:dot::tiles)for(const auto *frame:tile.pixels){
    const auto start=pixels.size();
    dot::paintTile(frame,[&](int x,int y,int length,int value){
      assert(length>0 && x+length<=84 && pixels.size()==start+y*84+x);
      pixels.insert(pixels.end(),length,uint8_t(value));
    });
  }
  assert(pixels.size()==13*6*84*84);
  uint8_t digest[32];
  CC_SHA256(pixels.data(),pixels.size(),digest);
  const uint8_t expected[]={
    0xa7,0x5a,0xfe,0xcb,0x27,0x2b,0x17,0x6b,0x41,0xb8,0x25,0x43,0x79,0x6f,0x8b,0xac,
    0xa8,0xe1,0x17,0xa8,0x35,0xb5,0x27,0x29,0x50,0xc9,0xb9,0x09,0xff,0xf6,0x1b,0x0c
  };
  assert(!memcmp(digest,expected,sizeof(expected)));
}
