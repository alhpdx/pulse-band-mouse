#include <atomic>
#include <cassert>
#include <initializer_list>
#include "MouseBridge/Ink.h"
#include "MouseBridge/Route.h"
#include "MouseBridge/Report.h"
#include "MouseBridge/UsbMotion.h"
#include "MouseBridge/Travel.h"

// Run the firmware control loop with deterministic clocks, queues and HID sinks.
static uint32_t clockMs=1;
uint32_t millis(){return clockMs;}
constexpr int LOW=0,HIGH=1,LED_BUILTIN=2,HID_REPORT_ID_KEYBOARD=1;
bool button=false,usb=false,secure=false,saved=false;
int digitalRead(int){return !button;}
void digitalWrite(int,int){}
void ble_svc_gatt_changed(int,int){}
struct {bool ready=true;} pulseLink;
struct {int count=1;int getConnectedCount(){return count;}}server;
struct Sink {
  int reports=0,subscriptions=1,last=-1;
  bool works=true;
  int getSubscribedCount(){return subscriptions;}
  bool notify(uint8_t* data,int n){reports++;last=data[n==8?2:0];return works;}
  bool SendReport(int,uint8_t* data,int n){return notify(data,n);}
} mouse,keyboardBLE,endpoint,wired;
bool mounted(){return usb;}
bool usbReport(Report r,int8_t){return usb && wired.notify(&r.buttons,3);}
struct {char value=0;int putUChar(const char*,char v){value=v;return 1;}}settings;
struct {void println(const char*){}}Serial;
std::atomic<uint32_t> owner{1},clientSeen{1},epoch{1},usbChanges{0},bleChanges{0},wifiChanges{0};
std::atomic<bool> bleMouseError{false},bleKeyError{false};
Route route;
char mode='g';
Wheel wheel;
UsbMotion smoothing;
Travel travel;
Permit published{};
void publish(Permit p){published=p;}
Draft pending{};
bool queued=false;
int reports=0,drafts=1,controls=9;
Permit snapshot(){return published;}
InkCommand command{};
bool armed=false;
bool xQueueReceive(int,InkCommand* dest,int){if(!armed)return false;armed=false;*dest=command;return true;}
void xQueueReset(int id){if(id==controls)armed=false;else reports=0;}
bool xQueueReceive(int,Draft* dest,int){if(!queued)return false;queued=false;*dest=pending;return true;}
char connected='b',pairing=0;
bool tvPeer=false;
bool radioReady(char t,bool key){return !pairing&&secure&&t==connected&&server.count==1&&(key?keyboardBLE:mouse).subscriptions==1;}
bool radioSend(char t,bool key,uint8_t* data,int n){return radioReady(t,key)&&(key?keyboardBLE:mouse).notify(data,n);}
#include "MouseBridge/InkControl.h"

