#pragma once
#include "Desk.hpp"
#include "FirmwareView.hpp"
#include "Theme.hpp"
namespace dot {
enum DesktopPage { Partners=10, Agents, Layers, KeyPick, KeyEdit, NewsDetail };
struct Desktop {
  int pet=12,layer=0,key=15,choice=0,focus=0,count=0;
  AgentMessage recent[6]{};
  void push(AgentMessage m){
    if(!m.source){count=focus=0;memset(recent,0,sizeof(recent));return;}
    if(count<6)count++;
    for(int i=count-1;i>0;i--)recent[i]=recent[i-1];
    recent[0]=m;focus=0;
  }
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
void activity(int x,int y,int tick,int state,int ink,int bg){
  if(state==1){
    const int ring[][2]={{0,-8},{6,-6},{8,0},{6,6},{0,8},{-6,6},{-8,0},{-6,-6}};
    for(int j=0;j<8;j++){
      int i=(tick+8-j)%8,alpha=100-j*11,c=0;
      for(int k=0;k<24;k+=8)c|=((((ink>>k)&255)*alpha+((bg>>k)&255)*(100-alpha))/100)<<k;
      box(x+ring[i][0]-2,y+ring[i][1]-2,4,4,c);
    }
  }else if(state==2){
    box(x-9,y-8,18,15,ink);box(x-6,y+7,5,2,ink);box(x-6,y+9,3,2,ink);
    label(x-3,y-4,0,bg,"?");
  }else if(state==3)box(x-8,y-8,16,16,ink);
  else if(state==4){
    for(int i=0;i<6;i++)box(x-9+i,y-1+i,3,3,ink);
    for(int i=0;i<12;i++)box(x-4+i,y+4-i,3,3,ink);
  }else if(state==5)for(int i=-7;i<7;i++){box(x+i,y+i,3,3,ink);box(x+i,y-i-1,3,3,ink);}
}
// All poses use the supplied native-resolution tiles. The gaze follows the
// brand dot. Transient reactions are timed from state changes, never from a
// paint count, so delayed frames cannot slow down typing or the animation.
inline void sparkle(int x,int y,int radius,int color){
  if(radius<=0)return;
  box(x-radius,y,2*radius+1,1,color);box(x,y-radius,1,2*radius+1,color);
  if(radius>=3)box(x-1,y-1,3,3,color);
}
inline void drawBuddy(int pet,int state,const CompanionTheme &t){
  const unsigned time=motion.ms,age=time-motion.changed;
  int beat=time%(state==1?1120:3040);
  bool blink=time%4450<126 || (time%4450>320&&time%4450<408&&time%8900>4450);
  int lift=beat<640?startup::arc(beat,640,state==1?3:2):0;
  int tilt=0;
  if(age<440 && state!=3 && state!=5)lift+=startup::arc(age,440,4);
  if(state==4&&age>=440&&age<740)lift+=startup::arc(age-440,300,2);
  if(state==5&&age<420)tilt=(age/70)%2?2:-2;
  int x=5+tilt,y=25-(lift>4?4:lift);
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
      box(x+col,y+row,length,1,rgb332(v));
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
    if(state==4||state==0){
      int pulse=time%2200;
      if(pulse<800)sparkle(x+77,y+11,pulse<400?1+pulse/120:1+(800-pulse)/120,t.accent);
    }
  }
}
static_assert(sizeof(companionThemes)/sizeof(*companionThemes)==sizeof(tiles)/sizeof(*tiles));
void drawDesktop(int page,int pet,int tick,bool linked,bool mic,bool usb,int battery,int active,
                 const Config &cfg,const char *clock){
  const auto &d=desktop;
  if(page==Partners)pet=d.pet;
  const auto &palette=companionThemes[pet];
  bool buddy=page==Home||page==Partners;
  const bool fovea=pet==12;
  const int fg=palette.ink,dim=palette.muted,accent=palette.emphasis;
  box(0,21,240,92,palette.bg);box(0,113,240,22,panelBar.bg);
  bar(linked,mic,page!=Home,usb,battery,active,palette.accent);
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
  if(page==Live||page==Finishing){
    const bool rec=page==Live;
    const int color=rec?palette.states[5]:accent;
    box(10,35,6,6,color);
    label(21,34,0,color,rec?"ON AIR":"DRAIN");
    field(168,30,2,fg,Elapsed);
    chart(15,52,210,52,color);
    label(10,116,1,panelBar.ink,rec?ui("松开结束      Esc 取消","Release to end   Esc cancel"):
      ui("等待尾音播放完成","Finishing audio"));
    return;
  }
  if(page!=Home && page<Partners){
    if(page==Settings||page==LinkInfo){
      int dx=motion.inset();
      field(10+dx,27,0,accent,Extra);
      band(5+dx,42,230-dx,23,palette.accent);
      field(12+dx,46,page==Settings?0:1,selectedInk,Primary);
      field(10,70,1,fg,Secondary);field(10,91,0,dim,KeyDetail);
    }else detailFields(page,fg,dim,accent);
    field(10,116,1,panelBar.ink,Footer);
    return;
  }
  auto m=d.recent[page==NewsDetail?d.focus:0];
  const char *bottom="",*hint="";
  if(buddy){
    drawBuddy(pet,m.state,palette);
    if(m.source){
      int c=palette.states[m.state];
      if(fovea)stamp(panel::wordmark,96,30);
      else label(96,31,1,fg,petName(pet));
      alignRight(233,31,dim,clock);
      activity(107,67,tick,m.state,c,palette.bg);
      label(125,59,1,c,agentState(m.state));
      if(m.state==1)for(int i=0;i<3;i++)box(208+8*i,70,4,4,(tick/3)%4>i?c:dim);
      label(96,88,1,fg,m.text[0]?m.text:"Codex");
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
  }else if(page==Agents||page==NewsDetail){
    if(!d.count)label(10,54,1,fg,ui("暂无 Agent 消息","No Agent events"));
    else if(page==NewsDetail){
      label(10,31,1,accent,m.source==1?"Codex":"Claude Code");
      label(112,31,1,fg,agentState(m.state));label(10,70,1,fg,m.text);
    }else{
      int start=d.focus>2?d.focus-2:0;
      int cursor=motion.focus((d.focus-start)*28);
      band(5,25+cursor,230,24,palette.accent);
      for(int i=start;i<start+3&&i<d.count;i++){
        auto &item=d.recent[i];int y=29+(i-start)*28;
        const bool selected=cursor-(y-29)<13&&(y-29)-cursor<13;
        label(10,y,1,selected?selectedInk:accent,agentState(item.state));label(104,y,1,selected?selectedInk:fg,item.text[0]?item.text:"Codex");
      }
    }
    bottom=page==NewsDetail?ui("Agent 监控","Agents"):ui("< Agent 监控 >","< Agents >");
    hint=page==NewsDetail?ui("↑↓历史 Esc返回","↑↓ Log  Esc"):ui("↑↓切换 Enter看","↑↓ Enter");
  }else{
    char buf[80];
    const char *layers[]={ui("基础层","Base"),"Fn","L2","L3"};
    snprintf(buf,sizeof(buf),"L%d %s",d.layer,layers[d.layer]);
    label(10,31,1,accent,buf);
    if(page==Layers){
      snprintf(buf,sizeof(buf),"%d / 4",d.layer+1);
      alignRight(232,31,dim,buf);
      int changed=0;
      for(auto key:cfg.map.values[d.layer])if(key!=inheritKey)changed++;
      snprintf(buf,sizeof(buf),ui("已改 %d 个键","%d remapped"),changed);
      label(10,65,1,fg,changed?buf:ui("默认键位","Default keys"));
      label(11,90,1,dim,ui("Enter 选择要修改的按键","Enter to select a key"));
      bottom=ui("< 键盘配置 >","< Keys >");hint=ui("↑↓ 切换层","↑↓ Layer");
    }else{
      bool picking=page==KeyPick;
      alignRight(232,31,dim,picking?ui("选择按键","Pick key"):ui("选择动作","Action"));
      label(10,59,1,fg,keyLegend(d.key));label(89,59,1,dim,"→");
      const char *out=bindingTitle(cfg,d.layer,d.key,buf,sizeof(buf));
      label(110,59,1,fg,picking||d.choice==presetCount?out:presetNames[d.choice]);
      if(picking){
        for(int i=0;i<56;i++){
          const int x=10+i%14*11,y=85+i/14*6;
          if(i==d.key&&palette.light)box(x-1,y-1,11,6,fg);
          box(x,y,9,4,d.key==i?palette.accent:palette.key);
        }
        alignRight(232,89,dim,reservedKey(d.layer,d.key)?ui("保留键","Locked"):ui("Enter改","Enter"));
      }else{
        char current[96];snprintf(current,sizeof(current),ui("当前为 %s","Now %s"),out);
        label(10,89,1,dim,current);
        snprintf(buf,sizeof(buf),"%d / %d",d.choice+1,choiceCount(cfg.map.values[d.layer][d.key]));
        alignRight(232,89,accent,buf);
      }
      bottom=ui("键盘配置","Keys");
      hint=picking?ui("方向键选键","Arrows to pick"):ui("↑↓选 Enter存","↑↓ Enter save");
    }
  }
  label(8,116,1,palette.accent,bottom);
  alignRight(232,116,panelBar.ink,hint);
}
}
