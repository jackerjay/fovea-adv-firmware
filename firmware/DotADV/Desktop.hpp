#pragma once
#include "AgentBoard.hpp"
#include "FirmwareView.hpp"
#include "Theme.hpp"
#include "Waveform.hpp"
namespace dot {
enum DesktopPage { Partners=10, Agents, Layers, KeyPick, KeyEdit, NewsDetail };
struct Desktop : AgentBoard {
  int pet=12,layer=0,key=15,choice=0;
} desktop;
constexpr uint16_t presets[]={inheritKey,0x806,0x819,0x81d,0x519,110,0,0x2f1,0x3f1};
constexpr const char *presetNames[]={"Default","Cmd+C","Cmd+V","Cmd+Z","Ctrl+Opt+V","F19","Off","MO(2)","MO(3)"};
constexpr int presetCount=sizeof(presets)/sizeof(*presets);
static_assert(presetCount==sizeof(presetNames)/sizeof(*presetNames),"keyboard presets");
inline int presetIndex(uint16_t binding){
  for(int i=0;i<presetCount;i++)if(binding==presets[i])return i;
  return presetCount; // Keep a Mac-defined binding outside the quick list.
}
inline int choiceCount(uint16_t binding){
  return presetCount+(presetIndex(binding)==presetCount);
}
const char *keyLegend(int index){
  static const char *const names[]={
    "Esc","1","2","3","4","5","6","7","8","9","0","-","=","Del",
    "Tab","Q","W","E","R","T","Y","U","I","O","P","[","]","\\",
    "Fn","Aa","A","S","D","F","G","H","J","K","L",";","'","Enter",
    "Ctrl","Opt","Alt","Z","X","C","V","B","N","M",",",".","/","Space"
  };
  return names[index];
}
inline const char *usageName(uint8_t code,char *buf,size_t n){
  switch(code){
    case 0:return "";case 41:return "Esc";case 42:return "Backspace";case 53:return "\x60";
    case 57:return "Caps";case 73:return "Ins";case 74:return "Home";case 75:return "PgUp";
    case 76:return "Del";case 77:return "End";case 78:return "PgDn";
    case 79:return "→";case 80:return "←";case 81:return "↓";case 82:return "↑";
  }
  if((code>=58&&code<=69)||(code>=104&&code<=115)){
    snprintf(buf,n,"F%d",code<=69?code-57:code-91);return buf;
  }
  for(int i=0;i<56;i++)if(usage[i]==code)return keyLegend(i);
  snprintf(buf,n,"HID %d",int(code));return buf;
}
inline const char *bindingTitle(const Config &cfg,int layer,int key,char *buf,size_t n){
  if(key==Fn)return "MO(1)";
  if(reservedKey(layer,key)){
    switch(key){
      case Return:return ui("系统导航","Navigation");case I:return ui("连接详情","Info");
      case P:return ui("匹配","Pair");case G:return ui("语音设置","Voice");
      case T:return ui("下一主题","Next theme");case U:return ui("连接切换","Switch route");
      case Space:return cfg.profiles().current().usesSpace()?ui("说话","Talk"):ui("无动作","Off");
    }
  }
  const uint16_t v=cfg.map.binding(layer,key);
  const uint8_t code=v&255,mask=v>>8;
  if(!v)return ui("无动作","Off");
  if(code==241){snprintf(buf,n,"MO(%d)",int(mask));return buf;}
  if(code==242){
    const char *actions[]={"","Nav","Voice","Info","Pair","Theme","Route"};
    return mask<=RouteKey?actions[mask]:"?";
  }
  const char *mods[]={"Ctrl","Shift","Opt","Cmd","RCtrl","RShift","ROpt","RCmd"};
  size_t used=0;char out[12];
  for(int i=0;i<8;i++)if(mask&(1<<i)){
    used+=snprintf(buf+used,n-used,"%s%s",used?"+":"",mods[i]);
    if(used>=n)return buf;
  }
  if(code)snprintf(buf+used,n-used,"%s%s",used?"+":"",usageName(code,out,sizeof(out)));
  return buf;
}
const char *petName(int p){
  const char *zh[]={"橘猫","星犬","雪兔","青蛙","企鹅","小电波","Codex","Claude Code","DeepSeek","Codex 娘","Claude 娘","鲸鱼娘","Fovea ADV"};
  const char *en[]={"Cat","Star dog","Bunny","Frog","Penguin","Radio","Codex","Claude Code","DeepSeek","Codex Girl","Claude Girl","Whale Girl","Fovea ADV"};
  return ui(zh[p],en[p]);
}
const char *agentState(int s){
  const char *zh[]={"空闲","运行中","待确认","已终止","已完成","出错了"};
  const char *en[]={"Idle","Running","Needs input","Stopped","Done","Failed"};
  return ui(zh[s],en[s]);
}
void alignRight(int right,int y,int color,const char *text);
void bar(bool linked,bool mic,bool nav,bool usb,int battery,int layer,int accent){
  box(0,0,240,21,panelBar.bg);
  stamp(linked?panel::keyboard1:panel::keyboard0,8,3);
  stamp(mic?panel::mic1:panel::mic0,37,3);
  box(61,5,1,11,0x45566c);
  stamp(nav?panel::nav1:panel::nav0,72,3,accent);
  if(layer){char l[]={'L',char('0'+layer),0};label(94,4,1,panelBar.ink,l);}
  stamp(usb?panel::usb:(linked||mic)?panel::ble1:panel::ble0,143,3);
  box(168,3,22,15,panelBar.muted);box(170,5,18,11,panelBar.bg);box(191,8,2,5,panelBar.muted);
  char b[12]="--";
  if(battery>=0&&battery<=100){
    box(171,6,(battery*16+50)/100,9,battery<20?0xffa75d:0x7befbb);
    snprintf(b,sizeof(b),"%d%%",battery);
  }
  alignRight(232,3,panelBar.ink,b);
}
// All poses use the supplied native-resolution tiles. The gaze follows the
// brand dot. Transient reactions are timed from state changes, never from a
// paint count, so delayed frames cannot slow down typing or the animation.
inline void sparkle(int x,int y,int radius,int color){
  if(radius<=0)return;
  box(x-radius,y,2*radius+1,1,color);box(x,y-radius,1,2*radius+1,color);
  if(radius>=3)box(x-1,y-1,3,3,color);
}
// The demo uses 110 ms ticks for companion reactions. All offsets use
// the same 84 px crop as the compiled tile. No per-frame allocation.
inline int pulseArc(int u,int span,int h){
  if(u<0||u>=span)return 0;
  return (4*h*u*(span-u)+span*span/2)/(span*span);
}
inline void petReaction(int pet,int state,const CompanionTheme &t,int x,int y,unsigned tick,unsigned age){
  const bool running=state==1;
  auto dot=[&](int u,int v,int r,int c){sparkle(x+u-5,y+v-25,r,c);};
  if(pet==6){
    const int phase=int(tick*(running?13:7))&255;
    for(int i=2;i>=0;i--){
      int u=42+wave::sine(phase+64-i*10)*35/128,v=42+wave::sine(phase-i*10)*35/128;
      if(i)box(x+u,y+v,2,2,i==1?t.accent:t.muted);
      else sparkle(x+u,y+v,2,t.ink);
    }
  }
  if(pet==7&&running)for(int i=0;i<4;i++)
    dot(i&1?73:20,i&2?93:40,pulseArc((tick+i*4)%16,7,3),t.accent);
  if(pet==8||pet==11)for(int i=0;i<2;i++){
    int step=(tick+i*9)%18,r=step<6?1:2;
    int u=x+7+wave::sine(step*24+i*41)/64,v=y+(pet==8?20:31)-step*2;
    if(step>14||v-r<21)continue;
    box(u-r+1,v-r,2*r-1,1,t.accent);box(u-r+1,v+r,2*r-1,1,t.accent);
    box(u-r,v-r+1,1,2*r-1,t.accent);box(u+r,v-r+1,1,2*r-1,t.accent);
  }
  if(pet==9){
    int step=2*(tick%(running?14:24));
    if(step<22){
      int u=x+(state==4?27:26)+step,v=y+(state==4?59:62)-(step*7+10)/20;
      box(u,v,2,3,0x70e9fc);box(u,v+1,1,1,0xffffff);
    }
    dot(73,69,pulseArc(tick%22,9,3),t.accent);
  }
  if(pet==10||pet==11){
    const int blink=(tick+pet+4)%43;
    if(blink==11||blink==12||(state==5&&age<440)){
      constexpr int eyes[][4]={{30,53,50,51},{32,49,52,46},{29,69,59,64},{29,41,48,41}};
      int pose=pet==10?0:(state==2||state==5)?2:(state==0||state==3)?3:1;
      int w=pose==2?7:5,lash=pet==10?0x69362c:0x302354;
      for(int i=0;i<4;i+=2){
        int u=x+eyes[pose][i],v=y+eyes[pose][i+1];
        box(u-w,v-w,2*w+1,2*w+1,pet==10?0xffe5d3:0xffe4dc);
        box(u-w+2,v+1,2*w-3,2,lash);box(u-w,v,2,2,lash);box(u+w-1,v,2,2,lash);
      }
    }
    if(pet==10)dot(77,42,pulseArc(tick%20,10,3),0xffbd57);
  }
  if((state==4&&age<1540)||!state){
    dot(14,43,pulseArc(tick%16,8,3),t.accent);
    dot(85,89,pulseArc((tick+8)%16,8,2),t.accent);
  }
}
inline void drawBuddy(int pet,int state,const CompanionTheme &t,int voiceLevel=-1,bool centered=false){
  const unsigned time=motion.ms,age=time-motion.changed;
  int beat=time%(state==1?1120:3040);
  bool blink=time%4450<126 || (time%4450>320&&time%4450<408&&time%8900>4450);
  int lift=beat<640?startup::arc(beat,640,state==1?3:2):0;
  int tilt=0;
  if(age<440 && state!=3 && state!=5)lift+=startup::arc(age,440,4);
  if(state==4&&age>=440&&age<740)lift+=startup::arc(age-440,300,2);
  if(state==5&&age<420)tilt=(age/70)%2?2:-2;
  const unsigned tick=time/110;
  if(state==2)lift+=pulseArc(int(tick%20)-8,5,2);
  if(pet==8||pet==11)lift+=wave::sine(int(tick*16))/76;
  if(pet==7&&state==1)lift+=pulseArc(int(tick%11)-6,4,2);
  if(voiceLevel>=0)lift=(voiceLevel*4+127)/255;
  int x=(centered?78:5)+tilt,y=(centered?5:25)-(lift>4?4:lift);
  if(pet==12){
    // One trip left, a glance down, then settle back on the bouncing dot.
    const int p=time%6100;
    int gaze=p<2600?4:p<2900?2:p<3710?-4:p<4060?-1:4;
    int down=p>=2600&&p<4060?4:0;
    if(state==2){gaze=4;down=3;}
    if(state==3){gaze=-2;down=5;}
    if(state==5&&age<620)blink=true;
    int dot=time%1800;
    int sunX=72+(dot<900?dot:1800-dot)/170;
    int sunY=14-(dot<900?startup::arc(dot,900,6):0);
    if(voiceLevel>=0){
      gaze=4;down=2+voiceLevel/90;
      sunY=14-voiceLevel/48;
    }
    startup::pet(x,y,sunX,sunY,blink,gaze,down);
    if(!blink&&state!=3&&state!=5){
      box(x+25,y+53,6,2,0xff9599);box(x+61,y+46,5,2,0xff9599);
    }
    if(state==2)label(x+10,y+9,2,t.emphasis,"?");
    if(state==4&&age<1400){
      sparkle(x+14,y+22,age<850?4:2,t.accent);
      sparkle(x+23,y+9,age<620?2:4,t.accent);
    }else if(dot>1100&&dot<1510)sparkle(x+64,y+8,2,t.accent);
  }else{
    paintTile(tiles[pet].pixels[state],[&](int col,int row,int length,int v){
      box(x+col,y+row,length,1+(row==83&&pet>=9&&lift>0?(lift>4?4:lift):0),rgb332(v));
    });
    if(pet<6 && blink){
      // Eye positions are in the original 16 by 16 pixel grid.
      constexpr int eyes[][3]={{4,10,7},{6,9,7},{4,9,7},{4,10,4},{5,9,6},{5,9,6}};
      for(int i=0;i<2;++i){
        int eyeX=x+10+4*eyes[pet][i],eyeY=y+10+4*eyes[pet][2];
        const int h=pet==5?8:4;
        box(eyeX,eyeY,8,h,pet==5?t.bg:pet>=3?0xfff8e9:t.accent);
        box(eyeX,eyeY+h-1,8,1,pet==5?t.accent:0x221b30);
      }
    }
    if(pet>=6&&voiceLevel<0)petReaction(pet,state,t,x,y,tick,age);
    else if(state==4||state==0){
      int pulse=time%2200;
      if(pulse<800)sparkle(x+77,y+11,pulse<400?1+pulse/120:1+(800-pulse)/120,t.accent);
    }
  }
}
inline void listening(int pet,const CompanionTheme &t,bool live,const wave::Frame &v){
  const int fade=live?256:v.tail>=wave::tailMs?0:int((wave::tailMs-v.tail)*256/wave::tailMs);
  const int level=v.level*fade/256;
  drawBuddy(pet,0,t,level);
  band(95,33,18,18,t.accent);
  optionIcon(VoiceItem,98,36,selectedInk);
  label(117,34,1,t.ink,live?ui("正在听","Listening"):ui("收尾中","Finishing"));
  char clock[8];
  const unsigned sec=v.elapsed/1000;
  snprintf(clock,sizeof(clock),"%02u:%02u",sec/60%100,sec%60);
  alignRight(231,34,t.muted,clock);
  const int height=(2*fade+level*22)/256;
  wave::trace(96,79,133,height,menu.wave,v.elapsed+v.tail,
              t.light?t.ink:t.accent,t.light?t.accent:t.key);
  startup::disc(229,79,2,t.accent);
  label(8,116,1,t.accent,!live?ui("正在收尾","Finishing"):
        v.g0?ui("松开 G0 结束","Release G0"):ui("松开结束","Release keys"));
  alignRight(232,116,panelBar.ink,ui("Esc 取消","Esc Cancel"));
}
inline void drawReconnecting(int pet){
  const auto &t=companionThemes[pet];
  box(0,0,240,135,t.bg);
  drawBuddy(pet,0,t,-1,true);
  label(uiEnglish?72:80,91,1,t.ink,ui("重新连接中","Reconnecting"));
  for(int i=0;i<3;++i)startup::disc(108+i*12,119,2,i==int(motion.ms/250%3)?t.emphasis:t.muted);
}
inline void powerChoices(const CompanionTheme &t){
  const auto &p=menu.display;
  const bool timeout=p.view==power::Menu::Timeout;
  const int cursor=motion.focus(p.row*22);
  const int count=timeout||p.saved.mode!=power::AlwaysOn?4:3;
  const char *times[]={"30 min","60 min","120 min",ui("关闭","Off")};
  const char *values[]={"30s / 2min","15s / 1min","",times[p.saved.timer]};
  box(0,0,240,21,panelBar.bg);
  label(8,2,1,t.accent,timeout?ui("深度睡眠","Deep sleep"):ui("显示与省电","Display"));
  alignRight(232,2,panelBar.ink,timeout||p.row==3?ui("闲置时间","Idle time"):ui("变暗 / 熄屏","Dim / Off"));
  band(4,23+cursor,230,20,t.accent);
  for(int i=0;i<count;++i){
    const int y=25+i*22;
    const bool selected=i*22-cursor<11&&cursor-i*22<11;
    const bool current=i==(timeout?int(p.saved.timer):int(p.saved.mode));
    const int mark=selected?selectedInk:t.emphasis;
    if(current){
      segment(10,y+8,14,y+12,mark);segment(14,y+12,22,y+4,mark);
    }else if(!timeout&&i==3){
      startup::disc(15,y+8,6,mark);startup::disc(18,y+6,5,selected?t.accent:t.bg);
      segment(222,y+4,226,y+8,mark);segment(226,y+8,222,y+12,mark);
    }else{
      startup::disc(16,y+8,4,selected?selectedInk:t.muted);
      startup::disc(16,y+8,3,selected?t.accent:t.bg);
    }
    label(29,y,1,selected?selectedInk:t.ink,timeout?times[i]:i==3?ui("深度睡眠","Deep sleep"):powerName(i));
    alignRight(!timeout&&i==3?214:226,y,selected?selectedInk:t.muted,
               timeout?(current?ui("当前","Active"):""):values[i]);
  }
  label(8,116,1,p.error?panelBar.error:panelBar.muted,p.error?ui("保存失败","Save failed"):ui("Esc 返回","Esc Back"));
  alignRight(232,116,panelBar.ink,ui("↑↓选 Enter确认","↑↓ Enter OK"));
}
#include "TaskViews.hpp"
#include "KeyViews.hpp"
static_assert(sizeof(companionThemes)/sizeof(*companionThemes)==sizeof(tiles)/sizeof(*tiles));
void drawDesktop(int page,int pet,int tick,bool linked,bool mic,bool usb,int battery,int active,
                 const Config &cfg,const char *clock,const wave::Frame &voice={}){
  const auto &d=desktop;
  if(page==Partners)pet=d.pet;
  const auto &palette=companionThemes[pet];
  bool buddy=page==Home||page==Partners;
  const bool fovea=pet==12;
  const int fg=palette.ink,dim=palette.muted,accent=palette.emphasis;
  box(0,21,240,92,palette.bg);box(0,113,240,22,panelBar.bg);
  const bool speaking=page==Live||page==Finishing;
  bar(linked,mic,page!=Home&&!speaking,usb,battery,active,palette.accent);
  if(page==SystemMenu && menu.display.view!=power::Menu::Closed){powerChoices(palette);return;}
  if(page==SystemMenu && menu.draftWave>=0){wave::choices(palette);return;}
  if(page==SystemMenu || page==LanguageMenu){
    const bool lang=page==LanguageMenu;
    menuRows(lang,usb,linked,fg,dim,palette.accent,selectedInk,accent);
    // Clip the incoming/outgoing partial text row at the bar edges.
    if(!lang&&motion.list.at(motion.ms)!=motion.list.end){
      bar(linked,mic,true,usb,battery,active,palette.accent);
      box(0,113,240,22,panelBar.bg);
    }
    const bool error=lang&&menu.saveFailed;
    label(8,116,1,error?panelBar.error:palette.accent,lang?
      (error?ui("保存失败","Save failed"):ui("语言","Language")):ui("< 系统设置 >","< Settings >"));
    alignRight(232,116,panelBar.ink,lang?ui("↑↓选 Enter存","↑↓ Enter save"):ui("↑↓选择 Enter开","↑↓ Enter open"));
    return;
  }
  if(speaking){
    listening(pet,palette,page==Live,voice);
    return;
  }
  if(page!=Home && page<Partners){
    if(page==Settings||page==LinkInfo){
      field(10,27,0,accent,Extra);
      band(4,42,229,23,palette.accent);
      field(12,46,page==Settings?0:1,selectedInk,Primary);
      field(10,70,1,fg,Secondary);field(10,91,0,dim,KeyDetail);
    }else detailFields(page,fg,dim,accent);
    field(10,116,1,panelBar.ink,Footer);
    return;
  }
  const auto &m=d.latest();
  (void)tick;
  if(buddy){
    drawBuddy(pet,m.state,palette);
    if(m.source||mic){
      if(fovea)stamp(panel::wordmark,96,30);
      else label(96,31,1,fg,petName(pet));
      alignRight(233,31,dim,clock);
      homeTasks(d,palette);
    }else{
      label(96,33,3,fg,clock);
      if(fovea)stamp(panel::wordmark,96,64);
      else label(96,65,1,accent,petName(pet));
      label(96,88,1,dim,ui("暂无 Agent 消息","No messages"));
    }
    if(page==Partners){
      label(8,116,1,palette.accent,ui("< 伙伴桌面 >","< Buddy >"));
      alignRight(232,116,panelBar.ink,ui("↑↓ 换伙伴","↑↓ Buddy"));
    }else{
      label(8,116,1,panelBar.muted,ui("伙伴桌面","Buddy"));
      alignRight(207,116,panelBar.ink,"Fn + Enter");
      stamp(panel::nav1,216,117,palette.accent);
    }
    return;
  }
  if(page==Agents||page==NewsDetail)agentPanel(d,page==NewsDetail,palette);
  else keyboardPanel(page,d,palette,cfg);
}
}
