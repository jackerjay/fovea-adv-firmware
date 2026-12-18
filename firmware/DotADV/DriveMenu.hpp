#pragma once
#ifdef FOVEA_DRIVE
namespace dot::drive {
struct Panel {
  enum View { Actions, Networks, Password, Confirm };
  View view=Actions;
  int row=0,index=0,found=0;
  uint8_t names[640]{};
  char ssid[33]{},pass[64]{},address[20]{};
  int command=0;
  const char *note=nullptr;
  void clear(){
    card::wipe(pass,sizeof(pass));card::wipe(names,sizeof(names));
    memset(ssid,0,sizeof(ssid));found=index=0;
    note=nullptr;view=Actions;
  }
  void send(int op){
    uint8_t data[100]={uint8_t(op)};
    size_t n=1;
    if(op==Join){
      data[n++]=strlen(ssid);
      memcpy(data+n,ssid,strlen(ssid));n+=strlen(ssid);
      memcpy(data+n,pass,strlen(pass));n+=strlen(pass);
    }
    note=nullptr;view=Actions;
    if(manager.onDevice(data,n))command=op;
    else note=ui("设备忙，稍后重试","Busy, try later");
    card::wipe(data,sizeof(data));card::wipe(pass,sizeof(pass));
  }
  void begin(){clear();row=0;address[0]=0;send(Status);}
  const uint8_t *entry()const{
    auto p=names;
    for(int i=0;i<index;i++)p+=2+*p;
    return p;
  }
  bool poll(){
    if(manager.local.load()!=2)return false;
    auto p=manager.localOut;
    if(p[0]!=OK){
      if(command!=Scan)address[0]=0;
      note=p[0]==Offline?ui("连接失败，检查密码","Check network and password"):ui("操作失败，请重试","Request failed");
    }else if(command==Scan){
      clear();
      memcpy(names,p+1,manager.localCount-1);
      for(size_t i=1;i<manager.localCount;i+=p[i]+2)++found;
      if(found)view=Networks;
      else note=ui("未找到加密网络","No protected networks");
    }else{
      address[0]=0;
      if(p[1])snprintf(address,sizeof(address),"%u.%u.%u.%u",p[4],p[5],p[6],p[7]);
      if(command==Forget)note=ui("网络已清除","Network forgotten");
      if(command==Leave)note=ui("已断开","Disconnected");
      if(command==Status&&!p[1])note=p[2]?ui("已有保存的网络","Network saved"):ui("未连接","Offline");
    }
    card::wipe(manager.localOut,sizeof(manager.localOut));
    manager.local=0;command=0;return true;
  }
  bool act(Mask hit,Mask held){
    if(command||!hit)return false;
    if(hit==keyMask(Grave)&&held==hit){
      bool exit=view==Actions;clear();return exit;
    }
    bool enter=hit==keyMask(Return)&&held==hit;
    if(view==Password){
      size_t n=strlen(pass);
      if(enter){
        if(n>=8)send(Join);
        else note=ui("密码至少 8 位","At least 8 characters");
      }else if(hit&keyMask(Back)){if(n)pass[n-1]=0;note=nullptr;}
      else if(char c=air::character(hit,held)){if(n<63)pass[n]=c;note=nullptr;}
      return false;
    }
    int delta=hit&(keyMask(Up)|keyMask(W))?-1:hit&(keyMask(Down)|keyMask(S))?1:0;
    if(view==Networks){
      index=(index+found+delta)%found;
      if(enter){
        auto p=entry();
        memcpy(ssid,p+2,*p);ssid[*p]=0;view=Password;
      }
    }else if(view==Confirm){if(enter)send(Forget);}
    else {
      row=(row+4+delta)%4;
      if(delta)note=nullptr;
      if(enter){
        if(row==3)view=Confirm;
        else send(row==0?Scan:row==1?Rejoin:Leave);
      }
    }
    return false;
  }
  void draw(const CompanionTheme &t){
    box(0,0,240,135,t.bg);box(0,0,240,21,panelBar.bg);box(0,113,240,22,panelBar.bg);
    label(9,2,1,t.accent,"Wi-Fi");
    label(92,2,1,panelBar.ink,address[0]?address:"2.4 GHz");
    const char *hint=ui("↑↓选择    Enter 打开","↑↓ select   Enter open");
    if(command){
      label(9,47,1,t.ink,command==Scan?ui("正在扫描","Scanning"):ui("正在处理","Working"));
      hint=ui("请稍候","Please wait");
    }else if(view==Confirm){
      label(9,48,1,t.ink,ui("清除网络和更新源？","Forget network and server?"));
      hint=ui("Esc 取消   Enter 确认","Esc cancel  Enter confirm");
    }else if(view==Password){
      label(9,27,1,t.ink,ssid);char mask[24]{};
      memset(mask,'*',std::min(strlen(pass),sizeof(mask)-1));
      label(9,51,1,t.emphasis,pass[0]?mask:ui("输入密码","Enter password"));
      label(9,82,1,t.muted,note?note:ui("连接成功后保存","Saved after connection"));
      hint=ui("Esc 取消   Enter 连接","Esc cancel  Enter join");
    }else if(view==Networks){
      auto p=entry();char title[40]{},value[48]{};
      snprintf(title,sizeof(title),"%d / %d     %d dBm",index+1,found,int(int8_t(p[1])));
      memcpy(value,p+2,*p);label(9,30,1,t.muted,title);
      const int x=motion.inset()+motion.change(index);
      band(6,52,228,27,t.accent);label(14+x,58,1,selectedInk,value);
    }else{
      const char *names[]={ui("扫描附近网络","Scan networks"),ui("连接已保存网络","Join saved network"),
        ui("断开连接","Disconnect"),ui("忘记网络","Forget network")};
      label(9,30,1,t.muted,note?note:address[0]?ui("已连接","Connected"):ui("网络设置","Network"));
      const int x=motion.inset()+motion.change(row);
      band(6,52,228,27,t.accent);
      optionIcon(ItemCount+1,14,60,selectedInk);
      label(33+x,58,1,selectedInk,names[row]);
      for(int i=0;i<4;++i)box(10+i*20,94,16,2,t.key);
      box(10+motion.focus(20*row),92,16,4,t.accent);
      char n[8];snprintf(n,sizeof(n),"%d/4",row+1);label(202,88,1,t.muted,n);
    }
    label(9,116,1,panelBar.ink,hint);
  }
};
inline Panel panel;
}
#endif
