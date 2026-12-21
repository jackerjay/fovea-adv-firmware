#pragma once
#include "AirConfig.hpp"
#include "Face.hpp"
#include "Theme.hpp"

namespace dot::air {
enum Entry { Strategy, Network, Password, Origin, Run, Forget, Entries };
enum class Choice { Stay, Back, Start, Save, Erase };
constexpr int pageID=16;
inline const char *modeName(Mode mode){
  if(mode==Mode::Ask)return ui("下载后询问","Ask after download");
  if(mode==Mode::Automatic)return ui("空闲时自动安装","Install when idle");
  return ui("关闭","Off");
}
inline const char *statusName(Result r){
  switch(r){
    case Result::NoCard:return ui("插入可写 SD 卡后可用","Insert a writable SD card");
    case Result::Full:return ui("卡空间不足","Card full");
    case Result::ReadOnly:return ui("SD 卡不可写","Card is read-only");
    case Result::Changed:return ui("卡片变更，已停止","Card changed");
    case Result::Offline:return ui("检查网络和更新地址","Check network and server");
    case Result::Current:return ui("已是最新版本","Up to date");
    case Result::Rejected:case Result::BadChannel:return ui("签名或版本验证失败","Invalid signed update");
    case Result::BrokenFile:return ui("卡上文件校验失败","Card file check failed");
    case Result::FailedWrite:return ui("更新失败，保留原版","Update failed");
    case Result::FailedBefore:return ui("已跳过失败的版本","Skipped failed update");
    case Result::Interrupted:case Result::Aborted:return ui("已停止更新","Update stopped");
    case Result::Expired:return ui("确认已超时","Approval timed out");
    case Result::LowPower:return ui("请充电后重试","Charge and try again");
    case Result::Busy:return ui("设备忙，稍后重试","Busy, try later");
    case Result::Ready:return ui("已就绪","Ready");
    default:return ui("请先配置并开启更新","Set up and enable updates");
  }
}
inline const char *stepName(Stage step){
  switch(step){
    case Stage::Card:return ui("检查 SD 卡","Checking card");
    case Stage::Network:return ui("连接 Wi-Fi","Connecting");
    case Stage::Check:return ui("检查更新","Checking");
    case Stage::Download:return ui("下载到 SD 卡","Downloading");
    case Stage::ReadBack:return ui("校验缓存","Checking download");
    case Stage::Ask:return ui("现在安装？","Install now?");
    case Stage::Countdown:return ui("即将自动安装","Installing soon");
    case Stage::Write:return ui("写入备用分区","Installing");
    case Stage::Verify:return ui("回读校验","Verifying");
    case Stage::Restart:return ui("重启中","Restarting");
    default:return "Wi-Fi";
  }
}
struct Panel {
  int row=Strategy;
  Mode choice=Mode::Off;
  bool editing=false,error=false;
  char draft[128]{};
  void clear(){
    volatile char *p=draft;for(size_t i=0;i<sizeof(draft);i++)p[i]=0;
    editing=error=false;
  }
  // Always clear the entire secret field, including any previous longer value.
  static void replace(char *dst,size_t size,const char *src){
    memset(dst,0,size);memcpy(dst,src,strlen(src));
  }
  Choice act(Mask hit,Mask held,Settings &next){
    if(held==keyMask(Grave)&&(hit&held)){
      if(!editing)return Choice::Back;
      clear();return Choice::Stay;
    }
    bool enter=held==keyMask(Return)&&hit==held;
    int move=(hit&(keyMask(Up)|keyMask(W)))?-1:(hit&(keyMask(Down)|keyMask(S)))?1:0;
    if(!editing){
      if(move)row=(row+move+Entries)%Entries;
      if(!enter)return Choice::Stay;
      if(row==Run)return Choice::Start;
      clear();editing=true;choice=next.mode;
      if(row==Network)strcpy(draft,next.ssid);
      if(row==Origin)strcpy(draft,*next.origin?next.origin:githubOrigin);
      return Choice::Stay;
    }
    if(row==Strategy&&move)choice=Mode((int(choice)+move+3)%3);
    if(row==Network||row==Origin||row==Password){
      const size_t max=row==Network?32:row==Password?63:127;
      size_t n=strlen(draft);
      if(!enter){
        if(hit&keyMask(Back)){if(n)draft[n-1]=0;error=false;}
        else if(char ch=character(hit,held)){
          if(row==Origin&&!strcmp(draft,githubOrigin))n=0;
          if(n<max){draft[n]=ch;draft[n+1]=0;error=false;}else error=true;
        }
        return Choice::Stay;
      }
      if(!n||(row==Password&&n<8)||(row==Origin&&!source(draft))){error=true;return Choice::Stay;}
      if(row==Password)replace(next.pass,sizeof(next.pass),draft);
      if(row==Origin)replace(next.origin,sizeof(next.origin),draft);
      if(row==Network){
        if(strcmp(next.ssid,draft))memset(next.pass,0,sizeof(next.pass));
        replace(next.ssid,sizeof(next.ssid),draft);
      }
      next.mode=Mode::Off; // changing a network or server requires a fresh opt-in
    }
    if(!enter)return Choice::Stay;
    if(row==Strategy){
      if(choice!=Mode::Off&&!next.complete()){error=true;return Choice::Stay;}
      next.mode=choice;
    }
    clear();
    if(row==Forget){next={};return Choice::Erase;}
    return Choice::Save;
  }
  void background(const CompanionTheme &t){
    box(0,0,240,135,t.bg);box(0,0,240,21,panelBar.bg);box(0,113,240,22,panelBar.bg);
    label(9,2,1,t.accent,ui("固件更新","Firmware update"));
    label(185,2,1,panelBar.ink,"Wi-Fi");
  }
  void draw(const CompanionTheme &t,const Settings &s,Result last){
    background(t);
    const char *names[]={ui("更新方式","Update mode"),ui("网络名称","Network name"),ui("密码","Password"),
      ui("更新源","Server"),ui("检查更新","Check now"),ui("忘记网络","Forget network")};
    if(!editing){
      MenuList list(row,Entries,t.accent);
      for(int i=0;i<Entries;i++)if(list.visible(i)){
        int y=list.y(i),ink=list.active(i)?selectedInk:t.ink;
        label(10,y,1,ink,names[i]);
        const char *value=i==Strategy?(s.mode==Mode::Off?ui("关闭","Off"):s.mode==Mode::Ask?ui("询问","Ask"):ui("自动","Auto")):i==Network&&*s.ssid?ui("已设置","Saved"):
          i==Password&&*s.pass?"********":i==Origin&&*s.origin?ui("已设置","Saved"):"";
        alignRight(214,y,list.active(i)?selectedInk:t.muted,value);arrowHead(222,y+8,ink);
      }
      if(row==Run)label(8,116,1,panelBar.ink,statusName(last));
      else{
        label(8,116,1,t.accent,ui("Esc 返回","Esc Back"));
        alignRight(232,116,panelBar.ink,ui("↑↓选 Enter开","↑↓ Enter"));
      }
      return;
    }
    if(row==Strategy){
      MenuList list(int(choice),3,t.accent);
      for(int i=0;i<3;i++){
        const int y=list.y(i),ink=list.active(i)?selectedInk:t.ink;
        if(int(s.mode)==i){
          segment(10,y+8,14,y+12,ink);segment(14,y+12,22,y+4,ink);
        }
        label(29,y,1,ink,modeName(Mode(i)));
      }
      label(9,91,1,error?t.states[5]:t.muted,error?ui("请检查输入或设置","Check settings"):
        s.complete()?ui("需可写 SD 卡","Writable SD required"):ui("先填网络、密码和更新源","Set network and server"));
      label(8,116,1,t.accent,ui("Esc 取消","Esc Cancel"));
      alignRight(232,116,panelBar.ink,ui("↑↓选 Enter存","↑↓ Enter save"));
      return;
    }
    band(4,23,229,20,t.accent);label(10,25,1,selectedInk,names[row]);
    char value[48];
    const char *hint=ui("上下选择","Up/down to select");
    const char *detail=nullptr;
    switch(row){
      case Strategy:
        detail=modeName(editing?choice:s.mode);
        hint=s.complete()?ui("需可写 SD 卡","Writable SD required"):ui("先填网络、密码和更新源","Set network, password and server");break;
      case Origin:
        detail=editing?draft:s.origin;hint=ui("HTTPS 域名或域名/目录","HTTPS host or host/folder");break;
      case Network:
        detail=editing?draft:s.ssid;hint=ui("修改网络会清除密码","Changing network clears password");break;
      case Password:{
        size_t n=editing?strlen(draft):s.pass[0]?8:0;
        memset(value,'*',n>20?20:n);value[n>20?20:n]=0;
        detail=value;hint=ui("8-63 位，保存在本机","8-63 chars, saved on device");break;
      }
      case Run:detail=statusName(last);hint=ui("仅检查实机验证版","Tested releases only");break;
      case Forget:detail=editing?ui("确定清除并关闭更新？","Clear settings and disable?"):ui("清除网络和更新源","Clear network and server");break;
    }
    if(!detail||!*detail)detail=editing?"_":ui("未设置","Not set");
    if(editing&&row!=Strategy&&row!=Forget&&strlen(detail)>25)detail+=strlen(detail)-25;
    label(9,54,1,t.emphasis,detail);
    label(9,84,1,error?t.states[5]:t.ink,error?ui("请检查输入或设置","Check input or settings"):hint);
    snprintf(value,sizeof(value),"%d/%d",row+1,int(Entries));
    label(8,117,0,t.accent,value);
    label(39,116,1,panelBar.ink,editing?ui("Esc 取消   Enter 确认","Esc cancel  Enter save"):
      ui("↑↓选择    Enter 打开","↑↓ select   Enter open"));
  }
  void progress(const CompanionTheme &t,Stage stage,uint32_t done,uint32_t total,
                uint32_t version,uint32_t seconds){
    background(t);
    label(9,28,1,t.ink,stepName(stage));
    char detail[52]{};
    if(stage==Stage::Ask||stage==Stage::Countdown){
      snprintf(detail,sizeof(detail),"v%u.%u.%u    %lu KiB    %lus",unsigned(version>>16),
        unsigned(version>>8&255),unsigned(version&255),(unsigned long)((total+1023)/1024),(unsigned long)seconds);
    }else if(total)snprintf(detail,sizeof(detail),"%lu / %lu KiB",(unsigned long)(done/1024),(unsigned long)((total+1023)/1024));
    label(9,57,1,t.emphasis,detail);
    box(10,87,220,6,t.key);
    if(total&&done<=total)box(10,87,int(220ULL*done/total),6,t.accent);
    if(stage!=Stage::Restart)label(9,116,1,panelBar.ink,stage==Stage::Ask?
      ui("Esc 取消   Enter 安装","Esc cancel   Enter install"):ui("Esc 取消","Esc cancel"));
  }
};
} // namespace dot::air
