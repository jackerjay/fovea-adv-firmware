#pragma once
#include <stdint.h>
#include <string.h>

namespace dot {
// Text fields are bounded by the next fixed graphic, or by the right margin.
inline int fieldWidth(int x,int y){
  if(y==9 && x==48)return 66;   // device ID, before the mic badge
  if(y==9 && x==166)return 32;  // percentage, before the battery icon
  if(y==81 && x==10)return 68;  // dashboard, before the dial
  if(y==89 && x==10)return 152; // current binding, before the action count
  if(x==11 && y>=21 && y<=97)return 144; // SSID, before signal strength
  if(x==40 && (y==29||y==59||y==89))return 89; // group before the wait marker
  if(x==30 && y>=21&&y<113)return 131; // task label before status
  if(x==30 && y==2)return 94;
  if(y==31 && x==96)return 92;  // theme, before the clock
  if(y==59 && x==125)return 78; // agent state, before the activity dots
  return 232-x;
}
// Each row uses the same timing as the 240 x 135 simulator. No delay or heap
// allocation in the capture loop. Unsigned subtraction tolerates millis() wrap.
struct ScrollRows {
  struct Row {
    int x=0,y=0;
    uint32_t start=0,frame=0;
    char text[96]{};
  };
  Row rows[6]{};
  uint32_t frame=0;
  int used=0;
  void begin(){++frame;used=0;}
  int offset(int x,int y,const char *s,int extra,uint32_t now){
    if(extra<=0 || used>=6)return 0;
    Row &row=rows[used++];
    if(row.frame+1!=frame || row.x!=x || row.y!=y || strcmp(row.text,s)){
      row.x=x;row.y=y;row.start=now;
      strncpy(row.text,s,sizeof(row.text)-1);
    }
    row.frame=frame;
    const uint32_t travel=(uint32_t(extra)*1000+23)/24;
    const uint32_t phase=(now-row.start)%(travel+2400);
    if(phase<=1200)return 0;
    if(phase>=travel+1200)return extra;
    return int((phase-1200)*24/1000);
  }
};
}
