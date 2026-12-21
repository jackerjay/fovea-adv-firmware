// Exercise the real foreground state machine with deterministic button, radio,
// audio and display doubles. No Bluetooth permissions or microphone are needed.
#include <cassert>
#include <atomic>
#include <vector>
#include <string>
#include <mutex>
#include "Desk.hpp"
#ifdef FOVEA_TEST_AIR
#include "CardCopy.hpp"
#endif
#include "Codec.hpp"
#ifdef FOVEA_DIRECT
#include "Upgrade.hpp"
// Exercise the signed build's foreground loop, keeping all device I/O in memory.
namespace dot {
struct MockStore {
    int begins=0,aborts=0,commits=0,restarts=0;
    bool check(const uint8_t*){return true;}
    bool begin(uint32_t){++begins;return true;}
    bool write(const uint8_t*,size_t){return true;}
    bool finish(){return true;}
    bool read(uint32_t,uint32_t){return true;}
    bool commit(const uint8_t*){++commits;return true;}
    void abort(){++aborts;}
    void restart(){++restarts;}
};
Upgrade<MockStore> update;
int validated=0;
struct Rollback {};
bool needsBootCheck(){return true;}
uint8_t runningSlotFlags(){return 16;}
constexpr int ESP_OK=0;
int esp_ota_mark_app_valid_cancel_rollback(){++validated;return ESP_OK;}
void esp_ota_mark_app_invalid_rollback_and_reboot(){throw Rollback{};}
void esp_restart(){assert(false);}
}
#endif
static uint32_t clockMs=100;
uint32_t millis(){return clockMs;}
void delay(int){}
namespace fonts {int efontCN_16,Font0;}
namespace m5 {enum class board_t {board_M5CardputerADV};}
namespace lgfx {
struct LGFXBase {
    struct Fill {int x,y,w,h,color;};
    std::vector<Fill> fills,labels;
    int ink=0;
    bool capture=false;
    void fillRect(int x,int y,int w,int h,uint32_t c){
        if(capture)fills.push_back({x,y,w,h,int(c)});
    }
    void drawLine(int,int,int,int,uint32_t){}
    int advance=6,lastX=0,clipped=0;
    bool clip=false;
    std::string output;
    void setFont(int *f){advance=f==&fonts::Font0?6:8;}
    void setTextSize(int scale){advance*=scale;}
    void setTextColor(uint32_t c){ink=int(c);}
    int textWidth(const char *s){
        int width=0;
        for(;*s;++s)width+=*s>=0?advance:((*s&0xc0)==0xc0?16:0);
        return width;
    }
    void setClipRect(int x,int y,int w,int h){
        assert(!clip && x>=0 && x+w<=240 && y>=0 && y+h<=135);
        clip=true;++clipped;
    }
    void clearClipRect(){clip=false;}
    void drawString(const char *s,int x,int y){
        output+=s;lastX=x;
        if(capture && *s)labels.push_back({x,y,textWidth(s),16,ink});
    }
    int orientation=-1;
    void setRotation(int value){orientation=value;}
    // Same panel geometry and rotation offset as M5GFX on the ADV.
    int width()const{return (orientation+1)%2?240:135;}
    int height()const{return (orientation+1)%2?135:240;}
    int brightness=-1;
    void setBrightness(int level){brightness=level;}
};
}
struct M5Canvas:lgfx::LGFXBase {
    lgfx::LGFXBase *panel;
    M5Canvas(lgfx::LGFXBase *p):panel(p){}
    int pushes=0;
    void pushSprite(int,int){++pushes;}
    uint8_t pixels[dot::lcdPixels]{};
    bool allocated=false;
    void *getBuffer(){return allocated?pixels:nullptr;}
    void setColorDepth(int){}
    void *createSprite(int w,int h){
        assert(w==panel->width() && h==panel->height());
        return getBuffer();
    }
};
struct Board {
    struct Config {bool internal_spk,internal_mic;};
    Config config(){return {};}
    void begin(Config,bool){}
    void update(){}
    m5::board_t getBoard(){return m5::board_t::board_M5CardputerADV;}
    lgfx::LGFXBase Display;
    struct {bool state=false;bool isPressed(){return state;}} BtnA;
#ifdef FOVEA_CAPTURE_TEST
    ScriptedMic Mic;
#endif
    struct {void end(){}} Speaker;
    struct {int getBatteryLevel(){return 80;}} Power;
    struct Key {int x,y;};
    struct {std::vector<Key> list;auto keyList(){return list;}} Keyboard;
} M5Cardputer,M5;
struct {operator bool() const{return true;}void productName(const char*){}void begin(){}} USB;
struct KeyReport {uint8_t data[8];};
struct USBHIDKeyboard {
    void begin(){}
    std::vector<KeyReport> reports;
    void sendReport(KeyReport *key){reports.push_back(*key);}
};
namespace dot {
struct MatchView {bool bound=true,window=false,pending=false,verified=true;char host[10]="M-123456";};
struct Radio{
    Desk desk;
    std::mutex lock;using Guard=std::lock_guard<std::mutex>;
    bool useWire=false,confirmed=false,suspending=false;
    struct Port {
#ifdef FOVEA_TEST_AIR
        struct {
            bool transfer=false;
            bool busy()const{return false;}
            bool copying()const{return transfer;}
        } copies;
#endif
        void init(){}
#ifdef FOVEA_DIRECT
        uint8_t upgrade[199]{},reply[6]{};
        size_t upgradeSize=0;
        uint32_t session=1;
        bool online=true;
        void send(int kind,const uint8_t *p,size_t n){
            assert(kind==7&&n==6);memcpy(reply,p,n);
        }
#endif
    } wire;
#ifdef FOVEA_DIRECT
    bool server=true,kbd=true;
#endif
    bool poll(int,uint32_t){return confirmed;}
    void emit(bool,bool){}
    std::vector<int> views;
    Viewer viewer(uint32_t,int &space){space=244;return desk.viewer;}
    bool displayPacket(Viewer v,const uint8_t *p,size_t n){
        assert(n>lcdHeader && get32(p+2)==v.token);
        views.push_back(p[12]);return true;
    }
    std::atomic<int> mtu{247},pin{-1};
    bool trusted=true,keys=true,storageOK=true,online=false,opened=false;
    int conn=1;
    uint32_t ack=0,fail=0,revision=0;
    uint16_t lastSeq=0;
    const char *name="DOT-AABBCC";
    struct Battery {void setBatteryLevel(int,bool){}} battery,*hid=&battery;
    struct Prefs{
        uint32_t value=0;
        uint64_t modes=0;
        Config stored;
        size_t storedSize=0;
        size_t putBytes(const char *name,const void *data,size_t size){
            assert(!strcmp(name,"cfg4") && size==sizeof(stored));
            if(failSave)return 0;
            memcpy(&stored,data,size);modes=stored.profiles().pack();return storedSize=size;
        }
        size_t getBytesLength(const char*){return storedSize;}
        size_t getBytes(const char*,void *data,size_t size){
            assert(size==storedSize);memcpy(data,&stored,size);return size;
        }
        bool failSave=false;
        bool english=false;int writes=0;
        uint8_t wave=0,display=4;
        uint8_t getUChar(const char *k,uint8_t){
            if(!strcmp(k,"dispPower"))return display;
            assert(!strcmp(k,"voiceWave"));return wave;
        }
        size_t putUChar(const char *k,uint8_t v){
            if(failSave)return 0;
            if(!strcmp(k,"dispPower")){display=v;++writes;return 1;}
            assert(!strcmp(k,"voiceWave"));
            wave=v;++writes;return 1;
        }
        int16_t zone=unknownZone;
        int16_t getShort(const char *k,int16_t){assert(!strcmp(k,"clockZone"));return zone;}
        size_t putShort(const char *k,int16_t v){assert(!strcmp(k,"clockZone"));zone=v;return 2;}
        size_t putBool(const char *k,bool v){
            assert(!strcmp(k,"uiEnglish"));if(failSave)return 0;
            english=v;++writes;return 1;
        }
        bool getBool(const char *k,bool){assert(!strcmp(k,"uiEnglish"));return english;}
        size_t putULong64(const char*,uint64_t v){if(failSave)return 0;modes=v;return 8;}
        uint64_t getULong64(const char*,uint64_t){return modes;}
        int putUInt(const char*,uint32_t v){value=v;return 4;}
        uint32_t getUInt(const char*,uint32_t){return value;}
    }prefs;
    MatchView state;
    Report output;
    std::vector<Report> reports;
    bool keyReport(Report r){output=r;reports.push_back(r);return true;}
#ifdef FOVEA_CAPTURE_TEST
    bool send(const uint8_t *p,int n);
    bool signal(Kind kind,uint32_t id,uint16_t seq=0,uint16_t count=0){
        uint8_t data[header];packet(data,kind,id,seq,count);
        return send(data,header);
    }
#else
    bool signal(Kind,uint32_t,int=0,int=0){return online;}
#endif
    bool ready(){return online;}
    void init(){}
    void advertise(){}
    void pair(bool v){opened=v;}
    bool pairing(){return opened;}
    MatchView inspect(){return state;}
    bool startBinding(){state.window=true;return true;}
    bool confirmBinding(){state.window=false;return true;}
    void cancelBinding(){state.window=false;}
};
#ifndef FOVEA_CAPTURE_TEST
struct Capture {
    int level[30]{},samples=320;
    uint32_t started=0,sid=0;
    uint16_t next=0;
    bool run=false;
    void init(){}
    bool start(int n){started=clockMs;samples=n;sid++;run=true;next=0;return true;}
    // On real hardware Mic.end() waits for the capture task. The new finish
    // timestamp can be later than the current loop's initial millis() sample.
    void halt(){run=false;clockMs+=17;}
    void discard(){}
    bool pump(Radio&){next++;return true;}
};
#endif
}
#ifdef FOVEA_CAPTURE_TEST
#include <Capture.hpp>
#endif
#include "App.hpp"
using namespace dot;
void step(Mask down=0,bool g0=false,int ms=20){
    clockMs+=ms;
    M5Cardputer.Keyboard.list.clear();
    for(int i=0;i<56;i++)if(down&keyMask(i))M5Cardputer.Keyboard.list.push_back({i%14,i/14});
    M5Cardputer.BtnA.state=g0;tick();
}
#ifndef FOVEA_CAPTURE_TEST
static int taps(){
    int count=0;
    for(const auto &r:radio.reports)if(r.mod==5&&r.keys[0]==25)++count;
    return count;
}
static void waitTicks(bool down,int ticks){
    for(int n=0;n<ticks;n++)step(0,down,10);
}
static void acknowledge(){
    radio.ack=audio.sid;radio.lastSeq=audio.next-1;
}
static void typelessCase(){
    radio.prefs.value=MicKey{25,5,0}.pack(); // old firmware: left Ctrl+Opt+V
    radio.online=true;begin();step();radio.reports.clear();
    waitTicks(true,300);
    assert(audio.run && taps()==1 && radio.output==Report{}); // complete first tap
    step();assert(page==Finishing);waitTicks(false,46);
    assert(taps()==1); // no stop before matching playback receipt
    acknowledge();radio.lastSeq++;step();assert(taps()==1);
    acknowledge();waitTicks(false,25);
    assert(taps()==2 && page==Home && radio.output==Report{});
    assert(radio.reports.size()==8);
    for(int i:{0,4}){
        assert(radio.reports[i].mod==5 && !radio.reports[i].keys[0]);
        assert(radio.reports[i+1].mod==5 && radio.reports[i+1].keys[0]==25);
        assert(radio.reports[i+2]==radio.reports[i] && radio.reports[i+3]==Report{});
    }
    waitTicks(false,30);assert(taps()==2);

    // Quick release and immediate receipt cannot merge the two shortcuts.
    radio.reports.clear();waitTicks(true,3);step();acknowledge();waitTicks(false,20);
    assert(taps()==1 && page==Finishing && radio.output==Report{});
    waitTicks(false,40);assert(taps()==2 && page==Home && radio.output==Report{});
    // Cancel a partially sent combo. Never emit a late toggle or leak modifiers.
    radio.reports.clear();waitTicks(true,6);assert(taps()==1);
    step(keyMask(Grave),true);assert(!audio.run && radio.output==Report{});
    step(0,false,1700);assert(taps()==1 && page==Home);
    radio.reports.clear();waitTicks(true,40);step();step(0,false,1600);
    assert(page==Notice && taps()==1 && radio.output==Report{});
    acknowledge();step(0,false,1700);assert(taps()==1);
    radio.reports.clear();waitTicks(true,40);radio.online=false;step(0,true);
    radio.online=true;step(0,true,1800);step();
    assert(!audio.run && taps()==1 && radio.output==Report{});

    // Choose F19 for hold, switch back and ensure both settings survived.
    auto open=[](){step(keyMask(Fn)|keyMask(G));step();assert(page==Settings);};
    auto press=[](int key){step(keyMask(key));step();};
    open();press(Tab);press(D);press(D);press(Return);step(0,false,1700);
    auto restored=VoiceProfiles::load(radio.prefs.modes,0);
    assert(!restored.typeless && restored.hold.code==110 && restored.type.code==25);
    radio.reports.clear();waitTicks(true,90);assert(radio.output.keys[0]==110);
    step();assert(radio.output.keys[0]==110);acknowledge();step();
    assert(!taps() && radio.output==Report{});
    open();press(Tab);press(Grave);assert(!profiles.typeless);
    radio.prefs.failSave=true;open();press(Tab);press(Return);
    assert(!profiles.typeless);radio.prefs.failSave=false;step(0,false,1700);
    open();press(Tab);press(Return);step(0,false,1700);
    restored=VoiceProfiles::load(radio.prefs.modes,0);
    assert(restored.typeless && restored.hold.code==110 && restored.type.code==25);
    assert(!VoiceProfiles::load(UINT64_MAX,radio.prefs.value).current().active());
    assert(VoiceProfiles::load(0,MicKey{110,0,2}.pack()).hold.source==2);
    assert(!VoiceProfiles::load(0,0).current().active());
}
static void languageCase(){
    auto press=[](int k){step(keyMask(k));step();};
    auto openMenu=[](){step(keyMask(Fn));step(navigationChord);step();assert(page==Partners);step(keyMask(Left));step();assert(page==SystemMenu);};
    radio.prefs.value=MicKey{25,5,0}.pack();
    radio.online=true;begin();step();assert(!uiEnglish && profiles.typeless);
    const auto original=profiles.pack();
    step(keyMask(38));assert(radio.output.keys[0]==15);step();
    step(keyMask(Fn)|keyMask(38));step();assert(!uiEnglish && page==Home);
    openMenu();
    press(Return);assert(page==Settings);press(Grave);assert(page==SystemMenu);
    press(Down);press(Return);assert(page==LinkInfo);press(Grave);assert(page==SystemMenu);
    press(S);press(Return);assert(page==LanguageMenu);
    press(Down);assert(menu.draftEnglish && !uiEnglish);
    press(Grave);assert(page==SystemMenu && !radio.prefs.writes);
    press(Return);press(Return);assert(!uiEnglish && !radio.prefs.writes);
    press(Return);press(Up);press(Return);
    assert(page==SystemMenu && uiEnglish && radio.prefs.english && radio.prefs.writes==1);
    assert(radio.output==Report{});
    press(Grave);assert(page==Partners);press(Grave);assert(page==Home);
    uiEnglish=false;begin();step();
    assert(uiEnglish && profiles.pack()==original && radio.state.bound);
    auto &lcd=M5Cardputer.Display;
    for(int face=0;face<3;++face)for(int p=Home;p<=SystemMenu;++p){
        theme=face;switchPage(p);lcd.output.clear();paint();
        if(p==SystemMenu){
            assert(lcd.output.find("LanguageEnglish")!=std::string::npos);
            assert(lcd.output.find("Settings")!=std::string::npos);
        }else for(unsigned char ch:lcd.output)assert(ch<128);
        assert(!lcd.clip);
    }
    switchPage(Home);step();openMenu();press(Down);press(Down);press(Return);
    radio.prefs.failSave=true;press(Down);press(Return);
    assert(uiEnglish && radio.prefs.english && menu.saveFailed && page==LanguageMenu);
    radio.prefs.failSave=false;press(Return);
    assert(!uiEnglish && !radio.prefs.english && page==SystemMenu);
    press(Down);press(Return);assert(page==Home);
    step(0,true);step(navigationChord,true);assert(audio.run && page==Live && !uiEnglish);
    step();acknowledge();waitTicks(false,75);assert(page==Home && profiles.pack()==original);
    const char *msg="G0 TYPELESS  Ctrl+Shift+Opt+Cmd+Space  Fn+G";
    const int clips=lcd.clipped;
    auto scroll=[&](uint32_t ms,const char *text){
        now=ms;scrolling.begin();label(10,115,0,0,text);assert(!lcd.clip);return lcd.lastX;
    };
    assert(scroll(0,msg)==10 && lcd.clipped==clips+1);
    assert(scroll(1200,msg)==10 && scroll(2200,msg)==-14);
    assert(scroll(2300,"G0")==10 && lcd.clipped==clips+3);
    assert(scroll(2400,msg)==10);
    ScrollRows rows;
    auto offset=[&](uint32_t ms,const char *s="long"){
        rows.begin();return rows.offset(8,56,s,24,ms);
    };
    assert(offset(0)==0 && offset(1200)==0 && offset(1700)==12);
    assert(offset(2200)==24 && offset(3300)==24 && offset(3400)==0);
    assert(offset(5300,"next")==0 && offset(0xfffffff0,"wrap")==0);
    assert(offset(1684,"wrap")==12);
}
static void themeCase(){
    begin();step(0,false,1600);
    auto &lcd=screen();
    lcd.capture=true;
    desktop.push({1,1,"Shell"});
    auto at=[](const auto &draws,int x,int y){
        for(auto i=draws.rbegin();i!=draws.rend();++i)
            if(i->x<=x&&x<i->x+i->w&&i->y<=y&&y<i->y+i->h)return i->color;
        return -1;
    };
    for(int pet=0;pet<13;++pet)for(bool english:{false,true}){
        uiEnglish=english;
        theme=desktop.pet=pet;
        menu={};
        for(int view=Home;view<=NewsDetail;++view){
            lcd.fills.clear();lcd.labels.clear();
            switchPage(view);paint();
            assert(at(lcd.fills,0,0)==panelBar.bg && at(lcd.fills,0,134)==panelBar.bg);
            assert(at(lcd.fills,0,60)==companionThemes[pet].bg);
            if(view>=Partners || view==SystemMenu || view==LanguageMenu)
                assert(at(lcd.labels,8,116)==companionThemes[pet].accent);
            if(view==SystemMenu || view==LanguageMenu || view==Agents){
                const int y=view==SystemMenu?25:view==LanguageMenu?48:29;
                assert(at(lcd.fills,7,y)==companionThemes[pet].accent && at(lcd.labels,view==Agents?40:15,y)==selectedInk);
            }
            if(view==Layers)assert(at(lcd.labels,29,25)==selectedInk);
            if(view==KeyPick)assert(at(lcd.fills,30,68)==companionThemes[pet].accent);
        }
    }
}
static void powerCase(){
    using power::Stage;
    using power::Menu;
    auto press=[](int k){step(keyMask(k));step();};
    auto &p=menu.display;
    auto &lcd=M5Cardputer.Display;
    radio.prefs.value=MicKey{25,5,0}.pack();
    radio.prefs.display=255;
    canvas.allocated=true;radio.online=true;
    begin();step(0,false,1800);
    auto original=radio.desk.current;
    assert(p.saved.mode==power::Balanced && p.saved.timer==1);
    step(navigationChord);step();press(Left);press(Up);
    assert(menu.item==menu.displayItem());
    press(Return);press(Left);press(Up);
    assert(p.view==Menu::Display && p.row==3);
    press(Return);press(Down);press(Grave);
    assert(p.view==Menu::Display && p.row==3 && p.saved.timer==1);
    press(Return);press(Down);radio.prefs.failSave=true;press(Return);
    assert(p.error && p.saved.timer==1 && !radio.prefs.writes);
    radio.prefs.failSave=false;press(Return);
    assert(!p.error && p.view==Menu::Display && p.saved.timer==2);
    press(Up);press(Return);
    assert(p.view==Menu::Closed && p.saved.mode==power::AlwaysOn);
    step(0,false,7300000);
    assert(lcd.brightness==power::normal && !power::sleepRequests);
    press(Return);press(Down);assert(p.row==0);
    press(S);press(Return);
    assert(p.saved.mode==power::Saver && p.saved.timer==2 && radio.prefs.writes==3);
    press(Grave);press(Grave);assert(page==Home);
    assert(!memcmp(&original,&radio.desk.current,sizeof(original)));
    begin();assert(p.saved.mode==power::Saver && p.saved.timer==2);
    step(0,false,14999);assert(lcd.brightness==power::normal);
    step(0,false,1);assert(lcd.brightness==power::dimmed);
    step(0,false,45000);assert(!lcd.brightness);
    int frames=canvas.pushes;
    radio.desk.news=true;
    step(0,false,60000);assert(canvas.pushes==frames && !lcd.brightness);
    step(keyMask(A));assert(lcd.brightness==power::normal && radio.output.keys[0]==4);
    step();step(0,false,60000);assert(!lcd.brightness);
    radio.reports.clear();step(0,true);
    assert(lcd.brightness==power::normal && audio.run && page==Live);
    waitTicks(true,50);assert(taps()==1);
    step();acknowledge();waitTicks(false,75);
    assert(taps()==2 && !ownsKeyboard() && page==Home && !waveTail);
    p.saved={power::Balanced,3};
    step(0,false,7500000);assert(!lcd.brightness && !power::sleepRequests);
    power::Policy policy;
    assert(policy.after(29999)==Stage::Bright && policy.after(30000)==Stage::Dim);
    assert(policy.after(119999)==Stage::Dim && policy.after(120000)==Stage::Off);
    for(int i=0;i<3;++i){
        policy.timer=i;
        auto until=power::delays[i]*60000U;
        assert(policy.after(until-1)==Stage::Off && policy.after(until)==Stage::Sleep);
    }
    p.saved={};
    step(keyMask(A));step();
    power::mockArm=false;step(0,false,3600000);
    assert(!power::sleepRequests && !radio.suspending && lcd.brightness==power::normal);
    power::mockArm=true;step(0,false,1800);
    clockMs=0xffffff00;step(keyMask(A));step();
    step(0,false,3599999);
    assert(!power::sleepRequests && !lcd.brightness);
    radio.desk.since=clockMs;radio.desk.offset=3;
    step(0,false,1);assert(!power::sleepRequests);
    radio.desk.offset=0;
#ifdef FOVEA_TEST_AIR
    radio.wire.copies.transfer=true;step();assert(!power::sleepRequests);
    radio.wire.copies.transfer=false;
    air::shared.active=true;air::shared.stage=air::Stage::Download;
    step();assert(!power::sleepRequests);
    air::shared.active=false;
#endif
    step();assert(power::sleepRequests==1 && radio.suspending);
    puts("PASS display menu, isolated NVS, saver, backlight, first key, G0, clock wrap and sleep guards");
}
static void deadlineCase(){
    canvas.allocated=true;radio.online=true;
    begin();
    uint8_t open[]={4,12,0,0,0};
    for(int sec=1;sec<3600;++sec){
        radio.desk.command(open,sizeof(open),clockMs,false);
        radio.desk.news=sec%60==0;
        step(0,false,1000);
        assert(power::sleepRequests==0);
    }
    step(0,false,999);assert(!power::sleepRequests);
    step(0,false,1);
    assert(power::sleepRequests==1 && radio.suspending);
    puts("PASS 3600 second idle deadline with continuous viewer requests and agent updates");
}
static void wakeCase(){
    power::mockWake=true;
    radio.prefs.value=MicKey{25,5,0}.pack();
    M5Cardputer.BtnA.state=true;
    begin();step(0,true,600);assert(idlePower.reconnecting && !intro.visible);
    radio.online=true;waitTicks(true,60);
    assert(!audio.run && !taps() && idlePower.consumeG0);
    step();step(0,true);waitTicks(false,15);
    assert(!audio.run && !taps() && !idlePower.reconnecting && page==Home);
    waitTicks(true,50);assert(audio.run && taps()==1);
    step();acknowledge();waitTicks(false,75);assert(taps()==2 && page==Home);
    radio.online=false;begin();step(0,false,200);assert(idlePower.reconnecting);
    step(0,true);radio.online=true;waitTicks(true,20);
    assert(!audio.run && idlePower.consumeG0);
    waitTicks(false,20);assert(!idlePower.reconnecting);
    radio.online=false;begin();step(0,false,12000);
    assert(!hasBridge && !idlePower.reconnecting && page==Home && !audio.run);
    step(keyMask(A));assert(radio.output.keys[0]==4);
    puts("PASS G0 wake, debounce, late bridge, fresh press and offline fallback");
}
static void waveCase(){
    auto press=[](int k){step(keyMask(k));step();};
    canvas.allocated=true;radio.online=true;radio.prefs.wave=255;
    begin();step();assert(menu.wave==Flow);
    auto config=radio.desk.current;
    step(navigationChord);step();press(Left);
    for(int i=0;i<WaveItem;i++)press(Down);
    assert(page==SystemMenu && menu.item==WaveItem);
    press(Return);press(Up);press(Right);
    assert(menu.draftWave==ThinBars && menu.wave==Flow && page==SystemMenu);
    press(Grave);assert(menu.draftWave<0 && !radio.prefs.writes);
    press(Return);press(Return);assert(!radio.prefs.writes);
    press(Return);press(Down);radio.prefs.failSave=true;press(Return);
    assert(menu.saveFailed && menu.draftWave==Pulse && menu.wave==Flow);
    radio.prefs.failSave=false;press(Return);
    assert(menu.wave==Pulse && menu.draftWave<0 && radio.prefs.writes==1);
    assert(!memcmp(&config,&radio.desk.current,sizeof(config)));
    press(Grave);press(Grave);assert(page==Home);
    menu.wave=Flow;begin();step();assert(menu.wave==Pulse);
    // The simulated display reacts to a quiet start, live input, and an
    // immediate playback receipt without blocking ordinary keyboard input.
    profiles.typeless=false;profiles.hold={110,0,0};
    step(0,true);assert(page==Live && !meter.level);
    audio.level[29]=42;step(0,true,55);assert(meter.level>80);
    step();assert(page==Finishing && !audio.run && meter.level>80);
    acknowledge();step();assert(page==Home && waveTail && !ownsKeyboard());
    step(keyMask(A));assert(!waveTail && radio.output.keys[0]==4);step();
    step(0,true);assert(page==Live && !meter.level);step(0,true,60);
    step();acknowledge();step();assert(waveTail);
    step(0,false,wave::tailMs);assert(!waveTail && page==Home);
    step(0,true);step(keyMask(Grave),true);
    assert(page==Notice && !waveTail && !ownsKeyboard());
    puts("PASS waveform selection, persistence, live meter, receipt, immediate typing and cancel");
}
static void layerCase(){
    const auto fn=keyMask(Fn),q=keyMask(15);
    const auto press=[](int k){step(keyMask(k));step();};
    auto &cfg=radio.prefs.stored;
    cfg.rev=17;
    cfg.map.values[1][15]=0x2f1;
    for(int k:{G,I,P,T,U,Return,Space})cfg.map.values[2][k]=0x819;
    cfg.map.values[2][17]=0x3f1;cfg.map.values[3][5]=0x806;
    cfg.map.values[0][15]=0x0b16; // Mac custom Ctrl+Shift+Cmd+S
    cfg.hold=MicKey{110,0,2}.pack();
    assert(cfg.valid());
    radio.prefs.storedSize=sizeof(cfg);radio.online=true;
    begin();step();
    for(int key:{G,I,P,T,U,Return,Space}){
        step(fn);step(fn|q);assert(radio.desk.state[6]==2);
        step(fn|q|keyMask(key));
        assert(page==Home&&radio.output.mod==8&&radio.output.keys[0]==25);
        assert(!audio.run&&radio.desk.current.rev==17);
        step(fn);assert(radio.desk.state[6]==1&&radio.output==Report{});
        step();assert(!radio.desk.state[6]);
    }
    step(fn|q|keyMask(T));assert(radio.output.keys[0]==25&&page==Home&&theme==12);
    step();
    step(fn|q|keyMask(17)|keyMask(5));
    assert(radio.desk.state[6]==3&&radio.output.mod==8&&radio.output.keys[0]==6);
    step();assert(radio.output==Report{});
    step(navigationChord);step();press(Right);press(Right);press(Return);
    assert(page==KeyPick&&desktop.layer==0);
    press(15);press(Return);
    assert(page==KeyEdit&&desktop.choice==presetCount);
    assert(M5Cardputer.Display.output.find("Ctrl+Shift+Cmd+S")!=std::string::npos);
    press(Return);assert(page==KeyPick&&cfg.rev==17&&cfg.map.values[0][15]==0x0b16);
    press(Return);press(Down);assert(desktop.choice==0);
    press(Up);assert(desktop.choice==presetCount);
    press(Down);press(Down);press(Return);
    assert(page==KeyPick&&cfg.rev==18&&cfg.map.values[0][15]==0x806);
    press(Return);press(Return);assert(page==KeyPick&&cfg.rev==18);
    press(Grave);press(Grave);press(Grave);assert(page==Home);
    step(fn|keyMask(G));assert(page==Settings&&radio.output==Report{});
    step();press(Grave);assert(page==Home);
    puts("PASS F09 Fn and nested MO, reserved system chords, active layer, preserve custom binding and no-op save");
}
static void desktopCase(){
    auto press=[](int k){step(keyMask(k));step();};
    radio.prefs.value=MicKey{25,5,0}.pack();
    radio.online=true;begin();step();
    assert(page==Home && !usb && theme==12 && profiles.typeless);
    step(keyMask(Left));assert(radio.output.keys[0]==54 && page==Home);step();
    step(keyMask(Fn)|keyMask(Up));assert(radio.output.keys[0]==82 && page==Home);step();
    step(navigationChord);step();assert(page==Partners);
    step(navigationChord);step();assert(page==Home && radio.output==Report{});
    step(navigationChord);step();assert(page==Partners);
    assert(M5Cardputer.Display.output.find("< 伙伴桌面 >")!=std::string::npos);
    press(Down);assert(theme==0 && desktop.pet==0 && radio.desk.current.pet==12);
    press(Up);press(W);press(S);press(Down);
    assert(page==Partners && theme==0 && radio.output==Report{});
    step(0,false,540);
    assert(page==Partners && radio.desk.current.pet==0 && radio.desk.current.rev==2);
    press(Left);assert(page==SystemMenu);press(Right);assert(page==Partners && desktop.pet==0);
    press(D);assert(page==Agents);press(D);assert(page==Layers);
    press(S);press(Return);assert(page==KeyPick && desktop.layer==1);
    press(15);press(Return);assert(page==KeyEdit);press(S);press(Return);
    assert(page==KeyPick && radio.desk.current.rev==3 && radio.output==Report{});
    char buf[80];
    assert(!strcmp(bindingTitle(radio.desk.current,1,15,buf,sizeof(buf)),"Cmd+C"));
    assert(!strcmp(bindingTitle(radio.desk.current,0,44,buf,sizeof(buf)),"Cmd"));
    assert(!strcmp(keyLegend(44),"Alt"));
    assert(!strcmp(bindingTitle(radio.desk.current,1,Space,buf,sizeof(buf)),"无动作"));
    press(Grave);press(Grave);assert(page==Partners);press(Grave);assert(page==Home);
    step(keyMask(Fn)|keyMask(15));assert(radio.output.mod==8 && radio.output.keys[0]==6);
    assert(radio.desk.state[6]==1);step();
    step(navigationChord);step();press(D);
    radio.desk.pending={1,2,"Edit"};radio.desk.news=true;step();press(Return);
    assert(page==NewsDetail && !strcmp(desktop.latest().text,"Edit"));
    desktop.push({1,1,"Read"},0x5678);
    desktop.push({1,2,"Shell"},0x1234);
    press(Grave);assert(page==Agents);
    press(Return);assert(page==NewsDetail&&!desktop.log);
    press(Down);press(Return);assert(page==NewsDetail&&desktop.log);
    int focused=desktop.slot;
    desktop.push({1,1,"Edit"},0x7654);
    assert(desktop.slot==focused);
    press(Return);assert(page==NewsDetail&&desktop.log); // never send a permission answer
    press(Grave);assert(!desktop.log&&page==NewsDetail);
    press(Grave);assert(page==Agents);
    press(Return);assert(page==NewsDetail);
    waitTicks(true,50);assert(page==Live);step();acknowledge();waitTicks(false,24);
    assert(page==NewsDetail);press(Grave);press(Grave);assert(page==Partners);press(Grave);assert(page==Home);
    step(keyMask(A));radio.confirmed=true;step(keyMask(A));
    assert(!usb && radio.desk.routes[14]==1 && radio.output.keys[0]==4);
    step();step();assert(usb && radio.useWire && radio.desk.routes[10]==3);
    waitTicks(true,30);assert(audio.run);radio.confirmed=false;
    step(0,true);assert(!audio.run && page==Notice);
    step(0,false,1700);assert(!usb && !radio.useWire && page==Home);
    step(0,true);radio.confirmed=true;step(0,true);assert(!usb&&!radio.useWire);
    waitTicks(true,50);step();acknowledge();waitTicks(false,35);assert(page==Home&&usb);
}
static void mirrorCase(){
    canvas.allocated=true;radio.online=true;
    begin();step();
    assert(buffered && (radio.desk.state[11]&1) && radio.views.empty());
    uint8_t open[]={4,12,0,0,0};
    radio.desk.command(open,sizeof(open),clockMs,false);
    step();assert(radio.views.size()==1 && radio.views.back()==Home);
    step(navigationChord);step();step(0,false,160);
    assert(radio.views.back()==Partners);
    auto sent=radio.views.size();
    step(0,true);assert(page==Live);
    waitTicks(true,22);step();assert(page==Finishing && sent==radio.views.size());
    acknowledge();waitTicks(false,22);
    assert(page==Partners && waveTail && radio.views.size()==sent && !mirror.encoded);
    waitTicks(false,12);assert(!waveTail && radio.views.size()>sent && radio.views.back()==Partners);
    sent=radio.views.size();
    radio.startBinding();switchPage(Bind);step();assert(page==Bind && radio.views.size()==sent && !mirror.encoded);
    radio.opened=true;switchPage(Pair);step();assert(page==Pair && radio.views.size()==sent);
    switchPage(Home);step(0,false,3000);assert(!mirror.encoded && radio.views.size()==sent);
}
#ifdef FOVEA_DIRECT
static void upgradeCase(bool fail){
    canvas.allocated=!fail;
    radio.online=radio.confirmed=true;
    begin();step();
    assert(bootCheck&&!validated);
    try {
        step(0,false,450);
        assert(!fail);
    } catch(const Rollback&){
        assert(fail&&!validated);
        return;
    }
    assert(validated==1&&!bootCheck&&(radio.desk.state[11]&28)==20);
    auto &w=radio.wire;
    using U=Upgrade<MockStore>;
    auto ask=[&](){
        w.upgradeSize=129;w.upgrade[0]=1;
        memcpy(w.upgrade+1,"FADV8M01",8);
        put32(w.upgrade+9,firmwareBuild+1);put32(w.upgrade+13,384);
        step();
    };
    switchPage(Partners);ask();
    assert(w.reply[1]==5&&!update.active());
    switchPage(Home);step(0,false,120000);
    assert(!M5Cardputer.Display.brightness);
    ask();
    assert(update.state==U::Ask && M5Cardputer.Display.brightness==power::normal);
    step(0,true,500);
    assert(update.state==U::Error&&!update.store.begins&&!audio.run);
    step(0,false,2000);step();
    auto verify=[&](){
        ask();
        assert(update.state==U::Ask);
        step(keyMask(Return),false,400);
        assert(update.state==U::Writing&&sent==Report{});
        for(int i:{0,192}){
            w.upgradeSize=197;w.upgrade[0]=3;put32(w.upgrade+1,i);step();
        }
        w.upgradeSize=1;w.upgrade[0]=4;step();step();
        assert(update.state==U::Checking&&update.offset==384&&!update.store.commits);
    };
    verify();
    // A stale commit must not survive CDC reauthentication, even if
    // the replacement connection is already online on the next tick.
    ++w.session;w.upgradeSize=1;w.upgrade[0]=5;step();
    assert(update.state==U::Error&&!update.store.commits);
    step(0,false,2000);step();
    verify();
    w.upgradeSize=1;w.upgrade[0]=5;step();
    assert(update.state==U::Reboot&&update.store.commits==1&&!update.store.restarts);
    step(0,false,800);assert(update.store.restarts==1);
}
#endif
#ifdef FOVEA_TEST_AIR
static void airCase(){
    auto press=[](int key){step(keyMask(key));step();};
    canvas.allocated=true;radio.online=true;
    begin();step();
    auto &lcd=screen();auto &s=air::shared.settings;
    step(0,false,60000);assert(!air::launches);
    step(navigationChord);step();press(Left);press(Up);press(Up);
    assert(page==SystemMenu&&menu.item==ItemCount);
    press(Return);assert(page==air::pageID);
    uint8_t open[]={4,12,0,0,0};
    radio.desk.command(open,sizeof(open),clockMs,false);
    const auto views=radio.views.size(),reports=radio.reports.size();
    press(Return);press(Down);press(Return);assert(air::panel.error&&s.mode==air::Mode::Off);
    press(Grave);press(Down);press(Return);press(A);press(S);press(D);press(Return);
    assert(!strcmp(s.ssid,"asd")&&s.mode==air::Mode::Off);
    press(Down);press(Return);lcd.output.clear();
    for(int n=0;n<8;n++)press(1);
    assert(lcd.output.find("11111111")==std::string::npos);
    assert(lcd.output.find("********")!=std::string::npos);
    assert(radio.views.size()==views&&radio.reports.size()==reports&&!mirror.encoded);
    assert((radio.desk.state[11]&32)!=0);
    press(Return);assert(!strcmp(s.pass,"11111111"));
    for(auto ch:air::panel.draft)assert(!ch);
    press(Down);press(Return);
    assert(!strcmp(air::panel.draft,air::githubOrigin)&&air::source(air::githubOrigin));
    press(Return);assert(!strcmp(s.origin,air::githubOrigin)&&s.mode==air::Mode::Off);
    press(Return);press(A);press(S);press(Down);press(A);press(Return);
    assert(!strcmp(s.origin,"as.a")&&s.complete());
    assert(!air::source("../bad")&&!air::source("abc//v1")&&!air::source("foo.net/a?b")&&
           !air::source("http://example.com")&&!air::source("a@host")&&air::source("abc.test/releases"));
    assert(air::character(keyMask(1),keyMask(1)|keyMask(Shift))=='!');
    press(Up);press(Up);press(Up);press(Return);press(Down);press(Return);
    assert(s.mode==air::Mode::Ask);
    press(Grave);step(navigationChord);step();assert(page==Home);
    assert(!(radio.desk.state[11]&32));
    step(0,false,29000);assert(!air::launches);
    step(0,false,1100);assert(air::launches==1);
    auto &job=air::shared;
    job.stage=air::Stage::Download;step(keyMask(A));
    assert(job.cancel&&radio.output.keys[0]==4);
    job.active=false;job.stage=air::Stage::Idle;step();
    step(0,false,30000);assert(air::launches==1);
    step(0,false,21600000);assert(air::launches==2);
    job.stage=air::Stage::Ask;step(0,false,150);
    assert(air::promptVisible && !power::sleepRequests && M5Cardputer.Display.brightness==power::normal);
    step(keyMask(Return));assert(job.cancel&&!job.approve);
    job.active=false;step();
    air::start(clockMs,true,true);
    job.stage=air::Stage::Ask;step(0,false,150);step(0,false,550);
    step(keyMask(Return));assert(job.approve&&!job.cancel);
    step();job.active=false;step();
    air::start(clockMs,true,true);
    job.stage=air::Stage::Check;step(0,true);
    assert(job.cancel&&audio.run);
    printf("PASS Wi-Fi menu, gated start, no HID/password/mirror leak, timer, typing and G0 preemption\n");
}
#endif
int main(int argc,char** argv){
    if(argc>1&&!strcmp(argv[1],"power")){powerCase();return 0;}
    if(argc>1&&!strcmp(argv[1],"deadline")){deadlineCase();return 0;}
    if(argc>1&&!strcmp(argv[1],"wake")){wakeCase();return 0;}
#ifdef FOVEA_TEST_AIR
    if(argc>1&&!strcmp(argv[1],"air")){airCase();return 0;}
#endif
#ifdef FOVEA_DIRECT
    if(argc>1&&!strcmp(argv[1],"upgrade")){upgradeCase(false);return 0;}
    if(argc>1&&!strcmp(argv[1],"rollback")){upgradeCase(true);return 0;}
#endif
    if(argc>1 && !strcmp(argv[1],"clock")){
        canvas.allocated=true;radio.online=true;
        begin();step(0,false,2000);
        auto &lcd=screen();
        assert(!(radio.desk.state[11]&128)&&lcd.output.find("--:--")!=std::string::npos);
        uint8_t timePacket[7]={5};
        put32(timePacket+1,1704067200);put16(timePacket+5,480);
        radio.desk.command(timePacket,7,clockMs,true);
        step(keyMask(A));assert(radio.desk.clock.pending);
        step(); // release report, then the first idle tick
        lcd.output.clear();step();
        assert((radio.desk.state[11]&128)&&lcd.output.find("08:00")!=std::string::npos);
        assert(radio.prefs.zone==480&&radio.desk.current.rev==1&&radio.views.empty());
        radio.online=false;radio.desk.reset();systemRTC.utc+=60;
        lcd.output.clear();step(0,false,60000);
        assert((radio.desk.state[11]&128)&&lcd.output.find("08:01")!=std::string::npos);
        puts("PASS panel --:-- to 08:00, typing deferral, disconnected 08:01 and clock flag");
        return 0;
    }
    if(argc>1 && !strcmp(argv[1],"intro")){
        begin();step();
        assert(intro.visible&&page==Home);
        step(0,false,1600);assert(!intro.visible&&page==Home);
        intro.begin(clockMs);radio.online=true;step(0,true);
        assert(!intro.visible&&audio.run&&page==Live);
        return 0;
    }
    if(argc>1 && !strcmp(argv[1],"wave")){waveCase();return 0;}
    if(argc>1 && !strcmp(argv[1],"mirror")){mirrorCase();return 0;}
    if(argc>1 && !strcmp(argv[1],"layers")){layerCase();return 0;}
    if(argc>1 && !strcmp(argv[1],"desk")){desktopCase();return 0;}
    if(argc>1 && !strcmp(argv[1],"theme")){themeCase();return 0;}
    if(argc>1 && !strcmp(argv[1],"language")){languageCase();return 0;}
    if(argc>1){typelessCase();return 0;}
    begin();step();
    assert(M5Cardputer.Display.orientation==0);
    step(keyMask(A));assert(!intro.visible&&radio.output.keys[0]==4);
    step();step(0,true);assert(!audio.run && page==Notice);step(0,false,1700);
    step(keyMask(Fn)|keyMask(P));assert(page==Bind);
    step();radio.state.pending=true;
    step(keyMask(Return));assert(page==Bind); // can't approve before the identifier is drawn
    step(0,false,140);step(keyMask(Return));assert(page==Notice);
    step(0,false,1700);radio.online=true;
    step(keyMask(Fn)|keyMask(G));step();assert(page==Settings);
    step(keyMask(D));step();step(keyMask(D));step();step(keyMask(Return));
    step(0,false,1700);assert(VoiceProfiles::load(radio.prefs.modes,0).hold.code==110);
    step(0,true);assert(audio.run&&holdingHotkey&&radio.output.keys[0]==110);
    step(keyMask(W),true);assert(radio.output.keys[0]==110&&!radio.output.keys[1]);
    step();assert(page==Finishing&&holdingHotkey);
    radio.ack=audio.sid;radio.lastSeq=audio.next-1;
    step();assert(page==Home&&!holdingHotkey&&radio.output==Report{});
    step(0,true);step();step(0,false,1600);
    assert(page==Notice && radio.output==Report{}); // timed out
    step(0,false,1700);step(0,true);radio.online=false;step(0,true);
    assert(!audio.run&&!holdingHotkey&&radio.output==Report{});
    radio.online=true;step(0,true,1700);assert(!audio.run); // no restart on reconnect
    step();auto &mic=profiles.current();mic.source=1;
    step(0,true);assert(!audio.run);step();
    step(voiceChord);assert(audio.run);
    step(voiceChord|keyMask(Grave));assert(!audio.run&&!holdingHotkey);
    step(0,false,1700);step(keyMask(Fn)|keyMask(U));step(0,false,1700);
    step(voiceChord);assert(usb&&!audio.run);
    step(0,false,1700);mic={};step(0,true);assert(audio.run&&!holdingHotkey);
}
#endif

