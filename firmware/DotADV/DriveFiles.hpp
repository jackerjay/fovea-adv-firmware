#pragma once
#include "CardCopy.hpp"
#include <dirent.h>

// Drive v1 is separate from C1. Only an authenticated, encrypted connection
// can address files. Never give the host a raw VFS path or format a volume.
namespace dot::drive {
enum Command : uint8_t {
  Status=1, Scan, Join, Rejoin, Leave, Forget, Channel,
  Mount=10, List, Folder, Move, Remove, Download, Upload, Read, Write, Finish, Abort, Eject
};
enum Code : uint8_t {
  OK, Missing, Locked, Changed, Full, IO, Busy, Invalid, Stale, Exists, NotEmpty, Offline, Failed
};
constexpr size_t block=4096, plain=block+16, sealed=plain+16;
constexpr size_t pathLimit=768;
inline bool relative(const uint8_t *p,size_t n){
  if(!n||n>pathLimit)return false;
  size_t part=0;
  for(size_t i=0;i<n;i++){
    uint8_t c=p[i];
    if(c=='/'){
      if(!part||p[i-1]=='.'||p[i-1]==' ')return false;
      part=0;
    }else if(++part>255||c<32||c==127||strchr("\\:*?\"<>|",c))return false;
  }
  return part&&p[n-1]!='.'&&p[n-1]!=' ';
}
inline Code error(){
  if(errno==EEXIST)return Exists;
  if(errno==ENOTEMPTY)return NotEmpty;
  return Code(card::error());
}
inline bool absent(const char *path){
  struct stat st{};
  if(!card::fileStat(path,&st)){errno=EEXIST;return false;}
  return errno==ENOENT;
}
inline bool rooted(const char *root,const uint8_t *p,size_t n,char *dst){
  if(n&&!relative(p,n))return false;
  size_t m=strlen(root);
  if(m>64)return false;
  memcpy(dst,root,m+1);
  if(n){dst[m++]='/';memcpy(dst+m,p,n);dst[m+n]=0;}
#ifndef ARDUINO
  // Host fixtures may contain symlinks. FAT cannot contain links.
  for(size_t i=m;i<=m+n;i++)if(dst[i]=='/'||!dst[i]){
    char c=dst[i];dst[i]=0;
    struct stat st{};
    bool link=!lstat(dst,&st)&&S_ISLNK(st.st_mode);
    dst[i]=c;
    if(link)return false;
  }
#endif
  return true;
}
inline void put64(uint8_t *out,uint64_t v){
  put32(out,uint32_t(v));put32(out+4,uint32_t(v>>32));
}
// Disk supplies identity-checked mount/close, free space and a random ID.
// One transaction owns the mounted card until close, disconnect or timeout.
template<class Disk>
struct Files {
  Disk disk;
  int fd=-1;
  uint32_t remaining=0,expected=0,token=0;
  bool writing=false;
  char dest[pathLimit+66]{},part[96]{};
  bool open()const{return fd>=0;}
  void cancel(){
    if(open())::close(fd);
    fd=-1;
    if(writing&&disk.close()&&disk.mount(false)==OK&&disk.present())unlink(part);
    writing=false;remaining=0;disk.close();
  }
  Code list(char *path,uint32_t skip,uint8_t *out,size_t &n){
    DIR *dir=opendir(path);
    if(!dir)return error();
    n=2;out[1]=0;
    Code result=OK;
    size_t len=strlen(path);
    for(;;){
      errno=0;
      auto *entry=readdir(dir);
      if(!entry){if(errno)result=IO;break;}
      const char *name=entry->d_name;
      if(!strcmp(name,".")||!strcmp(name,".."))continue;
      if(skip){--skip;continue;}
      size_t count=strlen(name);
      if(count>255||!count){result=Invalid;break;}
      if(n+6+count>plain){out[1]=1;break;}
      struct stat st{};
      if(len+1+count>=sizeof(dest)){result=Invalid;break;}
      path[len]='/';memcpy(path+len+1,name,count+1);
      if(card::fileStat(path,&st)){result=error();break;}
      path[len]=0;
      out[n++]=S_ISDIR(st.st_mode);
      put32(out+n,uint32_t(st.st_size));n+=4;
      out[n++]=uint8_t(count);memcpy(out+n,name,count);n+=count;
    }
    if(closedir(dir))return IO;
    return result;
  }
  Code operation(uint8_t cmd,const uint8_t *p,size_t len,uint8_t *out,size_t &n){
    n=1;
    if(!disk.present())return Changed;
    if(open()){
      if(cmd==Read&&!writing&&!len&&remaining){
        size_t want=remaining>block?block:remaining;
        auto got=::read(fd,out+1,want);
        if(got<=0)return IO;
        n+=got;remaining-=got;return OK;
      }
      if(cmd==Write&&writing&&len&&len<=block&&len<=remaining){
        if(::write(fd,p,len)!=ssize_t(len))return error();
        remaining-=len;return OK;
      }
      if(cmd!=Finish||len||remaining)return Invalid;
      int old=fd;fd=-1;
      bool ok=!writing||!fsync(old);
      if(::close(old)||!ok||!disk.close())return IO;
      // A cached CSD/CID is insufficient after a long transfer. Reinitialize
      // before publishing a file, even if the card slot remained powered.
      auto check=disk.mount(false);
      if(check!=OK)return check;
      if(writing){
        struct stat st{};
        if(card::fileStat(part,&st)||uint64_t(st.st_size)!=expected)return IO;
        if(!absent(dest)||rename(part,dest))return error();
        writing=false;
      }
      return OK;
    }
    if(cmd==Mount&&!len){
      uint64_t total=0,free=0;
      if(!disk.capacity(total,free)||free>total||!total)return IO;
      token=disk.random();if(!token)return IO;
      put32(out+1,token);put64(out+5,total);put64(out+13,free);
      n=21;return OK;
    }
    uint32_t value=0;
    if(cmd==List||cmd==Upload){
      if(len<4)return Invalid;
      value=get32(p);p+=4;len-=4;
    }
    if(!len&&cmd!=List)return Invalid;
    if(cmd==Move){
      auto sep=static_cast<const uint8_t*>(memchr(p,0,len));
      char other[sizeof(dest)];
      if(!sep||sep==p||sep==p+len-1||!rooted(disk.root,p,sep-p,dest)||
         !rooted(disk.root,sep+1,p+len-sep-1,other))return Invalid;
      return absent(other)&&!rename(dest,other)?OK:error();
    }
    if(!rooted(disk.root,p,len,dest))return Invalid;
    if(cmd==List)return list(dest,value,out,n);
    if(cmd==Folder)return mkdir(dest,0700)?error():OK;
    if(cmd==Upload){
      uint64_t total=0,free=0;
      if(!disk.capacity(total,free))return IO;
      if(value>free)return Full;
      if(!absent(dest))return error();
      snprintf(part,sizeof(part),"%s/FV%06lx.TMP",disk.root,(unsigned long)(disk.random()&0xffffff));
      fd=::open(part,O_CREAT|O_EXCL|O_WRONLY,0600);
      if(fd<0)return error();
      writing=true;remaining=expected=value;return OK;
    }
    struct stat st{};
    if(card::fileStat(dest,&st))return error();
    if(cmd==Remove)return (S_ISDIR(st.st_mode)?rmdir(dest):unlink(dest))?error():OK;
    if(cmd!=Download||!S_ISREG(st.st_mode)||uint64_t(st.st_size)>UINT32_MAX)return Invalid;
    fd=::open(dest,O_RDONLY);
    if(fd<0)return error();
    remaining=uint32_t(st.st_size);put32(out+1,remaining);n=5;return OK;
  }
  size_t request(const uint8_t *in,size_t len,uint8_t *out){
    if(!len){out[0]=Invalid;return 1;}
    uint8_t cmd=*in++;--len;
    if(cmd==Mount){
      if(len||open()){out[0]=Busy;return 1;}
      token=0;
    }else{
      if(len<4||!token||get32(in)!=token){out[0]=Stale;return 1;}
      in+=4;len-=4;
      if(cmd==Abort&&!len){cancel();out[0]=OK;return 1;}
    }
    size_t n=1;
    Code c=open()?OK:disk.mount(cmd==Mount);
    if(c==OK)c=operation(cmd,in,len,out,n);
    if(c!=OK)cancel();
    else if(!open()&&!disk.close())c=IO;
    if(c==Changed||c==Missing)token=0;
    out[0]=c;
    return c==OK?n:1;
  }
};
} // namespace dot::drive