int main(){
  Route r;
  for(char t:{'g','u','b','?'})for(bool cable:{false,true})for(bool phone:{false,true}){
    r.choose(t);r.update(cable,phone,UINT32_MAX-150);
    r.update(cable,phone,198);assert(!r.active);
    r.update(cable,phone,199);
    bool ready=(t=='u'&&cable)||(t=='b'&&phone);
    assert(r.active==ready && r.accepts('m')==ready);
    assert(r.accepts('s')==(t=='u'&&ready));
    for(char m:{'p','g','w','c','x','t','d'})assert(!r.accepts(m));
    r.update(cable,phone,999999);assert(r.active==ready);
    r.update(cable,phone,1000000,true);assert(!r.active);
  }
  Button b;
  auto press=[&](bool v,unsigned t){b.poll(v,t);return b.poll(v,t+35);};
  press(true,1);press(false,80);press(true,180);
  assert(b.poll(true,1020)==Button::Scroll);
  assert(press(false,1050)==Button::None);
  assert(wheel.move(23)==0 && wheel.move(1)==-1 && wheel.move(-127)==3);
  MouseState state;
  auto tick=[&](unsigned dt){clockMs+=dt;clientSeen=clockMs;serviceLinks(state);serviceInk(state);};
  auto tap=[&](){button=true;tick(1);tick(35);button=false;tick(35);tick(35);};
  auto cycle=[&](){tap();tap();tick(1);};
  usb=secure=true;tick(1);tap();tick(400);
  assert(mode=='g' && !published.pointer() && !mouse.reports && !wired.reports && !endpoint.reports && !keyboardBLE.reports);
  cycle();assert(mode=='d' && settings.value=='u');tick(350);assert(mode=='m' && published.pointer());
  auto old=published;
  state.held=1;smoothing.steps=4;reports=2;
  wired.works=false;cycle();assert(usbUp.buttons && !state.held && !smoothing.steps && !reports);
  wired.works=true;tick(350);assert(!usbUp.buttons && wired.last==0 && !mouse.reports);
  assert(!old.current(published) && mode=='m' && route.target=='b');
  tap();tick(350);assert(mode=='w');tap();tick(350);assert(mode=='c');
  queued=true;pending.epoch=epoch;pending.text[0]='Z';pending.text[1]='a';tick(1);
  assert(mode=='t' && downInk && keyboardBLE.last==29);
  secure=false;bleChanges++;tick(1);assert(mode=='d' && !printing.text[0] && bleUp.keys);
  cycle();assert(mode=='g');secure=true;tick(50);assert(keyboardBLE.last==0 && !endpoint.reports && !bleUp.keys);
  cycle();tick(350);tap();tick(350);tap();tick(350);assert(mode=='c');
  queued=true;tick(2);assert(mode=='m' && !endpoint.reports); // stale draft
  state.held=1;usb=false;tick(2);assert(mode=='d' && !state.held && usbUp.buttons);
  usb=true;tick(1);tick(350);assert(mode=='m' && !usbUp.buttons);
  state.held=1;clockMs+=501;serviceLinks(state);assert(!state.held && !inkClient() && !owner);
  owner=2;tick(1);assert(inkClient());
  chooseTarget('b',state);server.count=2;tick(1);tick(400);assert(!linkValid());
  server.count=1;mouse.subscriptions=0;tick(400);assert(!linkValid());
  mouse.subscriptions=1;tick(1);tick(400);assert(linkValid());
  state.held=1;bleMouseError=true;tick(1);assert(!state.held && mouse.last==0);
  auto gesture=[&](uint8_t action,unsigned delay=1){
    command={published,controller,clockMs,action};armed=true;tick(delay);
  };
  gesture(1,210);assert(mode=='m');
  gesture(1);assert(mode=='w');
  gesture(3);assert(mode=='m');
  gesture(1);assert(mode=='w');
  gesture(2);assert(mode=='c');
  pending.epoch=epoch;memset(pending.text,'z',64);queued=true;
  auto before=typedCount;
  for(int i=0;i<128;i++)tick(33);
  assert(mode=='m' && typedCount==before+64 && keyboardBLE.last==0);
  chooseTarget('g',state);gesture(1);assert(mode=='g');
  chooseTarget('b',state);tick(1);tick(400);
  setMode('p',state);secure=false;tick(1);secure=true;tick(1);tick(400);assert(mode=='p');
  // Exercise real control header with held mouse, pending text and both hosts.
  for(char host:{'u','b'}){
    bootKey={};button=false;chooseTarget(host,state);tick(1);tick(400);
    assert(mode=='m');
    button=true;tick(1);tick(31);state.held=1;downInk=true;
    printing.text[0]='A';armed=true;queued=true;reports=4;
    tick(769);assert(mode=='p' && !downInk && !state.held && !reports && !queued && !armed && !printing.text[0]);
    assert((host=='u'?wired:mouse).last==0 && (host=='u'?endpoint:keyboardBLE).last==0);
    tick(2199);assert(!bootKey.sleeping);tick(1);
    assert(bootKey.sleeping && !published.pointer() && mode=='p' && settings.value==host);
  }
  bootKey={};button=false;usb=false;connected='b';chooseTarget('u',state);tick(1);tick(400);assert(!linkValid());
  connected='a';bleChanges++;tick(1);tick(400);assert(linkValid()&&channel=='a');
  state.held=1;downInk=true;auto permit=published;usb=true;tick(1);assert(!linkValid()&&!downInk&&!state.held&&keyboardBLE.last==0&&mouse.last==0);
  tick(400);assert(channel=='u'&&linkValid()&&!permit.current(published));
  connected='v';tvPeer=true;chooseTarget('v',state);tick(1);tick(400);assert(linkValid()&&channel=='v');
  gesture(1);assert(mode=='m'&&keyboardBLE.last==41);tick(50);assert(!downInk&&!keyboardBLE.last);
  for(auto r:{Report{0,24,0,0},Report{0,-24,0,0},Report{0,0,24,0},Report{0,0,-24,0}}){
    tick(300);assert(nav.move(r,clockMs)==(r.x?(r.x>0?79:80):(r.y>0?81:82)));}
  assert(nav.move({1,0,0,0},clockMs)==40);assert(nav.move({1,0,0,0},clockMs)==0);
  tvPress(40,state);assert(downInk);cycle();assert(!downInk&&route.target=='g'&&!keyboardBLE.last);
  pairing='a';tick(1);tick(400);assert(!linkValid());
}
