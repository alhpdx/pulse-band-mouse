#pragma once
Button bootKey;
Draft printing{};
uint32_t modeStart=0, nextKey=0, controller=0;
unsigned typedCount=0, offsetInk=0, usbSeen=0,bleSeen=0,wifiSeen=0;
bool downInk=false;

bool inkClient(){
  return controller && controller==owner.load() && pulseLink.ready &&
    wifiSeen==wifiChanges.load() && millis()-clientSeen.load()<500;
}
#include "Nav.h"
Nav nav;
char channel='g'; // transport, distinct from Glassly target
bool linkValid(){
  if(pairing || !route.active)return false;
  if(route.target=='u' && (usbSeen!=usbChanges.load()||mounted()!=(channel=='u')))return false;
  return channel=='u'||(bleSeen==bleChanges.load() && radioReady(channel,channel=='v'));
}
bool keysReady(char t){return t=='u'?mounted():radioReady(t,true);}
bool rawStroke(char t,Stroke k){
  if(!keysReady(t))return false;
  uint8_t r[8]={k.shift,0,k.usage};
  if(t=='u')return endpoint.SendReport(HID_REPORT_ID_KEYBOARD,r,sizeof r);
  return radioSend(t,true,r,sizeof r);
}
// Failed releases stay attached to the ORIGINAL transport. Only neutral
// cleanup reports may run outside the active route, including on reconnect.
struct Cleanup {
  bool buttons=false,keys=false;
  uint32_t retry=0;
  void flush(char t){
    if(int32_t(millis()-retry)<0 && retry)return;
    if(keys)keys=!rawStroke(t,{});
    if(buttons){
      uint8_t zero[3]{};
      buttons=!(t=='u'?usbReport({},0):radioSend(t,false,zero,3));
    }
    retry=buttons||keys?millis()+40:0;
  }
} usbUp,bleUp,macUp,tvUp;
Cleanup& cleanup(){return channel=='u'?usbUp:channel=='a'?macUp:channel=='v'?tvUp:bleUp;}
bool keyboardReady(){return linkValid() && !cleanup().buttons && !cleanup().keys && keysReady(channel);}
bool sendStroke(Stroke k){return inkClient() && keyboardReady() && rawStroke(channel,k);}
void setMode(char m,MouseState& state){
  if(route.target!='g'){
    auto& up=cleanup();
    if(downInk)up.keys=true;
    if(state.held)up.buttons=true;
    up.flush(channel);
  }
  downInk=false;
  nav={};state={};smoothing={};travel={};wheel={};
  xQueueReset(controls);
  xQueueReset(reports);
  modeStart=millis();mode=m;
  publish({epoch.load(),mode,route.target});
}
void cancelInk(MouseState& state){
  epoch++;
  setMode(route.idle(),state);
  memset(&printing,0,sizeof printing);
  offsetInk=0;
  Draft discard{};
  while(xQueueReceive(drafts,&discard,0))memset(&discard,0,sizeof discard);
}
void chooseTarget(char target,MouseState& state){
  cancelInk(state); // neutralize the outgoing transport before changing target
  channel=target=='u'&&!mounted()?'a':target;
  route.choose(target);
  cancelInk(state);
  if(target=='v')return; // TV is not persisted
  saved=settings.putUChar("target",route.target)==1;
  if(!saved){route.choose('g');cancelInk(state);Serial.println("BM error=not_saved");}
}
void serviceLinks(MouseState& state){
  unsigned u=usbChanges.load(),b=bleChanges.load(),w=wifiChanges.load();
  char next=route.target=='u'&&!mounted()?'a':route.target;
  bool changed=channel!=next || (route.target=='u'&&u!=usbSeen) || (next!='u'&&b!=bleSeen);
  if(channel!=next){bool paused=mode=='p';cancelInk(state);channel=next;if(paused)setMode('p',state);}
  usbSeen=u;bleSeen=b;
  bool lost=wifiSeen!=w || !pulseLink.ready;wifiSeen=w;
  uint32_t current=owner.load();
  if(current && (lost || millis()-clientSeen.load()>=500)){
    owner.compare_exchange_strong(current,0);current=0;
  }
  bool edge=route.update(!pairing && (channel=='u'?mounted():radioReady('a',false)),radioReady(channel,channel=='v'),millis(),changed);
  bool mouseFault=bleMouseError.exchange(false),keyFault=bleKeyError.exchange(false);
  if(mouseFault)(connected=='a'?macUp:bleUp).buttons=true;
  if(keyFault)(connected=='a'?macUp:connected=='v'?tvUp:bleUp).keys=true;
  if(edge || current!=controller || (channel!='u' && (mouseFault||keyFault))){
    bool paused=mode=='p';
    controller=current;
    cancelInk(state);
    if(paused)setMode('p',state);
  }
  usbUp.flush('u');bleUp.flush('b');macUp.flush('a');tvUp.flush('v');
  static bool notified=false;
  if(!secure)notified=false;
  if(secure && !notified){
    notified=true;
    if(!keyboardBLE.getSubscribedCount())ble_svc_gatt_changed(1,0xffff);
  }
}
void tvPress(uint8_t k,MouseState& state){
  if(channel!='v'||mode!='m'||downInk||!keyboardReady()||!inkClient())return;
  downInk=true;nextKey=millis()+45;
  if(!sendStroke({0,k}))cancelInk(state);
}
void serviceInk(MouseState& state){
  const uint32_t now=millis();
  const auto action=bootKey.poll(digitalRead(0)==LOW,now);
  if(action==Button::Sleep){
    cancelInk(state);setMode('p',state);
    digitalWrite(LED_BUILTIN,HIGH);
    return;
  }
  if(pairing)return;
  if(channel=='v' && downInk && int32_t(now-nextKey)>=0){
    if(!sendStroke({}))cancelInk(state);else downInk=false;
  }
  if(action==Button::Double){
    chooseTarget(route.next(),state);
  }else if(action==Button::Scroll && route.target=='b' && tvPeer){
    chooseTarget('v',state);
  }else if(action==Button::Scroll && mode=='m' && channel=='u' && inkClient()){
    cancelInk(state);setMode('s',state);
  }else if(action==Button::Hold || action==Button::Scroll){
    bool pause=mode=='m';cancelInk(state);
    if(pause)setMode('p',state);
  }else if(action==Button::Tap){
    if(channel=='v' && mode=='m')tvPress(41,state);
    else if(mode=='m'){
      epoch++;
      setMode(inkClient() && keyboardReady()?'w':'x',state);
    }else if(mode=='w' && inkClient() && keyboardReady())setMode('c',state);
    else cancelInk(state);
  }
  // A physical action takes precedence. Never act on queued controls after
  // a rebind, transport fault, stale challenge, or a change of controller.
  InkCommand cmd{};
  if(action==Button::None && xQueueReceive(controls,&cmd,0) && !bootKey.raw && !bootKey.waiting &&
      cmd.permit.current(snapshot()) && cmd.client==controller && inkClient() &&
      linkValid() && millis()-cmd.time<200){
    if(channel=='v'){if(cmd.action==1)tvPress(41,state);}
    else if(mode=='m' && cmd.action==1 && !state.held){
      epoch++;
      setMode(keyboardReady()?'w':'x',state);
    }else if(mode=='w' && cmd.action==2 && keyboardReady())setMode('c',state);
    else if(mode=='w' && cmd.action==3)cancelInk(state);
  }
  uint32_t age=millis()-modeStart;
  if(mode=='x' && age>3000)cancelInk(state);
  if((mode=='w'||mode=='c'||mode=='t') && (!keyboardReady() || !inkClient() ||
      age>(mode=='w'?90000u:mode=='c'?2000u:9000u)))cancelInk(state);
  if(mode=='c' && xQueueReceive(drafts,&printing,0)){
    if(printing.epoch!=epoch.load() || !printing.valid())cancelInk(state);
    else {setMode('t',state);offsetInk=0;nextKey=now;}
  }
  if(mode=='t' && int32_t(now-nextKey)>=0){
    if(downInk){
      if(!sendStroke({})){cancelInk(state);return;}
      downInk=false;offsetInk++;typedCount++;
      if(offsetInk>=sizeof printing.text || !printing.text[offsetInk])cancelInk(state);
    }else{
      downInk=true;
      if(!sendStroke(asciiKey(printing.text[offsetInk]))){cancelInk(state);return;}
    }
    nextKey=now+(channel=='u'?12:32);
  }
  bool lit=mode=='w' || (mode=='p' && now%1200<140) || ((mode=='t'||mode=='x'||mode=='c')&&now%200<100)
       || (mode=='m' && route.target=='u' && now%2200<60) || (mode=='d' && now%600<120)
       || (mode=='s' && now%800<400);
  if(channel=='v' && mode=='m')lit=now%1800<540 && now%180<90;
  digitalWrite(LED_BUILTIN,lit?LOW:HIGH);
}
