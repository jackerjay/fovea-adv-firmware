#pragma once
#include "Face.hpp"
#include "Scroll.hpp"
#include "Version.hpp"
#include "Desktop.hpp"
#include "AirRunner.hpp"
#include "DriveMenu.hpp"
#include "PowerPort.hpp"
#if __has_include(<CompactFontData.hpp>)
#include "CompactFont.hpp"
#endif
namespace dot {
#if __has_include(<CompactFontData.hpp>)
inline const auto *panelFont=&compactfont::panel;
#else
inline auto *panelFont=&fonts::efontCN_16;
#endif
Radio radio;
SystemRTC systemRTC;
DeviceClock panelClock;
Capture audio;
wave::Meter meter;
bool waveTail=false;
USBHIDKeyboard cable;
Keyboard keyboard;
Report sent;
VoiceProfiles profiles,editing;
MatchView match;
Mask held=0,previous=0,ignore=0;
bool usb=false,linked=false,hasBridge=false,drawNow=true,hadG0=false;
bool voiceFromG0=false,holdingHotkey=false,shownCandidate=false;
// The physical trigger stays down. A tap itself must never be held for the
// duration of a recording. Each report is sent on a separate loop iteration.
enum TapStage {TapIdle,TapPending,TapLead,TapDown,TapTrail,TapGap,TapDone};
TapStage tapStage=TapIdle;
uint32_t tapAt=0;
bool closingTap=false;
bool ownsKeyboard(){return holdingHotkey || tapStage!=TapIdle;}
int page=Home, battery=-1,theme=0,resumePage=Home;
bool wired=false;
bool shortcuts(){return linked && (!usb || wired);}
uint32_t now=0,deadline=0,finished=0,revision=0,lastPaint=0,lastCheck=0,lastPower=0;
char message[96]{};
M5Canvas canvas(&M5Cardputer.Display);
ScrollRows scrolling;
Mirror mirror;
startup::Intro intro;
power::Idle idlePower;
#ifdef FOVEA_DIRECT
bool bootCheck=false,updated=false;
uint32_t otaSession=0;
#endif
bool changedPet=false;
uint32_t chosenAt=0;
bool buffered=false;
lgfx::LGFXBase &screen(){if(buffered)return canvas;return M5Cardputer.Display;}
extern "C" void box(int x,int y,int w,int h,int c){if(w>0&&h>0)screen().fillRect(x,y,w,h,uint32_t(c));}
extern "C" void segment(int x,int y,int u,int v,int c){screen().drawLine(x,y,u,v,uint32_t(c));}
extern "C" void label(int x,int y,int font,int c,const char *s){
  auto &lcd=screen();
  if(font==1)lcd.setFont(panelFont);else lcd.setFont(&fonts::Font0);
  lcd.setTextSize(font>=2?font:1);lcd.setTextColor(uint32_t(c));
  const int width=fieldWidth(x,y),extra=lcd.textWidth(s)-width;
  if(extra<=0){lcd.drawString(s,x,y);return;}
  const int shift=scrolling.offset(x,y,s,extra,now);
  lcd.setClipRect(x,y,width,font==0?8:16);
  lcd.drawString(s,x-shift,y);
  lcd.clearClipRect();
}
void alignRight(int right,int y,int color,const char *text){
  auto &lcd=screen();lcd.setFont(panelFont);lcd.setTextSize(1);
  label(right-lcd.textWidth(text),y,1,color,text);
}
extern "C" int activeKey(int i){return !!(held&keyMask(i));}
extern "C" int amplitude(int i){return audio.level[i];}
const char *voiceState(){
  if(!radio.trusted)return ui("蓝牙未连接","BLE offline");
  if(!match.bound)return ui("语音未匹配","Voice unpaired");
  if(radio.mtu<99)return ui("包长不足","MTU too small");
  if(!hasBridge)return ui("语音桥离线","Bridge offline");
  return profiles.current().active() && !shortcuts()?ui("需蓝牙键盘","Use BLE keys"):ui("语音就绪","Voice ready");
}
extern "C" void field(int x,int y,int font,int c,int id){
  auto &mic=profiles.current();
  char buf[96]={},key[32]={};const char *s="";
  mic.name(key,sizeof(key));
  if(id==Battery){if(battery<0)s="--";else{snprintf(buf,sizeof(buf),"%3d%%",battery);s=buf;}}
  else if(id==Identity)s=hasBridge?match.host:radio.name;
  else if(id==MicMode)s=profiles.mode();
  else if(id==Voice)s=voiceState();
  else if(id==Elapsed){
    unsigned sec=((page==Finishing?finished:millis())-audio.started)/1000;
    snprintf(buf,sizeof(buf),"%02u:%02u",sec/60,sec%60);s=buf;
  }else if(id==Hint){
    if(!radio.trusted)s=ui("Fn+P 配对    Fn+U USB","Fn+P Pair    Fn+U USB");
    else if(!match.bound)s=ui("Fn+P 匹配    Fn+I 详情","Fn+P Link   Fn+I Info");
    else if(!hasBridge)s=ui("Fn+I 连接    Fn+G 设置","Fn+I Info   Fn+G Setup");
    else if(mic.active() && usb)s=ui("Fn+U 蓝牙    Fn+G 设置","Fn+U BLE   Fn+G Setup");
    else if(mic.active() && !linked)s=ui("等待键盘     Fn+G 设置","Wait for keys   Fn+G Setup");
    else if(mic.source==1)s=ui("Fn+空格 说话  Fn+G 设置","Fn+Space Talk   Fn+G Setup");
    else if(!mic.active())s=ui("G0 说话      Fn+G 设置","G0 Talk      Fn+G Setup");
    else{snprintf(buf,sizeof(buf),"G0 %s  %s  Fn+G",profiles.mode(),key);s=buf;font=0;y=115;}
  }else if(page==Notice){
    if(id==Extra)s="DOT  /  STATUS";
    if(id==Primary)s=message;
    if(id==Footer)s=ui("Fn+I 连接    Fn+G 设置","Fn+I Info   Fn+G Setup");
  }else if(page==Settings){
    auto &draft=editing.current();
    if(id==Extra){snprintf(buf,sizeof(buf),"MIC / %s   %s",editing.mode(),draft.trigger());s=buf;}
    if(id==Primary){draft.name(buf,sizeof(buf));s=buf;if(strlen(s)<=17)font=2;}
    if(id==Secondary)s=ui("A/D 热键  W/S 按钮","A/D Key  W/S Trigger");
    if(id==KeyDetail)s=editing.typeless?"Tab: HOLD       TAP / TAP":"Tab: TYPELESS    HOLD";
    if(id==Footer)s=ui("Enter 保存    Esc 取消","Enter Save    Esc Cancel");
  }else if(page==LinkInfo){
    if(id==Extra){snprintf(buf,sizeof(buf),"%s  v%s  BLE %s  MTU %d",radio.name,firmwareVersion,radio.trusted?"ON":"OFF",radio.mtu.load());s=buf;}
    if(id==Primary){snprintf(buf,sizeof(buf),"Mac  %s",match.bound?match.host:"--");s=buf;}
    if(id==Secondary)s=voiceState();
    if(id==KeyDetail){snprintf(buf,sizeof(buf),"%s %s %s",mic.source==2?"BOTH":mic.trigger(),profiles.mode(),key);s=buf;}
    if(id==Footer)s=hasBridge?ui("Esc 返回","Esc Back"):ui("Fn+P 配对    Esc 返回","Fn+P Pair    Esc Back");
  }else if(page==Pair){
    if(id==Extra)s="BLE  /  PAIR   60s";
    if(id==Primary){if(radio.pin<0)s=radio.name;else{snprintf(buf,sizeof(buf),"%06d",radio.pin.load());s=buf;}}
    if(id==Secondary)s=radio.pin<0?ui("在 Mac 上选择设备","Select device on Mac"):ui("在 Mac 上输入配对码","Enter code on Mac");
    if(id==Footer)s=ui("Esc 取消","Esc Cancel");
  }else if(page==Bind){
    if(id==Extra){snprintf(buf,sizeof(buf),"%s  /  MAC MATCH   60s",radio.name);s=buf;}
    if(id==Primary)s=match.pending?match.host:"--bind";
    if(id==Secondary)s=match.pending?ui("请核对两端编号","Check both IDs"):ui("在 Mac 上启动匹配","Start linking on Mac");
    if(id==KeyDetail && match.bound)s="REPLACE EXISTING MATCH";
    if(id==Footer)s=match.pending?ui("Enter 确认    Esc 取消","Enter OK    Esc Cancel"):ui("Esc 取消","Esc Cancel");
  }
  label(x,y,font,c,s);
}
void setLight(power::Stage next){
  if(next==idlePower.stage)return;
  idlePower.stage=next;
  const bool dark=next==power::Stage::Off;
  M5Cardputer.Display.setBrightness(dark?0:next==power::Stage::Dim?power::dimmed:power::normal);
  drawNow=true;
  mirror.stop();
  if(dark&&buffered){
    // Replace stale pixels for an authenticated viewer, without an LCD transfer.
    scrolling.begin();box(0,0,240,135,panelBar.bg);
    label(uiEnglish?76:80,59,1,panelBar.muted,ui("屏幕已熄灭","Display off"));
  }
}
void paint(){
  if(idlePower.stage==power::Stage::Off)return;
  // A quick playback receipt may precede the end of the animation. Never
  // keep a key down or the microphone open for the sake of the display.
  const unsigned at=millis();
  if(waveTail && (at-finished>=wave::tailMs || held || hadG0 || page!=resumePage)){
    waveTail=false;drawNow=true;
  }
  if(intro.dismiss(now,held||hadG0||page!=Home))drawNow=true;
#ifdef FOVEA_DIRECT
  if(updated&&(held||hadG0||page!=Home||now-intro.start>=startup::duration+800)){
    updated=false;drawNow=true;
  }
#endif
  const int view=waveTail?Finishing:page;
  int sub=0,depth=0;
  if(view==NewsDetail){
    sub=desktop.log?1+desktop.event*2+desktop.part:0;
    depth=desktop.log?2:1;
  }else if(view==Partners)sub=theme;
  else if(view==KeyPick||view==KeyEdit)depth=view==KeyEdit?2:1;
  else if(view==SystemMenu){
    sub=menu.draftWave>=0?3:int(menu.display.view);
    depth=sub==3?1:sub;
  }else if(view==Settings||view==LinkInfo||view==LanguageMenu)depth=1;
#ifdef FOVEA_AIR
  else if(view==air::pageID){sub=air::panel.editing;depth=1+sub;}
#ifdef FOVEA_DRIVE
  else if(view==drive::pageID){sub=int(drive::panel.view);depth=1+sub;}
#endif
#endif
  motion.begin(now,view,theme,desktop.latest().state,sub,depth);
  desktop.zone=panelClock.zone;
  const bool buddy=page==Home||page==Partners;
  const bool animate=view==Live || (view==Finishing && at-finished<wave::tailMs)
                     || (view==SystemMenu && menu.draftWave>=0);
  const unsigned cadence=animate?(buffered?42U:70U):intro.visible?40U:motion.moving(now)?24U:buddy?60U:110U;
  if(!drawNow && now-lastPaint<cadence)return;
  match=radio.inspect();
  bool micReady=hasBridge && (!profiles.current().active() || shortcuts());
  scrolling.begin();
#ifdef FOVEA_DIRECT
  if(update.active())drawProgress(update.progress(),now);
  else if(bootCheck)drawProgress({UpgradeStep::Test},now);
  else if(updated&&!intro.visible)drawProgress({UpgradeStep::Done},now);
  else
#endif
#ifdef FOVEA_AIR
#ifdef FOVEA_DRIVE
  if(page==drive::pageID)drive::panel.draw(companionThemes[theme]);
  else
#endif
  if(air::display(page))air::draw(theme,now);
  else
#endif
  if(idlePower.reconnecting&&page==Home)drawReconnecting(theme);
  else if(intro.visible)startup::draw(now-intro.start);
  else{
    char clock[6]="--:--";
    if((page==Home||page==Partners)&&panelClock.valid()){
      unsigned seconds=panelClock.seconds;
      snprintf(clock,sizeof(clock),"%02u:%02u",seconds/3600%24,seconds/60%60);
    }
    wave::Frame voice;
    if(view==Live || view==Finishing){
      if(view==Live){
        int peak=0;
        for(int i=27;i<30;i++)if(audio.level[i]>peak)peak=audio.level[i];
        meter.sample(at,peak);
      }
      voice={(view==Live?at:finished)-audio.started,view==Live?0U:at-finished,meter.level,voiceFromG0};
    }
    drawDesktop(view,theme,now/110,linked,micReady,usb,battery,keyboard.active,radio.desk.current,clock,voice);
  }
  if(buffered){
    bool slide=view>=SystemMenu||view==Settings||view==LinkInfo;
#ifdef FOVEA_DIRECT
    slide=slide&&!update.active()&&!bootCheck&&!updated;
#endif
    if(slide&&!intro.visible)motion.present(static_cast<uint8_t*>(canvas.getBuffer()));
    canvas.pushSprite(0,0);
  }
  shownCandidate=page==Bind && match.pending;
  drawNow=false;lastPaint=now;
}
bool route(Report r,bool force=false){
  if(!force && sent==r)return true;
  if(usb){if(!USB)return false;KeyReport k{};memcpy(&k,&r,8);cable.sendReport(&k);}
  else if(!radio.keyReport(r))return false;
  sent=r;return true;
}
void switchPage(int to){
  waveTail=false;
  if(to!=NewsDetail&&to!=Live&&to!=Finishing)desktop.log=false;
  if(to!=SystemMenu && to!=Live && to!=Finishing){
    menu.draftWave=-1;menu.display.view=power::Menu::Closed;
  }
  scrolling.begin(); // invalidate the previous view even if its last line matches
  page=to;drawNow=true;ignore|=held;keyboard={};shownCandidate=false;
}
void info(const char *s){
  snprintf(message,sizeof(message),"%s",s);deadline=millis()+1550;switchPage(Notice);
}
void releaseHotkey(){
  if(ownsKeyboard())route({});
  holdingHotkey=false;tapStage=TapIdle;closingTap=false;
}
bool sendTapPart(Report r,TapStage next){
  if(!route(r,true))return false;
  tapStage=next;tapAt=millis();return true;
}
bool advanceTap(bool drained){
  const auto &key=profiles.type;
  const bool chord=key.mod && key.code;
  Report mods{};mods.mod=key.mod;
  const uint32_t elapsed=millis()-tapAt;
  switch(tapStage){
    case TapPending:
      // Don't start dictation on a failed microphone or a zero-frame press.
      if(!audio.next)return true;
      break;
    case TapGap:
      if(!drained || elapsed<250)return true;
      closingTap=true;break;
    case TapLead:
      return elapsed<25 || sendTapPart(key.report(),TapDown);
    case TapDown:
      if(elapsed<55)return true;
      if(chord)return sendTapPart(mods,TapTrail);
      return sendTapPart({},closingTap?TapDone:TapGap);
    case TapTrail:
      return elapsed<25 || sendTapPart({},closingTap?TapDone:TapGap);
    default:return true;
  }
  return chord?sendTapPart(mods,TapLead):sendTapPart(key.report(),TapDown);
}
void abortSession(const char *why){
  bool check=tapStage!=TapIdle && tapStage!=TapPending && tapStage!=TapLead;
  if(audio.run)audio.halt();
  releaseHotkey();radio.signal(Abort,audio.sid);audio.discard();
  // Do not blindly send a toggle on cancel, timeout or reconnect.
  info(check?ui("请检查听写状态","Check dictation status"):why);
}
void startSession(bool fromG0){
  mirror.stop();
  auto &mic=profiles.current();
  if(!hasBridge){
    info(!radio.trusted?ui("请按 Fn+P 配对","Fn+P to pair"):!radio.inspect().bound?ui("请按 Fn+P 匹配 Mac","Fn+P to link Mac"):
         radio.mtu<99?ui("蓝牙 MTU 过低","BLE MTU too small"):ui("请启动 Mac 语音桥","Start Mac bridge"));return;
  }
  if(mic.active() && !shortcuts()){info(ui("请先启用蓝牙键盘","Use BLE keyboard"));return;}
  if(fromG0 && held){info(ui("请先松开键盘","Release all keys first"));return;}
  if(!audio.start(frameSamples(radio.mtu))){info(ui("麦克风启动失败","Microphone failed"));return;}
  radio.ack=0;radio.fail=0;
  if(!radio.signal(Begin,audio.sid,0,audio.samples)){
    audio.halt();audio.discard();info(ui("语音桥未响应","No response from bridge"));return;
  }
  if(profiles.typeless){
    tapStage=TapPending;closingTap=false;
  }else if(mic.active()){
    if(!route(mic.report(),true)){abortSession(ui("激活键发送失败","Shortcut failed"));return;}
    holdingHotkey=true;
  }
  resumePage=page==Notice?Home:page;
  meter={audio.started,0};
  voiceFromG0=fromG0;switchPage(Live);
}
void releaseSession(){
  audio.halt();finished=millis();
  if(!audio.pump(radio)){abortSession(ui("音频中断","Audio interrupted"));return;}
  audio.discard();
  if(!audio.next || !radio.signal(End,audio.sid,audio.next-1)){
    abortSession(!audio.next?ui("录音过短","Recording too short"):ui("收尾失败","Could not finish audio"));return;
  }
  switchPage(Finishing);
}
void pairOrBind(){
  if(hasBridge){info(ui("已匹配，Fn+I 查看","Paired. Fn+I info"));return;}
  if(radio.trusted){
    if(radio.startBinding())switchPage(Bind);else info(ui("匹配信息不可用","Pairing unavailable"));
  }else if(radio.conn<0){radio.pair(true);switchPage(Pair);}
  else info(ui("等待蓝牙认证","Waiting for BLE approval"));
}
constexpr Mask voiceChord=keyMask(Fn)|keyMask(Space);
constexpr Mask navigationChord=keyMask(Fn)|keyMask(Return);
bool returnToMenu=false;
void loadConfig(){
  auto &cfg=radio.desk.current;
  profiles=cfg.profiles();theme=desktop.pet=cfg.pet;changedPet=false;drawNow=true;
}
bool saveConfig(Config next){
  Radio::Guard guard(radio.lock);
  if(changedPet)next.pet=theme;
  if(!radio.storageOK||!radio.desk.persist(radio.prefs,next)){
    if(changedPet)loadConfig();
    info(ui("保存失败，未更改","Could not save"));return false;
  }
  loadConfig();return true;
}
void savePet(int pet){
  Config next=radio.desk.current;next.pet=pet;changedPet=false;
  if(saveConfig(next))switchPage(Home);
}
void selectRoute(){
  Config next=radio.desk.current;
  next.policy=next.policy==1?0:usb?1:2;
  if(saveConfig(next))info(next.policy==2?"USB":next.policy==1?"BLE":ui("自动选择","Automatic"));
}
void deviceAction(int action){
  switch(action){
    case NavKey:menu.item=VoiceItem;switchPage(Partners);break;
    case VoiceKey:editing=profiles;switchPage(Settings);break;
    case InfoKey:switchPage(LinkInfo);break;
    case PairKey:pairOrBind();break;
    case ThemeKey:savePet((theme+1)%13);break;
    case RouteKey:selectRoute();break;
  }
}
void menuAction(Mask hit){
  if(held==navigationChord && (hit&keyMask(Return))){switchPage(Home);return;}
  const bool choosingWave=page==SystemMenu && menu.draftWave>=0;
  const bool choosingDisplay=page==SystemMenu && menu.display.view!=power::Menu::Closed;
  if(hit&keyMask(Grave)){
    if(page==NewsDetail&&desktop.log){desktop.log=false;desktop.event=desktop.part=0;drawNow=true;return;}
    if(choosingDisplay){menu.display.back();motion.fresh=true;drawNow=true;return;}
    if(choosingWave){menu.draftWave=-1;motion.fresh=true;drawNow=true;return;}
    switchPage(page==LanguageMenu?SystemMenu:page==NewsDetail?Agents:
               page==KeyEdit?KeyPick:page==KeyPick?Layers:page==Partners?Home:Partners);return;
  }
  if((held&modKeys)&&page!=KeyPick)return;
  int direction=(hit&(keyMask(Up)|keyMask(W)))?-1:(hit&(keyMask(Down)|keyMask(S)))?1:0;
  bool enter=held==keyMask(Return) && hit==held;
  if(choosingDisplay){
    if(direction)menu.display.move(direction);
    if(enter){
      menu.display.enter(radio.prefs,radio.storageOK);
      motion.fresh=true;
    }
    if(direction||enter)drawNow=true;
    return;
  }
  if(choosingWave){
    if(direction){
      menu.draftWave=(menu.draftWave+direction+WaveCount)%WaveCount;
      menu.saveFailed=false;
    }
    if(enter){
      if(menu.wave!=menu.draftWave){
        if(!radio.storageOK || radio.prefs.putUChar("voiceWave",menu.draftWave)!=1){
          menu.saveFailed=true;return;
        }
        menu.wave=menu.draftWave;
      }
      menu.draftWave=-1;motion.fresh=true;drawNow=true;
    }
    return;
  }
  int horizontal=hit&(keyMask(Left)|keyMask(A))?-1:hit&(keyMask(Right)|keyMask(D))?1:0;
  if(horizontal && (page==SystemMenu||page==Partners||page==Agents||page==Layers)){
    int pages[]={Partners,Agents,Layers,SystemMenu};
    int idx=page==SystemMenu?3:page-int(Partners);
    int dest=pages[(idx+horizontal+4)%4];desktop.pet=theme;
    motion.direction=horizontal;switchPage(dest);return;
  }
  auto &d=desktop;
  if(page==Partners){
    if(direction){
      motion.direction=direction;theme=d.pet=(d.pet+13+direction)%13;
      changedPet=theme!=radio.desk.current.pet;chosenAt=now;drawNow=true;
    }
    if(enter)switchPage(Agents);
    return;
  }
  if(page==Agents||page==NewsDetail){
    if(d.count){
      if(direction){if(page==NewsDetail&&d.log)motion.direction=direction;d.move(page==NewsDetail,direction);}
      if(page==NewsDetail&&d.log&&horizontal){
        const auto &entry=d.slots[d.slot].items[d.event].message;
        if(MessageLines(entry.text).count>2){d.part^=1;motion.direction=horizontal;}
      }
      if(enter&&page==Agents){d.slot=-1;d.move(true,0);switchPage(NewsDetail);}
      else if(enter&&!d.log){d.event=d.part=0;d.log=true;}
      drawNow=true;
    }
    return;
  }
  if(page==Layers){
    d.layer=(d.layer+4+direction)%4;
    if(enter)switchPage(KeyPick);
    return;
  }
  if(page==KeyPick){
    if(enter){
      if(!reservedKey(d.layer,d.key)){
        d.choice=presetIndex(radio.desk.current.map.values[d.layer][d.key]);
        switchPage(KeyEdit);
      }
    }else if(direction)d.key=(d.key+56+direction*14)%56;
    else if(horizontal)d.key=d.key/14*14+(d.key%14+horizontal+14)%14;
    else for(int i=0;i<56;i++)if(hit==keyMask(i))d.key=i;
    return;
  }
  if(page==KeyEdit){
    uint16_t original=radio.desk.current.map.values[d.layer][d.key];
    int n=choiceCount(original);
    if(direction)do{d.choice=(d.choice+n+direction)%n;}while(unavailablePreset(d.layer,d.choice));
    if(unavailablePreset(d.layer,d.choice))return;
    if(enter){
      if(d.choice>=presetCount||presets[d.choice]==original){switchPage(KeyPick);return;}
      Config next=radio.desk.current;next.map.values[d.layer][d.key]=presets[d.choice];
      if(saveConfig(next))switchPage(KeyPick);
    }
    return;
  }
  if(page==LanguageMenu){
    if(direction){menu.draftEnglish=!menu.draftEnglish;menu.saveFailed=false;}
    if(!enter)return;
    // One preference, written only after explicit confirmation. Never rewrite
    // pairing credentials or the two G0 profiles when changing language.
    if(menu.draftEnglish!=uiEnglish){
      if(!radio.storageOK || radio.prefs.putBool("uiEnglish",menu.draftEnglish)!=1){
        menu.saveFailed=true;return;
      }
      uiEnglish=menu.draftEnglish;
    }
    switchPage(SystemMenu);
    return;
  }
  if(direction)menu.item=(menu.item+direction+menu.count())%menu.count();
  if(!enter)return;
  if(menu.item==menu.displayItem()){
    menu.display.open();motion.fresh=true;drawNow=true;return;
  }
  switch(menu.item){
    case VoiceItem:editing=profiles;returnToMenu=true;switchPage(Settings);break;
    case LinkItem:returnToMenu=true;switchPage(LinkInfo);break;
    case LanguageItem:
      menu.draftEnglish=uiEnglish;menu.saveFailed=false;switchPage(LanguageMenu);break;
    case TypingItem:switchPage(Home);break;
    case WaveItem:
      menu.draftWave=menu.wave;menu.saveFailed=false;motion.fresh=true;drawNow=true;break;
#ifdef FOVEA_AIR
#ifdef FOVEA_DRIVE
    case ItemCount+1:drive::manager.pause();drive::panel.begin();switchPage(drive::pageID);break;
#endif
    case ItemCount:
#ifdef FOVEA_DRIVE
      if(!drive::manager.pause())break;
#endif
      air::panel.clear();air::panel.row=air::Strategy;switchPage(air::pageID);break;
#endif
  }
}
void act(Mask hit,bool g0){
  auto &mic=profiles.current();
  bool fn=held&keyMask(Fn);
  if(page==SystemMenu || page==LanguageMenu || page>=Partners){
    if(g0 && !hadG0 && mic.usesG0()){startSession(true);return;}
    if(mic.usesSpace() && held==voiceChord && (hit&keyMask(Space))){startSession(false);return;}
    menuAction(hit);return;
  }
  if(page!=Settings && page!=LinkInfo)returnToMenu=false;
  if(page!=Home && page!=Notice && (hit&keyMask(Grave))){
    if(audio.run || page==Finishing){abortSession(ui("已停止收音","Recording stopped"));return;}
    if(page==Pair)radio.pair(false);
    if(page==Bind)radio.cancelBinding();
    switchPage(returnToMenu?SystemMenu:Home);return;
  }
  if(audio.run || page==Finishing){
    if(!hasBridge || radio.fail==audio.sid || (radio.useWire&&!wired) || (ownsKeyboard() && !shortcuts())){
      abortSession(ui("语音连接中断","Voice disconnected"));return;
    }
    if(page!=Finishing){
      if(!(voiceFromG0?g0:(held&voiceChord)==voiceChord) || now-audio.started>=300000){
        // Mic.end() can block. Do not compare this tick's old "now" to
        // "finished" recorded after halt; unsigned subtraction would wrap.
        releaseSession();return;
      }
      if(!audio.pump(radio)){abortSession(ui("音频中断","Audio interrupted"));return;}
    }
    bool drained=page==Finishing && radio.ack==audio.sid && radio.lastSeq==audio.next-1;
    if(page==Finishing && uint32_t(millis()-finished)>1500 && !closingTap){
      abortSession(ui("请检查听写状态","Check dictation status"));return;
    }
    if(tapStage!=TapIdle && !advanceTap(drained)){
      abortSession(ui("激活键发送失败","Shortcut failed"));return;
    }
    if(tapStage==TapDone || (drained && tapStage==TapIdle)){
      releaseHotkey();switchPage(resumePage);
      waveTail=millis()-finished<wave::tailMs;
    }
    return;
  }
  if(page==Pair){if(!radio.pairing())switchPage(Home);return;}
  if(page==Bind){
    if(!radio.inspect().window){info(ui("匹配已结束","Pairing ended"));return;}
    if(shownCandidate && hit==keyMask(Return) && held==hit)
      info(radio.confirmBinding()?ui("已保存匹配","Pairing saved"):ui("匹配未保存","Pairing not saved"));
    return;
  }
  if(page==Settings){
    auto &draft=editing.current();
    if(draft.capture(held,hit)){drawNow=true;return;}
    if((held&modKeys)||fn)return;
    if(hit&keyMask(Tab))editing.typeless=!editing.typeless;
    else if(hit&keyMask(Return)){
      Config next=radio.desk.current;next.voice(editing);
      if(saveConfig(next)){
        profiles=editing;info(profiles.typeless?ui("已保存 Typeless","Typeless saved"):ui("已保存长按模式","Hold mode saved"));
      }
      else info(ui("保存失败，未更改","Save failed. No changes."));
    }else if(hit&(keyMask(A)|keyMask(Left)))editing.cycle(-1);
    else if(hit&(keyMask(D)|keyMask(Right)))editing.cycle(1);
    else if(hit&(keyMask(W)|keyMask(S)))draft.source=(draft.source+((hit&keyMask(W))?2:1))%3;
    return;
  }
  if(page==LinkInfo){
    if(fn && hit&keyMask(P))pairOrBind();
    else if((fn && hit&keyMask(I)) || (hit&keyMask(Return)))switchPage(returnToMenu?SystemMenu:Home);
    return;
  }
  if(page==Notice && int32_t(now-deadline)>=0){page=Home;drawNow=true;}
  // A held Fn-layer switch plus G/I/P/T/U is a user mapping. System
  // actions are only the exact two-key chords, never prefixes of a macro.
  if(fn && !(ignore&keyMask(Fn))){
    auto chord=[&](int k){return held==(keyMask(Fn)|keyMask(k)) && (hit&keyMask(k));};
    if(chord(Return)){menu.item=VoiceItem;switchPage(Partners);return;}
    if(chord(G)){editing=profiles;switchPage(Settings);return;}
    if(chord(I)){switchPage(LinkInfo);return;}
    if(chord(P)){pairOrBind();return;}
    if(chord(T)){savePet((theme+1)%13);return;}
    if(chord(U)){
      selectRoute();return;
    }
    if(mic.usesSpace() && chord(Space)){startSession(false);return;}
  }
  if(g0 && !hadG0 && mic.usesG0())startSession(true);
}
bool wantsUSB(){
  int policy=radio.desk.current.policy;
  return policy==2||(!policy&&wired);
}
void updateDesk(bool g0){
#ifdef FOVEA_DRIVE
  drive::manager.permitted=page==Home&&!g0&&!audio.run&&!ownsKeyboard()&&!update.active()&&
    !radio.wire.copies.busy()&&!radio.wire.upgradeSize&&!air::shared.running()&&!bootCheck;
#endif
  wired=radio.poll(battery,now);
  bool recording=audio.run||page==Finishing||ownsKeyboard();
  bool idle=!recording&&!held&&!g0&&sent==Report{};
#ifdef FOVEA_DIRECT
  if(update.active())return;
#endif
  // Paint each selection at once. Coalesce a sequence of taps into one NVS write.
#ifdef FOVEA_AIR
  if(air::shared.running())idle=false;
#endif
  ClockSample sample;
  if(idle && changedPet && now-chosenAt>=500)saveConfig(radio.desk.current);
  {
    Radio::Guard guard(radio.lock);
    auto &d=radio.desk;
    if(idle && d.clock.pending){sample=d.clock;d.clock.pending=false;}
    if(d.news){desktop.push(d.pending,d.pendingTask,d.pendingAt);d.news=false;drawNow=true;}
    if(d.commit(radio.prefs,idle&&!changedPet&&(page==Home||page==Partners)&&radio.storageOK,now))loadConfig();
  }
  unsigned previousMinute=panelClock.seconds/60;
  panelClock.tick(systemRTC,millis(),sample);
  if(sample.pending && radio.storageOK)panelClock.save(radio.prefs);
  if(previousMinute!=panelClock.seconds/60)drawNow=true;
  if(!recording && !held && sent==Report{} && !g0){
    if(usb!=wantsUSB()){
      if(linked)route({},true);
      usb=wantsUSB();linked=false;sent={};keyboard={};drawNow=true;
    }
    radio.useWire=wired && radio.desk.current.policy!=1;
  }
}
void publishStatus(){
  static uint16_t seq=0;
  static uint32_t routesRev=0;
  static bool dirty=false,changed=false;
  static uint32_t last=0;
  auto &d=radio.desk;
  auto &c=d.current;
  int k=linked?(usb?3:2):1;
  bool verified=radio.inspect().verified;
  int management=wired&&c.policy!=1?3:verified?2:1;
  bool talk=hasBridge&&(!profiles.current().active()||shortcuts());
  int voice=talk?(radio.useWire?3:2):1;
  int screenFlags=(buffered?1:0)|(uiEnglish?2:0)|(panelClock.valid()?128:0);
#ifdef FOVEA_AIR
#ifdef FOVEA_DRIVE
  if(page==drive::pageID)screenFlags|=32;
#endif
  if(air::display(page))screenFlags|=32;
  if(air::shared.running())screenFlags|=64;
#endif
#ifdef FOVEA_DIRECT
  if(!bootCheck){
    static const uint8_t slot=runningSlotFlags();
    if(slot)screenFlags|=4|slot;
  }
#endif
  uint8_t s[16]={1,16,0,0,0,uint8_t(k),keyboard.active,uint8_t(audio.run?1:page==Finishing?2:0),
                 c.mode,profiles.current().source,c.pet,uint8_t(screenFlags)};
  put32(s+12,c.rev);
  int ble=(radio.trusted&&radio.keys?1:0)|(hasBridge?2:0)|(verified?12:0);
  int cableMask=wired?(hasBridge?15:13):0;
  int why=wantsUSB()!=usb?1:c.policy?5:!wired&&USB?2:0;
  uint8_t r[16]={1,16,0,0,0,0,0,0,uint8_t(ble),uint8_t(cableMask),uint8_t(k),uint8_t(voice),
                 uint8_t(management),uint8_t(management),uint8_t(why),0};
  bool a=memcmp(s+4,d.state+4,12)||!d.state[0],b=memcmp(r+8,d.routes+8,8)||!d.routes[0];
  if(a||b){
    Radio::Guard guard(radio.lock);seq++;
    if(b&&memcmp(r+10,d.routes+10,4))routesRev++;
    put16(s+2,seq);put16(r+2,seq);put32(r+4,routesRev);
    memcpy(d.state,s,16);memcpy(d.routes,r,16);dirty|=a;changed|=b;
  }
  if((dirty||changed)&&now-last>=65){
    radio.emit(dirty,changed);last=now;dirty=changed=false;
  }
}
void begin(){
  const bool fromSleep=power::resume();
#ifdef FOVEA_DIRECT
  bootCheck=needsBootCheck();
#endif
  auto cfg=M5.config();cfg.internal_spk=false;cfg.internal_mic=true;
  M5Cardputer.begin(cfg,true);
  // M5GFX 0.3.1 applies the ADV panel mount offset (+1) itself.
  // Logical rotation 0 is the upright 240 x 135 landscape orientation.
  M5Cardputer.Display.setRotation(0);
  if(M5.getBoard()!=m5::board_t::board_M5CardputerADV){
#ifdef FOVEA_DIRECT
    if(bootCheck)esp_ota_mark_app_invalid_rollback_and_reboot();
#endif
    M5Cardputer.Display.drawString("DOT requires Cardputer ADV",4,14);while(true)delay(1000);
  }
  M5Cardputer.Speaker.end();audio.init();M5Cardputer.Display.setBrightness(power::normal);
  USB.productName("Fovea ADV");cable.begin();radio.wire.init();USB.begin();radio.init();
  if(radio.storageOK)panelClock.load(radio.prefs);
  uiEnglish=radio.storageOK && radio.prefs.getBool("uiEnglish",false);
  menu.wave=radio.storageOK?radio.prefs.getUChar("voiceWave",Flow):Flow;
  if(menu.wave>=WaveCount)menu.wave=Flow;
  menu.display={};
  if(radio.storageOK)menu.display.saved=power::Policy::decode(
    radio.prefs.getUChar("dispPower",power::Policy{}.packed()));
  if(radio.storageOK)profiles=VoiceProfiles::load(radio.prefs.getULong64("micModes",0),
                                                 radio.prefs.getUInt("mic",0));
  radio.desk.load(radio.prefs,profiles);loadConfig();
  canvas.setColorDepth(8);buffered=canvas.createSprite(240,135)!=nullptr;
  M5Cardputer.update();hadG0=M5Cardputer.BtnA.isPressed();
  battery=M5Cardputer.Power.getBatteryLevel();
#ifdef FOVEA_AIR
#ifdef FOVEA_DRIVE
  menu.drive=true;
#endif
  menu.wireless=true;air::load();
  air::lastActivity=millis();
  if(!bootCheck)air::bootOK();
#ifdef FOVEA_DRIVE
  if(fromSleep&&!bootCheck&&power::wifiWasUp)drive::manager.restoreLink();
#endif
#endif
  intro.begin(millis());
  idlePower.begin(millis(),fromSleep);
  if(fromSleep)intro.visible=false;
}
void mirrorScreen(){
#ifdef FOVEA_DRIVE
  if(page==drive::pageID){mirror.stop();return;}
#endif
#ifdef FOVEA_AIR
  if(page==air::pageID||air::display(page)){mirror.stop();return;}
#endif
  if(!buffered||audio.run||page==Finishing||waveTail||ownsKeyboard()||page==Pair||page==Bind){
    mirror.stop();return;
  }
  int available=0;
  auto viewer=radio.viewer(now,available);
  mirror.poll(viewer,now,static_cast<const uint8_t*>(canvas.getBuffer()),page,theme,available,
    [&](const uint8_t *data,size_t size){return radio.displayPacket(viewer,data,size);});
}
#ifdef FOVEA_DIRECT
bool updateTick(bool g0){
  if(bootCheck){
    // Only confirm a new slot after actual hardware init and a rendered frame.
    // Neither the Mac, a network connection nor an SD card is a prerequisite.
    paint();
    if(now-intro.start<450&&!held&&!g0){delay(2);return true;}
    bool ok=M5Cardputer.Display.width()==240&&M5Cardputer.Display.height()==135&&
      radio.storageOK&&radio.desk.current.valid()&&radio.server&&radio.kbd&&buffered;
    bootCheck=false;
    if(!ok||esp_ota_mark_app_valid_cancel_rollback()!=ESP_OK){
      drawProgress({UpgradeStep::Rollback},now);
      if(buffered)canvas.pushSprite(0,0);
      esp_ota_mark_app_invalid_rollback_and_reboot();
      esp_restart();
    }
#ifdef FOVEA_AIR
    air::bootOK();
#endif
    intro.begin(now);updated=true;drawNow=true;
  }
  auto &wire=radio.wire;
  bool active=update.active();
  auto before=update.state;
  {
    // BLE reauthentication also resets the wired session. Never process a
    // pending request across that boundary, including a boot-slot commit.
    Radio::Guard guard(radio.lock);
    if(!active&&!wire.upgradeSize)return false;
    update.poll(now,wire.online&&otaSession==wire.session,held==keyMask(Return)&&!previous,
                g0||bool(held&keyMask(Grave)));
    if(wire.upgradeSize){
      bool idle=page==Home&&!audio.run&&!ownsKeyboard()&&!g0&&!held&&!previous&&
        sent==Report{}&&!changedPet&&radio.storageOK&&!radio.desk.waiting&&!radio.pairing();
#ifdef ARDUINO
      idle=idle&&!wire.copies.busy()&&!air::shared.running();
#ifdef FOVEA_DRIVE
      idle=idle&&drive::manager.pause();
#endif
#endif
      uint8_t response[6];
      update.receive(wire.upgrade,wire.upgradeSize,response,now,idle);
      if(!active&&update.active())otaSession=wire.session;
      wire.upgradeSize=0;wire.send(7,response,sizeof(response));
    }
  }
  if(before!=update.state)drawNow=true;
  if(active||update.active()){
    idlePower.last=now;setLight(power::Stage::Bright);
#ifdef FOVEA_DRIVE
    drive::manager.resumeWork();
#endif
    intro.visible=updated=false;ignore|=held;previous=held;hadG0=g0;
    mirror.stop();paint();delay(1);return true;
  }
  return false;
}
#endif
#ifdef FOVEA_AIR
// The normal keyboard loop keeps running during a background download. A
// keystroke or G0 cancels it. Only explicit approval and flash own input.
bool wirelessTick(bool g0){
  auto &job=air::shared;
  auto &panel=air::panel;
  Mask hit=held&~previous&~ignore;
#ifdef FOVEA_DRIVE
  if(page==drive::pageID){
    if(drive::panel.poll())drawNow=true;
    if(drive::panel.act(hit,held))switchPage(SystemMenu);
    ignore|=held;return true;
  }
#endif
  bool inMenu=page==air::pageID;
  bool conflict=audio.run||ownsKeyboard()||page==Finishing||changedPet||!radio.storageOK||
    radio.desk.waiting||radio.pairing()||!(sent==Report{});
  if(held||g0||conflict||page!=Home)air::lastActivity=now;
  const bool powered=bool(USB)||(battery>=60&&battery<=100);
  bool idle=!conflict&&!radio.wire.copies.busy()&&!radio.wire.upgradeSize;
#ifdef FOVEA_DRIVE
  auto &manager=drive::manager;
  if(manager.activity.exchange(false))air::lastActivity=now;
  if(!job.running()&&manager.busy){
    if(inMenu){ignore|=held;return true;}
    return false;
  }
  idle=idle&&!manager.ejected;
#endif
  if(job.running()){
    job.power=powered;
    auto step=job.stage.load();
    bool confirming=step==air::Stage::Ask&&air::display(page);
    bool installing=step>=air::Stage::Write;
    if(!idle||(!inMenu&&page!=Home)||g0)job.cancel=true;
    bool enter=confirming&&hit==keyMask(Return)&&held==hit&&!previous;
    if(enter&&air::promptVisible&&uint32_t(now-air::promptAt)>=500){
      job.approve=true;ignore|=held;
    }else if(hit&&(hit&keyMask(Grave)||!installing))job.cancel=true;
    // While a card is mounted by the worker, no text entry or second job.
    if(inMenu||installing||enter||(confirming&&!job.cancel.load())||
       ((hit&keyMask(Grave))&&(confirming||step==air::Stage::Countdown))){
      ignore|=held;return true;
    }
    return false;
  }
  if(air::wasRunning){air::wasRunning=false;drawNow=true;}
  if(inMenu){
    if(hit){
      auto next=job.settings;
      auto request=panel.act(hit,held,next);
      switch(request){
        case air::Choice::Back:panel.clear();switchPage(SystemMenu);break;
        case air::Choice::Save:case air::Choice::Erase:
          {
#ifdef FOVEA_DRIVE
            bool changed=strcmp(next.ssid,job.settings.ssid)||strcmp(next.pass,job.settings.pass);
#endif
            panel.error=!air::save(next,request==air::Choice::Erase);
#ifdef FOVEA_DRIVE
            if(!panel.error&&changed&&manager.worker)manager.disconnect();
#endif
            break;
          }
        case air::Choice::Start:air::start(now,powered,idle&&!g0);break;
        case air::Choice::Stay:break;
      }
      card::wipe(&next,sizeof(next));drawNow=true;
    }
    ignore|=held;return true;
  }
  if(page==Home&&idle&&powered&&!g0&&!held&&air::configured&&
      air::due(now,air::lastActivity,air::lastCheck,air::attempted)){
#ifdef FOVEA_DRIVE
    if(!manager.pause())return false;
#endif
    air::start(now,powered,true);
  }
  return false;
}
#endif
// Called only at the sleep deadline. Check again under the same lock as
// configuration writes. Never wait for the file worker or BLE while locked.
bool canSuspend(){
  Radio::Guard guard(radio.lock);
  const auto &d=radio.desk;
  if(d.waiting||(d.offset&&now-d.since<=10000))return false;
#ifdef FOVEA_DIRECT
  if(bootCheck||update.active()||radio.wire.upgradeSize)return false;
#endif
#ifdef FOVEA_AIR
  if(air::shared.running())return false;
#endif
#if defined(ARDUINO) || defined(FOVEA_TEST_AIR)
  if(radio.wire.copies.copying())return false;
#endif
#ifdef FOVEA_DRIVE
  if(!drive::manager.park())return false;
#endif
  radio.suspending=power::arm();
  return true;
}
void managePower(bool raw){
  using power::Stage;
  bool keep=held||raw||idlePower.consumeG0||audio.run||ownsKeyboard()||waveTail||
    page==Live||page==Finishing||page==Pair||page==Bind||radio.pairing();
#ifdef FOVEA_AIR
  keep=keep||(air::shared.running()&&air::shared.stage.load()>=air::Stage::Ask);
#endif
#ifdef FOVEA_DRIVE
  keep=keep||(page==drive::pageID&&drive::panel.view==drive::Panel::Confirm);
#endif
  auto next=idlePower.poll(menu.display.saved,now,keep,changedPet||!(sent==Report{}));
  if(next==Stage::Sleep){
    setLight(Stage::Off);
    if(!canSuspend())return;
    if(!radio.suspending){
      idlePower.last=now;setLight(Stage::Bright);
      info(ui("唤醒设置失败","Wake setup failed"));
    }else{
#ifdef FOVEA_DRIVE
      auto &files=drive::manager;
      power::wifiWasUp=files.worker&&WiFi.status()==WL_CONNECTED;
      if(files.worker){files.closeClient();files.disconnect();}
#endif
      power::sleep();
      return;
    }
  }else setLight(next);
#ifdef FOVEA_DRIVE
  drive::manager.resumeWork();
#endif
}
void tick(){
  M5Cardputer.update();now=millis();held=0;
  for(auto p:M5Cardputer.Keyboard.keyList())if(p.x>=0&&p.y>=0&&p.x<14&&p.y<4)held|=keyMask(p.y*14+p.x);
  const bool rawG0=M5Cardputer.BtnA.isPressed();
  bool g0=idlePower.trigger(rawG0,now);
  if(rawG0||held||previous||hadG0)idlePower.last=now;
  updateDesk(rawG0);
#ifdef FOVEA_DIRECT
  if(updateTick(g0))return;
#endif
  // A lost authenticated port must not continue forwarding a held chord
  // during the switch back to BLE. Manual standalone USB is explicitly selected.
  bool link=usb?bool(USB)&&(wired||radio.desk.current.policy==2):bool(radio.trusted && radio.keys);
  if(usb&&linked&&!link&&USB)route({},true);
  if(revision!=radio.revision || link!=linked){
    bool changed=link!=linked || (!usb && revision!=radio.revision);
    linked=link;revision=radio.revision;
    if(changed){
      if(ownsKeyboard())abortSession(ui("蓝牙键盘中断","BLE keyboard disconnected"));
      ignore|=held;sent={};keyboard={};if(linked)route({},true);drawNow=true;
    }
  }
  hasBridge=radio.ready();
  if(idlePower.reconnecting){
    bool ready=hasBridge&&(!profiles.current().active()||shortcuts());
    // A second press before the bridge is ready must not start recording
    // later in the middle of the hold. Keyboard navigation stays available.
    if(rawG0&&!ready){idlePower.consumeG0=true;idlePower.released=now;g0=false;}
    if((ready&&!idlePower.consumeG0)||held||page!=Home||now-idlePower.woke>=12000){
      idlePower.reconnecting=false;drawNow=true;
    }
  }
  ignore&=held;
  if(held!=previous)drawNow=true;
  if(now-lastCheck>=500){
    lastCheck=now;
    if(radio.opened && !radio.pairing())radio.pair(false);
    radio.advertise();
  }
  if(now-lastPower>=15000 && !audio.run){
    lastPower=now;battery=M5Cardputer.Power.getBatteryLevel();
    if(battery>=0 && battery<=100)radio.hid->setBatteryLevel(battery,radio.trusted);
  }
#ifdef FOVEA_AIR
  if(wirelessTick(g0)){
    previous=held;hadG0=g0;
    managePower(rawG0);publishStatus();paint();mirror.stop();delay(2);return;
  }
#endif
  act(held&~previous&~ignore,g0);
  previous=held;hadG0=g0;
  bool typing=page==Home || page==Notice;
  if(!typing || (ignore&keyMask(Fn)))ignore|=held;
  if(!ownsKeyboard()){
    Report next=keyboard.read(typing?held&~ignore:0,radio.desk.current.map);
    if(linked)route(next);
    if(keyboard.action)deviceAction(keyboard.action);
  }
  managePower(rawG0);publishStatus();
  paint();mirrorScreen();delay(2);
}
}

