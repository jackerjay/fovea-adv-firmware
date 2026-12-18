#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace dot {
using Mask = uint64_t;
constexpr Mask keyMask(int i) { return Mask{1} << i; }
enum Key { Grave=0, Back=13, Tab=14, W=16, I=22, T=19, P=24, U=21, Fn=28, Shift=29, A=30, S=31, D=32, G=34,
           Up=39, Return=41, Ctrl=42, Opt=43, Alt=44, Left=52, Down=53, Right=54, Space=55 };
constexpr uint8_t usage[56] = {
  53,30,31,32,33,34,35,36,37,38,39,45,46,42,
  43,20,26, 8,21,23,28,24,12,18,19,47,48,49,
   0, 0, 4,22, 7, 9,10,11,13,14,15,51,52,40,
   0, 0, 0,29,27, 6,25, 5,17,16,54,55,56,44
};
struct Report {
  uint8_t mod=0, reserved=0, keys[6]={};
  bool operator==(const Report &r) const {
    if (mod!=r.mod) return false;
    for(int j=0;j<6;j++) if(keys[j]!=r.keys[j]) return false;
    return true;
  }
};
static_assert(sizeof(Report)==8, "HID boot keyboard");
inline uint8_t modifiers(Mask keys){
  // K12 Pro Mac order: Ctrl, Option, Command.
  return !!(keys&keyMask(Ctrl)) | (!!(keys&keyMask(Shift))<<1) |
         (!!(keys&keyMask(Opt))<<2) | (!!(keys&keyMask(Alt))<<3);
}
constexpr Mask modKeys=keyMask(Ctrl)|keyMask(Opt)|keyMask(Alt)|keyMask(Shift);
inline uint8_t functionUsage(int i){
  if(i>=1 && i<=12)return 57+i;
  switch(i){
    case Grave:return 53;
    case Back:return 76;
    case Up:case W:return 82;
    case Left:case A:return 80;
    case Down:case S:return 81;
    case Right:case D:return 79;
    default:return 0;
  }
}
// Each binding is a HID usage and a modifier mask. 0xffff inherits the
// standard key, not another user mapping (no cycles or permanent layer locks).
constexpr uint16_t inheritKey=0xffff;
enum DeviceKey { NavKey=1, VoiceKey, InfoKey, PairKey, ThemeKey, RouteKey };
inline bool reservedKey(int level,int i){
  return i==Fn || (level==1 && (i==Return||i==I||i==P||i==G||i==T||i==U||i==Space));
}
inline bool validKey(uint16_t v){
  if(v==inheritKey)return true;
  int code=v&255, arg=v>>8;
  return code==0 || (code>=4 && code<=115) || (code==241 && arg>=1 && arg<=3)
      || (code==242 && arg>=NavKey && arg<=RouteKey);
}
struct KeyMap {
  uint16_t values[4][56];
  KeyMap(){memset(values,255,sizeof(values));}
  uint16_t binding(int l,int i)const{
    if(values[l][i]!=inheritKey)return values[l][i];
    if(l>1)return binding(0,i);
    if(i==Fn)return 0;
    if(modKeys&keyMask(i))return uint16_t(modifiers(keyMask(i)))<<8;
    return l?functionUsage(i):i==Grave?41:usage[i];
  }
  bool valid()const{
    for(int l=0;l<4;l++)for(int i=0;i<56;i++)
      if(!validKey(values[l][i]) || (reservedKey(l,i)&&values[l][i]!=inheritKey))return false;
    return true;
  }
};
struct Keyboard {
  Mask last=0;
  uint16_t down[56]{};
  uint8_t stack[56]{},depth=0,active=0,action=0;
  Report read(Mask keys,const KeyMap &map){
    action=0;
    int n=0;
    for(int j=0;j<depth;j++)if(keys&keyMask(stack[j]))stack[n++]=stack[j];
    depth=n;
    // Treat Fn as a physical MO(1). The newest held switch wins, including
    // a switch pressed on L1. Releasing any switch preserves the order of
    // the rest. Already-down keys retain their original HID bindings.
    auto current=[&](){return depth?int(down[stack[depth-1]]>>8):0;};
    Mask pressed=keys&~last;
    auto push=[&](int i,uint16_t v){
      down[i]=v;stack[depth++]=i;pressed&=~keyMask(i);
    };
    if(pressed&keyMask(Fn))push(Fn,0x1f1);
    // Resolve all layer switches before characters, even if a later key
    // reveals a lower-index switch in the same hardware scan. Each switch
    // consumes one new physical key, so cycles cannot grow the stack.
    while(pressed){
      int i=0;
      for(;i<56;i++)if(pressed&keyMask(i)){
        uint16_t v=map.binding(current(),i);
        if((v&255)==241){push(i,v);break;}
      }
      if(i==56)break;
    }
    for(int i=0;i<56;i++)if(pressed&keyMask(i)){
      uint16_t v=down[i]=map.binding(current(),i);
      if((v&255)==242){
        Mask others=keys&~keyMask(i);
        for(int j=0;j<depth;j++)others&=~keyMask(stack[j]);
        if(!others)action=v>>8;
      }
    }
    active=current();last=keys;
    Report r;int count=0;
    for(int i=0;i<56;i++)if(i!=Fn&&(keys&keyMask(i))){
      uint8_t code=down[i]&255;
      if(code>=241)continue;
      if(!code){r.mod|=down[i]>>8;continue;}
      if(count==6)continue;
      r.mod|=down[i]>>8;
      if(!memchr(r.keys,code,count))r.keys[count++]=code;
    }
    return r;
  }
  Report read(Mask keys){static const KeyMap base;return read(keys,base);}
};
struct MicKey {
  uint8_t code=0,mod=0,source=0;
  static constexpr uint8_t presets[]={0,104,110,107,108,105,106,109,111,112,113,114,115};
  bool active()const{return mod||code;}
  bool usesG0()const{return source!=1;}
  bool usesSpace()const{return source!=0;}
  const char *trigger()const{return source==1?"Fn+Space":source==2?"G0 / Fn+Space":"G0";}
  Report report()const{Report r;r.mod=mod;r.keys[0]=code;return r;}
  bool valid()const{
    if(source>2)return false;
    if(!mod)return !code || (code>=104 && code<=115);
    if(!code)return mod==64 || mod==16;
    return mod<=15 && (mod&13) && ((code>=4&&code<=39) || code==44);
  }
  uint32_t pack()const{return 0xD2000000u|(uint32_t(source)<<16)|(mod<<8)|code;}
  static MicKey unpack(uint32_t v){
    MicKey k{uint8_t(v),uint8_t(v>>8),uint8_t(v>>16)};
    return (v>>24)==0xD2 && k.valid()?k:MicKey{};
  }
  void cycle(int delta){
    constexpr int n=sizeof(presets)+2;
    int i=0;
    if(!mod){while(i<n-2 && presets[i]!=code)i++;}
    else if(!code)i=mod==64?n-2:n-1;
    i=(i+delta+n)%n;
    code=i<n-2?presets[i]:0;mod=i<n-2?0:i==n-2?64:16;
  }
  bool capture(Mask down,Mask hit){
    uint8_t mods=modifiers(down);
    if(!(mods&13) || (down&keyMask(Fn)))return false;
    for(int i=0;i<56;i++)if((hit&keyMask(i)) && (down&~modKeys)==keyMask(i)){
      MicKey k{usage[i],mods,source};if(!k.code || !k.valid())return false;
      *this=k;return true;
    }
    return false;
  }
  void name(char *s,size_t n)const{
    if(!code){snprintf(s,n,"%s",!mod?"AUDIO ONLY":mod==64?"R-OPT":"R-CTRL");return;}
    if(!mod){snprintf(s,n,"F%d",code-91);return;}
    char c[2]={char(code<=29?'A'+code-4:code==39?'0':'1'+code-30),0};
    snprintf(s,n,"%s%s%s%s%s",mod&1?"Ctrl+":"",mod&2?"Shift+":"",mod&4?"Opt+":"",
             mod&8?"Cmd+":"",code==44?"Space":c);
  }
};

