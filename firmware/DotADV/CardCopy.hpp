#pragma once
#include "Codec.hpp"
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

// C1 is carried exclusively inside an authenticated H4/U4 frame of type 8.
// No remote paths, read, delete, overwrite, enumeration, or format operation.
namespace dot::card {
enum Result : uint8_t { Ok, NoCard, ReadOnly, Changed, Full, IO, Busy, Invalid, Stale };
enum Op : uint8_t { Open=1, Start, Data, Commit, Close };
constexpr size_t limit=65536;
constexpr size_t ackSize=14;
template<class CID>
bool sameCard(const CID &a,const CID &b){
  return a.serial!=0 && a.serial==b.serial && a.mfg_id==b.mfg_id &&
    a.oem_id==b.oem_id && a.date==b.date && a.revision==b.revision &&
    !memcmp(a.name,b.name,sizeof(a.name));
}
inline void wipe(void *ptr,size_t n){
  auto p=static_cast<volatile uint8_t*>(ptr);while(n--)*p++=0;
}
inline void hex(char *dst,const uint8_t *src,int n){
  static constexpr char digits[]="0123456789abcdef";
  for(int i=0;i<n;++i){*dst++=digits[src[i]>>4];*dst++=digits[src[i]&15];}
  *dst=0;
}
inline int fileStat(const char *path,struct stat *s){
#ifdef ARDUINO
  // FAT volumes on ESP32 have no symbolic links.
  return stat(path,s);
#else
  return lstat(path,s);
#endif
}
inline Result error(){
  if(errno==ENOSPC)return Full;
  if(errno==EROFS||errno==EACCES)return ReadOnly;
  return IO;
}
// The storage adapter mounts a fresh volume and compares its CID before
// calling this code. The directory is fixed, the ID comes from local storage.
template<class Alive>
Result writeFile(const char *root,const uint8_t *id,const uint8_t *data,size_t n,Alive alive){
  if(!alive())return Stale;
  char folder[64],name[33],part[112],dest[112];
  if(snprintf(folder,sizeof(folder),"%s/FOVEA",root)>=int(sizeof(folder)))return Invalid;
  if(mkdir(folder,0700) && errno!=EEXIST)return error();
  struct stat st{};
  if(fileStat(folder,&st) || !S_ISDIR(st.st_mode))return IO;
  hex(name,id,16);
  snprintf(part,sizeof(part),"%s/%s.tmp",folder,name);
  snprintf(dest,sizeof(dest),"%s/%s.txt",folder,name);
  if(!fileStat(dest,&st)||errno!=ENOENT)return IO;
  if(!alive())return Stale;
  int fd=open(part,O_WRONLY|O_CREAT|O_EXCL,0600);
  if(fd<0)return error();
  // The activation probe creates, reads and removes a single non-sensitive byte.
  uint8_t marker=0x43;
  const bool probe=!data;
  if(probe){data=&marker;n=1;}
  Result status=Ok;
  for(size_t offset=0;offset<n;){
    if(!alive()){status=Stale;break;}
    const size_t count=n-offset>1024?1024:n-offset;
    const auto wrote=write(fd,data+offset,count);
    if(wrote!=ssize_t(count)){status=wrote>=0?Full:error();break;}
    offset+=count;
  }
  if(status==Ok && fsync(fd))status=error();
  if(close(fd) && status==Ok)status=IO;
  if(status==Ok){
    fd=open(part,O_RDONLY);
    if(fd<0)status=IO;
    else{
      uint8_t check[512];
      for(size_t offset=0;offset<n;){
        if(!alive()){status=Stale;break;}
        const size_t count=n-offset>sizeof(check)?sizeof(check):n-offset;
        if(read(fd,check,count)!=ssize_t(count)||memcmp(check,data+offset,count)){status=IO;break;}
        offset+=count;
      }
      if(status==Ok && read(fd,check,1)!=0)status=IO;
      wipe(check,sizeof(check));
      if(close(fd))status=IO;
    }
  }
  if(status==Ok&&!probe){
    if(!fileStat(dest,&st)||errno!=ENOENT)status=IO;
    else if(!alive())status=Stale;
    else if(!rename(part,dest))return Ok;
    else status=error();
  }
  if(unlink(part)&&status==Ok)status=IO;
  return status;
}

template<class Storage>
struct Receiver {
  Storage storage{};
  uint8_t grant[8]{},id[16]{};
  uint8_t *body=nullptr;
  uint32_t total=0,offset=0,last=0;
  bool armed=false;
  Receiver()=default;
  Receiver(const Receiver&)=delete;
  Receiver& operator=(const Receiver&)=delete;
  ~Receiver(){reset();}
  void discard(){
    if(body){wipe(body,total);free(body);body=nullptr;}
    offset=total=0;
  }
  void reset(){discard();armed=false;memset(grant,0,sizeof(grant));}
  void expire(uint32_t now){if(body && now-last>=6000)reset();}
  template<class Alive>
  Result apply(const uint8_t *p,size_t n,uint32_t now,Alive alive){
    expire(now);
    if(n<9||n>197||!alive())return Invalid;
    if(p[0]==Open && n==9){
      reset();
      memcpy(grant,p+1,8);
      if(!get32(grant)&&!get32(grant+4))return Invalid;
      uint8_t probe[16]{};
      memcpy(probe,grant,8);
      const auto result=storage.store(probe,nullptr,0,alive);
      armed=result==Ok;
      return result;
    }
    if(!armed || memcmp(grant,p+1,8))return Stale;
    if(p[0]==Close && n==9){reset();return Ok;}
    last=now;
    if(p[0]==Start && n==29 && !body){
      uint32_t size=get32(p+25);
      if(!size||size>limit)return Invalid;
#ifdef ARDUINO
      if(ESP.getFreeHeap()<size+32768)return Busy;
#endif
      body=static_cast<uint8_t*>(malloc(size));
      if(!body)return Busy;
      total=size;offset=0;memcpy(id,p+9,16);return Ok;
    }
    if(p[0]==Data && n>13 && body && get32(p+9)==offset && n-13<=total-offset){
      if(memchr(p+13,0,n-13))return Invalid;
      memcpy(body+offset,p+13,n-13);offset+=n-13;return Ok;
    }
    if(p[0]==Commit && n==9 && body && offset==total){
      const auto result=storage.store(id,body,total,alive);
      discard();return result;
    }
    return Invalid;
  }
  template<class Alive>
  void receive(const uint8_t *p,size_t n,uint8_t *reply,uint32_t now,Alive alive){
    memset(reply,0,ackSize);
    if(n>=9){reply[0]=p[0];memcpy(reply+2,p+1,8);}
    const auto result=apply(p,n,now,alive);
    if(result!=Ok)reset();
    reply[1]=result;
    put32(reply+10,offset);
  }
};
}
