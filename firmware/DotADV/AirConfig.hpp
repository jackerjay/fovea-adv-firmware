#pragma once
#include "AirUpdate.hpp"
#include "Keys.hpp"
namespace dot::air {
// The operator supplies host[/directory]. The protocol, filenames and
// channel are fixed. No credentials, query, fragments or relative paths.
inline bool source(const char *text){
  if(!text||!*text)return false;
  size_t segment=0;bool path=false;
  for(size_t i=0;text[i];++i){
    char c=text[i];
    if(c=='/'||(!path&&c=='.')){
      if(!segment||text[i-1]=='-')return false;
      path=path||c=='/';segment=0;continue;
    }
    if(!(c>='a'&&c<='z')&&!(c>='A'&&c<='Z')&&!(c>='0'&&c<='9')&&
       !(c=='-'&&segment)&&!(path&&c=='_'))return false;
    if(++segment>63)return false;
  }
  return segment&&text[strlen(text)-1]!='-';
}
template<size_t N> inline bool printable(const char (&s)[N]){
  for(char c:s){
    if(!c)return true;
    if(c<32||c>126)return false;
  }
  return false;
}
// UTF-8 networks are selected by scan. Never accept control characters,
// embedded NULs, overlong encodings, surrogates or invalid scalar values.
inline bool networkName(const char (&s)[33]){
  const auto *p=reinterpret_cast<const uint8_t*>(s);
  for(size_t i=0;i<33;){
    uint8_t c=p[i++];
    if(!c)return true;
    if(c<32||c==127)return false;
    if(c<128)continue;
    if(c<194||c>244)return false;
    int extra=c<224?1:c<240?2:3;
    if(i+extra>32||(c==224&&p[i]<160)||(c==237&&p[i]>=160)||
       (c==240&&p[i]<144)||(c==244&&p[i]>=144))return false;
    while(extra--)if((p[i++]&192)!=128)return false;
  }
  return false;
}
inline constexpr char githubOrigin[]="raw.githubusercontent.com/jackerjay/fovea-adv-firmware/refs/heads/codex/updates";
struct Settings {
  uint8_t schema=1;
  Mode mode=Mode::Off;
  char ssid[33]{},pass[64]{},origin[128]{};
  void defaultOrigin(){
    static_assert(sizeof(githubOrigin)<=sizeof(origin));
    if(!*origin&&mode==Mode::Off)memcpy(origin,githubOrigin,sizeof(githubOrigin));
  }
  bool valid()const{
    return schema==1&&uint8_t(mode)<=uint8_t(Mode::Automatic)&&
      networkName(ssid)&&printable(pass)&&printable(origin);
  }
  bool complete()const{
    return valid()&&ssid[0]&&strlen(pass)>=8&&source(origin);
  }
};
inline char character(Mask hit,Mask held){
  const char lower[]="`1234567890-=\0\0qwertyuiop[]\\\0\0asdfghjkl;'\0\0\0\0zxcvbnm,./ ";
  const char upper[]="~!@#$%^&*()_+\0\0QWERTYUIOP{}|\0\0ASDFGHJKL:\"\0\0\0\0ZXCVBNM<>? ";
  static_assert(sizeof(lower)==57&&sizeof(upper)==57,"physical matrix");
  hit&=~keyMask(Shift);
  if(!hit||(hit&(hit-1))||(held&(keyMask(Ctrl)|keyMask(Alt)|keyMask(Opt))))return 0;
  int index=__builtin_ctzll(hit);
  return index<56?(held&keyMask(Shift)?upper:lower)[index]:0;
}
inline bool due(uint32_t now,uint32_t lastActivity,uint32_t lastCheck,bool checked){
  return uint32_t(now-lastActivity)>=30000&&(!checked||uint32_t(now-lastCheck)>=6*60*60*1000u);
}
} // namespace dot::air
