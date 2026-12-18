#pragma once
#include <stdint.h>
#include "Face.hpp"
#include "PetTiles.hpp"
#include "PanelArt.hpp"
namespace dot {
// Use the Mac preview's indexed icons, drawn on the same RGB332 canvas as
// the original firmware. The static assets never include live clock or text.
inline int rgb332(int v){return ((v>>5)*255/7<<16)|(((v>>2)&7)*255/7<<8)|((v&3)*85);}
template<class Paint>
inline void paintTile(const uint8_t *p,Paint paint){
  for(int row=0;row<84;row++)for(int col=0;col<84;){
    int n=*p++,v;
    if(n<=84)v=*p++;
    else {
      const uint8_t *pair=tileRuns+2*(n-85);
      n=pair[0];v=pair[1];
    }
    paint(col,row,n,v);
    col+=n;
  }
}
inline void stamp(const uint8_t *p,int x,int y,int tint=-1){
  int w=*p++,h=*p++;
  for(int j=0;j<h;j++)for(int i=0;i<w;){
    int n=*p++,v=*p++;
    box(x+i,y+j,n,1,v&&tint>=0?tint:rgb332(v));i+=n;
  }
}

// All coordinates are LCD pixels. Keep the silhouette from the supplied Fovea
// tile, but animate the eyes and the yellow dot independently.
namespace startup {
constexpr int gold=0xffc800, paper=0xffffff;
constexpr uint32_t duration=1560;
struct Intro {
  bool visible=false;
  uint32_t start=0;
  void begin(uint32_t now){start=now;visible=true;}
  bool dismiss(uint32_t now,bool input){
    if(!visible||(!input&&now-start<duration))return false;
    visible=false;return true;
  }
};
inline void disc(int x,int y,int r,int ink){
  for(int j=-r;j<=r;j++){
    int i=r;
    while(i*i+j*j>r*r)--i;
    box(x-i,y+j,i*2+1,1,ink);
  }
}
inline void pet(int x,int y,int sunX,int sunY,bool blink,int look=0,int down=0){
  paintTile(tile12_0,[&](int col,int row,int n,int v){
    if(!v||(row>=31&&row<=53&&col>=30&&col+n<=66))box(x+col,y+row,n,1,0);
  });
  int gaze=look?look:sunX<35?-4:sunX<50?-2:sunX<60?1:4;
  if(blink){
    box(x+32,y+44,16,2,paper);box(x+51,y+38,12,2,paper);
  }else{
    disc(x+40,y+44,9,paper);disc(x+56,y+38,7,paper);
    disc(x+40+gaze,y+41+down,4,0);disc(x+56+gaze*3/4,y+36+down,3,0);
  }
  disc(x+sunX,y+sunY,5,gold);
}
inline int arc(int t,int span,int height){return 4*height*t*(span-t)/(span*span);}
inline void draw(uint32_t elapsed){
  int t=elapsed<duration?int(elapsed):int(duration);
  int x=76,y=15,jump=0;
  if(t<600){x=-40+116*t/600;y=15-arc(t,600,17);}
  else if(t<960)y-=arc(t-600,360,11);
  else if(t<1160)y-=arc(t-960,200,4);
  if(t>=600&&t<960)jump=arc(t-600,360,5);
  box(0,0,240,135,paper);
  pet(78,12-jump,x,y+jump,(t>=560&&t<646)||(t>=1140&&t<1210));
  if(t>=1160&&t<1390){
    int r=2+(1390-t)/90;
    box(166-r,17,2*r+1,1,0);box(166,17-r,1,2*r+1,0);
  }
  stamp(panel::wordmark,75,97);
}
}

enum class UpgradeStep { Confirm,Download,Write,Verify,Restart,Test,Done,Failed,Rollback };
struct Progress {
  UpgradeStep step;
  uint32_t count=0,total=0;
  bool sd=false;
  uint32_t build=0;
  int percent() const {
    // All supported images fit in 0x330000 bytes. No guessed 0% or 100%.
    if(!total||total>0x330000||count>total)return -1;
    return int(count*100/total);
  }
};
inline void drawProgress(Progress progress,uint32_t elapsed){
  using namespace startup;
  const auto step=progress.step;
  const char *head="",*hint=progress.sd?ui("请勿拔卡或断电","Keep SD and power connected"):ui("保持 USB 连接","Keep USB connected");
  int pct=-1;
  switch(step){
    case UpgradeStep::Confirm:head=ui("允许更新？","Install update?");hint=ui("回车确认  Esc 取消","Enter to install / Esc back");break;
    case UpgradeStep::Download:head=ui("下载到 SD 卡","Downloading");pct=progress.percent();break;
    case UpgradeStep::Write:head=ui("写入备用分区","Installing");pct=progress.percent();break;
    case UpgradeStep::Verify:head=ui("校验新固件","Verifying");pct=progress.percent();break;
    case UpgradeStep::Restart:head=ui("正在重启","Restarting");hint=ui("请等待开机自检","Waiting for boot check");break;
    case UpgradeStep::Test:head=ui("开机自检","Boot check");hint=ui("检查显示与配置","Checking LCD and settings");break;
    case UpgradeStep::Done:head=ui("更新完成","Updated");hint=ui("即将返回桌面","Opening desktop");pct=100;break;
    case UpgradeStep::Failed:head=ui("更新中断","Interrupted");hint=ui("仍在运行原版本","Original version retained");break;
    case UpgradeStep::Rollback:head=ui("自检未通过","Check failed");hint=ui("正在恢复原版本","Restoring previous version");break;
  }
  box(0,0,240,135,paper);
  label(14,13,1,0,head);
  pet(139,0,76,15-arc(elapsed%900,900,7),elapsed%2100>=2010);
  char number[5]={};int i=0;
  if(pct>=0){
    if(pct==100)number[i++]='1';
    if(pct>=10)number[i++]=char('0'+pct/10%10);
    number[i++]=char('0'+pct%10);number[i]='%';
    label(14,39,4,0,number);
  }else if(step==UpgradeStep::Confirm&&progress.build){
    char id[11]={};int pos=10;
    for(uint32_t build=progress.build;build;build/=10)id[--pos]=char('0'+build%10);
    label(14,47,2,0,id+pos);
  }else label(14,47,2,0,step==UpgradeStep::Failed||step==UpgradeStep::Rollback?"!":"Fovea ADV");
  box(14,83,212,12,0);box(16,85,208,8,paper);
  if(pct>0)box(16,85,208*pct/100,8,gold);
  if(pct<0){
    if(step==UpgradeStep::Failed||step==UpgradeStep::Rollback)box(16,85,208,8,0xd93c29);
    else if(step==UpgradeStep::Confirm)box(16,85,208,8,gold);
    else {int n=int(elapsed/6%324);box(16+(n<=162?n:324-n),85,46,8,gold);}
  }
  label(14,106,1,0,hint);
}
}
