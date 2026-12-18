// Decode using the production run iterator. This SHA-256 covers the original
// 0.4.3 RGB332 bytes in theme, state, then scanline order (including aliases).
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
  const uint8_t old[]={
    0xd9,0xb9,0x3a,0x1c,0xa5,0x07,0x6a,0xe3,0x5e,0xcc,0x42,0x56,0x75,0x03,0x9e,0x91,
    0xed,0x11,0x6b,0xa3,0x26,0x3c,0x8b,0x3d,0x6e,0x10,0xed,0x5a,0x0a,0xf7,0xd2,0x72
  };
  assert(!memcmp(digest,old,sizeof(old)));
}
