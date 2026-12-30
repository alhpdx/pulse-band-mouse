#pragma once
#include <atomic>
// Lifetime counters. Only these atomics are touched outside loop(). No peer IDs.
struct Reconnect {
  std::atomic<unsigned> ups{0},downs{0},reason{0},encOK{0},encFail{0},encStatus{0},authOK{0},authFail{0},suspends{0},stops{0};
  void event(int i,int x){
    if(i==9)++ups;
    if(i==0){reason=unsigned(x);++downs;}
    if(i==1){encStatus=unsigned(x);if(x)++encFail;else ++encOK;}
    if(i==7){if(x)++authOK;else ++authFail;}
  }
  bool mountedBefore=false,wireless=false,adLive=false,seen=false;
  unsigned drops=0,rises=0,starts=0,elapsed=0,at=0,tries=0,advertised=0,allowed=0;
  unsigned mac=0,phone=0,tv=0,unknown=0,multi=0,preReject=0,otherReject=0;
  unsigned secureLinks=0,subscribed=0,keys=0,routed=0,seq=0,flags=0,securityStarts=0,timeouts=0;
  void mode(bool usb,bool selected,bool ready,unsigned now){
    if(usb!=mountedBefore){if(usb)++rises;else ++drops;mountedBefore=usb;}
    bool active=selected&&!usb;
    if(active!=wireless){
      if(active){++starts;at=now;seen=false;flags=0;adLive=false;}
      else elapsed+=now-at;
      wireless=active;
    }
    if(active && ready && !(flags&8)){flags|=8;++routed;}
  }
  void ad(bool eligible,bool on){
    if(!wireless)return;
    if(eligible)++allowed;
    if(on&&!adLive)++advertised;
    adLive=on;
  }
  void peer(char role,unsigned n,bool reject,bool encrypted){
    if(!wireless)return;
    adLive=false;
    unsigned gen=ups.load();
    if(!seen||gen!=seq){
      seen=true;seq=gen;flags=0;
      if(n>1)++multi;
      else if(role=='a')++mac;
      else if(role=='b')++phone;
      else if(role=='v')++tv;
      else ++unknown;
    }
    if(reject&&!(flags&16)){flags|=16;if(!encrypted)++preReject;else ++otherReject;}
  }
  void accepted(bool m,bool k){
    if(!wireless)return;
    if(!(flags&1)){flags|=1;++secureLinks;}
    if(m&&!(flags&2)){flags|=2;++subscribed;}
    if(k&&!(flags&4)){flags|=4;++keys;}
  }
  void dump(unsigned now){
    static const unsigned run=esp_random();
    Serial.printf("BM rc1 run=%u ms=%u mount=%u rise=%u drop=%u suspend=%u stop=%u windows=%u wirelessMs=%u eligiblePoll=%u tries=%u adv=%u\n",run,now,unsigned(mountedBefore),rises,drops,suspends.load(),stops.load(),starts,elapsed+(wireless?now-at:0),allowed,tries,advertised);
    Serial.printf("BM rc2 up=%u down=%u lastReason=%u encryptOK=%u encryptFail=%u lastEnc=%u authOK=%u authFail=%u\n",ups.load(),downs.load(),reason.load(),encOK.load(),encFail.load(),encStatus.load(),authOK.load(),authFail.load());
    Serial.printf("BM rc3 mac=%u phone=%u tv=%u unknown=%u multi=%u rejectBeforeEnc=%u rejectAfterEnc=%u securityStart=%u timeout=%u secure=%u mouse=%u keySub=%u active=%u\n",mac,phone,tv,unknown,multi,preReject,otherReject,securityStarts,timeouts,secureLinks,subscribed,keys,routed);
  }
};
static Reconnect recon;