// One NVS write commits both shortcuts, their triggers, and the active profile.
// Bit 55 is outside the valid trigger range (0..2) in the second MicKey.
struct VoiceProfiles {
  MicKey hold{},type{25,5,0}; // Typeless: Left Ctrl + Left Option + V
  bool typeless=false;
  MicKey &current(){return typeless?type:hold;}
  const char *mode()const{return typeless?"TYPELESS":"HOLD";}
  void cycle(int delta){
    current().cycle(delta);
    if(typeless&&!type.active())type={25,5,type.source};
  }
  uint64_t pack()const{
    return uint64_t(hold.pack())|(uint64_t(type.pack())<<32)|(uint64_t(typeless)<<55);
  }
  static VoiceProfiles load(uint64_t saved,uint32_t legacy){
    VoiceProfiles p;
    if(saved){
      p.hold=MicKey::unpack(uint32_t(saved));
      p.type=MicKey::unpack(uint32_t(saved>>32)&~(1u<<23));
      p.typeless=bool((saved>>55)&1);
      if(p.pack()!=saved||!p.type.active())return {};
    }else{
      MicKey previous=MicKey::unpack(legacy);
      if(previous.code==25 && previous.mod==5){
        p.type=previous;p.typeless=true;
      }else p.hold=previous;
    }
    return p;
  }
};
}
