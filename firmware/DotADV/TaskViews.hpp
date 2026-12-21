#pragma once
// Included alongside the rest of the LCD drawing primitives, in namespace dot.
#include "AgentMarks.hpp"
inline const char *agentName(int source){
  return source==1?"Codex":source==2?"Claude Code":"DeepSeek";
}
inline void brandMark(int source,int x,int y,int size,bool light,int bg){
  const auto &mark=agentMarks[(size==16?6:0)+(source-1)*2+!light];
  for(int j=0;j<size;j++)for(int i=0;i<24;i++){
    const int a=mark.alpha[j*24+i];
    if(!a)continue;
    int ink=0;
    for(int k=0;k<24;k+=8)
      ink|=((((mark.ink>>k)&255)*a+((bg>>k)&255)*(255-a)+127)/255)<<k;
    box(x-12+i,y-size/2+j,1,1,ink);
  }
}
inline void signalBars(int x,int cy,int ink,int phase=0){
  constexpr int heights[]={4,8,12,7,10,5};
  for(int i=0;i<3;i++){
    int h=heights[(motion.ms/110+i*2+phase)%6];
    box(x+i*4,cy-h/2,2,h,ink);
  }
}
inline void pendingCount(int right,int cy,int n,int ink,int bg){
  char buf[8];snprintf(buf,sizeof(buf),"%d",n);
  const int x=right-(n>9?16:8)-17;
  band(x,cy-7,14,13,ink);box(x+3,cy+6,4,2,ink);box(x+3,cy+8,2,1,ink);
  box(x+6,cy-5,2,5,bg);box(x+6,cy+2,2,2,bg);
  alignRight(right,cy-8,ink,buf);
}
inline void stateMark(int x,int y,int state,int c,int bg){
  if(state==1)signalBars(x-5,y,c);
  else if(state==2){
    band(x-6,y-7,13,14,c);box(x-1,y-5,2,6,bg);box(x-1,y+3,2,2,bg);
  }else if(state==3)box(x-4,y-4,8,8,c);
  else if(state==4){
    for(int i=0;i<4;i++)box(x-5+i,y+i,2,2,c);
    for(int i=0;i<8;i++)box(x-2+i,y+3-i,2,2,c);
  }else if(state==5){
    for(int i=-4;i<=4;i++){box(x+i,y+i,2,2,c);box(x+i,y-i,2,2,c);}
  }
}
inline void homeTasks(const AgentBoard &d,const CompanionTheme &t){
  const int running=d.total(0,1),waiting=d.total(0,2);
  const auto &m=d.latest();
  if(!m.source||d.slots[d.order[0]].key||running||waiting){
    char buf[8];snprintf(buf,sizeof(buf),"%d",running);
    const int w=running>9?41:29;
    band(96,54,w,27,t.accent);
    label(97+(w-(running>9?36:18))/2,57,3,selectedInk,buf);
    label(96+w+6,59,1,t.ink,agentState(1));
    if(waiting)pendingCount(232,67,waiting,t.states[2],t.bg);
    if(running&&(!waiting||(running<10&&waiting<10)))
      signalBars(waiting?193:219,67,t.states[1]);
  }else{
    stateMark(105,67,m.state,t.states[m.state],t.bg);
    label(119,59,1,t.ink,agentState(m.state));
  }
  if(!m.source){label(96,89,1,t.muted,ui("暂无 Agent 消息","No messages"));return;}
  brandMark(m.source,103,97,14,t.light,t.bg);
  label(115,89,1,t.ink,*m.text?m.text:agentName(m.source));
}
inline void taskTitle(const AgentBoard::Task &task,int x,int y,int ink){
  if(!task.key){label(x,y,1,ink,ui("最近动态","Activity"));return;}
  char text[32];snprintf(text,sizeof(text),ui("任务 #%04X","Task #%04X"),unsigned(task.key&65535));
  label(x,y,1,ink,text);
}
inline const char *shortState(int s){
  return s==2?ui("待确认","Waiting"):agentState(s);
}
// Width is in half-width cells. Never split UTF-8 when wrapping optional
// summaries. A valid 79-byte body requires at most three 28-cell lines.
struct MessageLines {
  char lines[4][84]{};
  int count=0;
  explicit MessageLines(const char *p){
    while(*p&&count<4){
      while(*p==' ')p++;
      const char *q=p,*space=nullptr;
      int width=0;
      while(*q){
        const int cells=uint8_t(*q)<128?1:2;
        if(width+cells>28)break;
        if(*q==' ')space=q;
        width+=cells;
        do{q++;}while((uint8_t(*q)&0xc0)==0x80);
      }
      if(*q&&space&&space-p>=14)q=space;
      memcpy(lines[count++],p,q-p);p=q;
    }
  }
};
inline const char *taskDetail(const AgentBoard &d,const AgentBoard::Task &task,const CompanionTheme &t){
  const auto &entry=task.items[d.event];
  const auto &m=entry.message;
  char text[32];
  if(task.key){
    snprintf(text,sizeof(text),"#%04X",unsigned(task.key&65535));
    alignRight(232,2,panelBar.ink,text);
  }
  stateMark(14,35,m.state,t.states[m.state],t.bg);
  taskTitle(task,29,27,t.ink);
  alignRight(232,27,t.states[m.state],shortState(m.state));
  MessageLines lines(*m.text?m.text:agentState(m.state));
  const int start=lines.count>2?(d.part%2)*2:0;
  if(lines.count-start>1){
    label(8,48,1,t.ink,lines.lines[start]);label(8,68,1,t.ink,lines.lines[start+1]);
  }else label(8,59,1,t.muted,lines.lines[start]);
  strcpy(text,"--:--");
  if(validZone(d.zone)&&validUTC(entry.at)){
    const unsigned sec=entry.at+d.zone*60;
    snprintf(text,sizeof(text),"%02u:%02u",sec/3600%24,sec/60%60);
  }
  label(8,91,1,t.muted,text);
  if(task.used>1){
    const int unit=task.used<=5?15:76/task.used;
    for(int i=0;i<task.used;i++)box(57+unit*i,97,unit-2,4,d.event==i?t.emphasis:t.key);
  }
  snprintf(text,sizeof(text),ui("消息 %d/%d","Event %d/%d"),d.event+1,task.used);
  alignRight(232,91,t.muted,text);
  if(!d.event&&m.state==2)return ui("请在原应用处理","Use source app");
  if(lines.count>2)return start?ui("←→ 更多 2/2","←→ More 2/2"):ui("←→ 更多 1/2","←→ More 1/2");
  return task.used>1?ui("↑↓ 浏览历史","↑↓ History"):"";
}
inline void agentPanel(const AgentBoard &d,bool nested,const CompanionTheme &t){
  const char *hint=ui("↑↓选 Enter看","↑↓ Enter");
  int keys[AgentBoard::capacity];char buf[32];
  if(!d.count){
    label(10,54,1,t.muted,ui("暂无 Agent 消息","No Agent events"));hint="";
  }else if(!nested){
    const int n=d.groups(keys);
    const int focus=37+motion.focus(30*d.position(keys,n,d.source));
    band(4,focus-13,231,26,t.accent);
    for(int i=0;i<n;i++){
      const int src=keys[i],cy=37+i*30;
      const bool sel=cy-focus<15&&focus-cy<15;
      const int fg=sel?selectedInk:t.ink;
      brandMark(src,24,cy,16,sel||t.light,sel?t.accent:t.bg);
      label(40,cy-8,1,fg,agentName(src));
      int waiting=d.total(src,2),running=d.total(src,1);
      if(waiting)pendingCount(160,cy,waiting,sel?fg:t.states[2],sel?t.accent:t.bg);
      if(running)signalBars(169,cy,sel?fg:t.states[1],i*2);
      int keyed=0;
      for(int k=0;k<d.count;++k)if(d.slots[k].key&&d.slots[k].head().source==src)++keyed;
      if(keyed)snprintf(buf,sizeof(buf),"%d",running);else strcpy(buf,"-");
      label(211-(running>9?24:12),cy-7,2,fg,buf);
      arrowHead(222,cy,sel?fg:t.muted);
    }
  }else{
    box(0,0,240,21,panelBar.bg);
    brandMark(d.source,16,10,14,false,panelBar.bg);
    label(30,2,1,t.accent,agentName(d.source));
    const int n=d.tasks(keys),idx=d.position(keys,n,d.slot);
    if(d.log)hint=taskDetail(d,d.slots[keys[idx]],t);
    else{
      snprintf(buf,sizeof(buf),"%d %s",d.total(d.source,1),agentState(1));
      alignRight(232,2,panelBar.ink,!d.slots[keys[0]].key?ui("最近动态","Activity"):buf);
      MenuList rows(idx,n,t.accent);
      for(int i=0;i<n;i++)if(rows.visible(i)){
        const auto &task=d.slots[keys[i]];
        const int state=task.head().state,y=rows.y(i);
        const bool active=rows.active(i);
        const int ink=active?selectedInk:t.states[state];
        stateMark(16,y+8,state,ink,active?t.accent:t.bg);
        taskTitle(task,30,y,active?selectedInk:t.ink);
        alignRight(226,y,ink,shortState(state));
      }
    }
  }
  label(8,116,1,t.accent,nested?ui("Esc 返回","Esc Back"):ui("<Agent 监控>","< Agents >"));
  alignRight(232,116,panelBar.ink,hint);
}
