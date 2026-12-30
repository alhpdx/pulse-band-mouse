#include "Reconnect.h"
#pragma once
// First reason only, for the first link after an approved pairing command.
// RAM only; never store peer IDs, connection handles, keys, or passkey values.
// Main-loop only, latest approved window. Do not record any input or handle.
// Separate from first-link trace: injection can return after disconnect.
static int ioStage=0, ioResult=0;
static std::atomic<int> pulseFields[11];
static std::atomic<bool> pulseWatch{false};
extern "C" void pulseTrace(int i,int x){
  recon.event(i,x);
  if(!pulseWatch.load() || i<0 || i>=11)return;
  int empty=-1;pulseFields[i].compare_exchange_strong(empty,x);
  if(i==0)pulseWatch=false;
}
static void pulseReset(){ioStage=0;ioResult=0;pulseWatch=false;for(auto &f:pulseFields)f=-1;pulseWatch=true;}
static void pulseReport(){
  Serial.printf("BM trace drop=%d enc=%d smp=%d action=%d repeat=%d local=%d start=%d auth=%d close=%d up=%d down=%d\n",
  pulseFields[0].load(),pulseFields[1].load(),pulseFields[2].load(),pulseFields[3].load(),pulseFields[4].load(),pulseFields[5].load(),pulseFields[6].load(),pulseFields[7].load(),pulseFields[8].load(),pulseFields[9].load(),pulseFields[10].load());
  Serial.printf("BM io stage=%d rc=%d\n",ioStage,ioResult);
}
// Load host options before ble_sm.h selects its declaration or stub.
#include <host/ble_hs.h>
#include <host/ble_gap.h>
#include <host/ble_sm.h>
#if !NIMBLE_BLE_SM || defined(ble_sm_inject_io)
#error Pulse requires the real NimBLE security manager input API
#endif
static_assert(BLE_SM_IOACT_INPUT == 2 && BLE_HS_ENOTSUP == 8, "Unexpected NimBLE API");
// Only the main loop can bind a role. The stack callbacks never modify NVS.
BTAddress enrolled,macPeer,tvPeer;
char pairing=0,connected=0;
uint16_t liveHandle=0xffff;
uint32_t pairStarted=0,connectedAt=0;
std::atomic<int> pinRequest{-1},pinSent{-1};
std::atomic<bool> pinAllowed{false};
extern "C" void pulsePinRequest(uint16_t h){
  if(pinAllowed && pinSent<0)pinRequest=h;
  else {pulseTrace(5,1);ble_gap_terminate(h,0x13);}
}
bool sameID(const BTAddress& a,const BTAddress& b){
  return bool(a)&&bool(b)&&((a.type()&1)==(b.type()&1))&&!memcmp(a.data(),b.data(),6);
}
BTAddress readID(const char *name){
  uint8_t id[7];
  if(settings.getBytesLength(name)!=7 || settings.getBytes(name,id,7)!=7 || id[6]>1)return {};
  return BTAddress(id,BTAddress::Type(id[6]));
}
bool saveID(const char *name,const BTAddress& a){
  uint8_t id[7];memcpy(id,a.data(),6);id[6]=a.type()&1;
  return bool(a)&&settings.putBytes(name,id,7)==7 && sameID(a,readID(name));
}
char roleOf(const BTAddress& id){
  return sameID(id,enrolled)?'b':sameID(id,macPeer)?'a':sameID(id,tvPeer)?'v':0;
}
bool hasBond(const BTAddress& id){
  for(auto b:BLE.getSecurity().getBondedDevices())if(sameID(id,b))return true;
  return false;
}
void setupRadio(){
  auto sec=BLE.getSecurity();
  sec.setIOCapability(BLEIOCapability::KeyboardOnly);
  sec.setAuthenticationMode(true,true,true);
  auto bonds=sec.getBondedDevices();
  if(!settings.isKey("phoneID") && !settings.isKey("macID") && !settings.isKey("tvID") && bonds.size()==1)
    saveID("phoneID",bonds.front());
  enrolled=readID("phoneID");macPeer=readID("macID");tvPeer=readID("tvID");
  if(!hasBond(enrolled)||sameID(enrolled,macPeer)||sameID(enrolled,tvPeer)||sameID(macPeer,tvPeer))enrolled=BTAddress();
  server=BLE.createServer();server.advertiseOnDisconnect(false);
  server.onConnect([](BLEServer,const BLEConnInfo&){secure=false;bleChanges++;});
  server.onDisconnect([](BLEServer,const BLEConnInfo&,uint8_t){
    secure=false;pinRequest=-1;pinSent=-1;bleChanges++;
  });
  sec.onAuthenticationComplete([](const BLEConnInfo& c,bool ok){
    secure=false;bleChanges++;
    pulseTrace(7,int(ok));if(!ok){pulseTrace(5,2);ble_gap_terminate(c.getHandle(),0x13);}
  });
}
void endPair(){pairing=0;pinAllowed=false;pinSent=-1;pinRequest=-1;}
bool beginPair(char role){
  auto bonds=BLE.getSecurity().getBondedDevices();
  if(!enrolled || pairing || !hasBond(enrolled) || (role=='a'?bool(macPeer):bool(tvPeer)) ||
     bonds.size()>=CONFIG_BT_NIMBLE_MAX_BONDS || settings.isKey(role=='a'?"macID":"tvID"))return false;
  for(auto b:bonds)if(!roleOf(b))return false;
  pulseReset();pairing=role;pairStarted=millis();pinAllowed=true;return true;
}
void acceptPin(String& line){
  ioStage=1;int h=pinRequest.exchange(-1);
  if(!pairing || h<0 || h!=liveHandle || line.length()!=10 || pinSent>=0 || server.getConnectedCount()!=1)return;
  ble_sm_io io{};io.action=BLE_SM_IOACT_INPUT;
  for(int i=4;i<10;i++){
    if(line[i]<'0'||line[i]>'9')return;
    io.passkey=io.passkey*10+line[i]-'0';line.setCharAt(i,' ');
  }
  pinSent=h;pinAllowed=false;
  ioResult=ble_sm_inject_io(h,&io);ioStage=ioResult?3:2;
  if(ioResult!=0){pulseTrace(5,8);endPair();Serial.println("BM pairing=failed");}
  io.passkey=0;
}
bool radioReady(char role,bool key){
  return !pairing && role && connected==role && secure && server.getConnectedCount()==1 &&
    (key?keyboardBLE:mouse).isSubscribed(liveHandle);
}
bool radioSend(char role,bool key,uint8_t* data,int n){
  if(!radioReady(role,key))return false;
  auto c=server.getConnInfo(liveHandle);
  return c && c.isEncrypted() && c.isAuthenticated() && c.isBonded() && roleOf(c.getIdAddress())==role && secure &&
    bool((key?keyboardBLE:mouse).notify(liveHandle,data,n));
}
void serviceRadio(char want){
  static uint32_t tick=0,advAt=0;static unsigned seen=0;
  uint32_t now=millis();unsigned seq=bleChanges.load();
  if(now-tick<30 && seq==seen)return;
  tick=now;seen=seq;
  if(pairing && (now-pairStarted>90000 || !Serial)){pulseTrace(8,!Serial?1:2);endPair();Serial.println("BM pairing=closed");}
  auto peers=server.getConnections();
  if(peers.empty()){
    secure=false;connected=0;liveHandle=0xffff;
    if(pairing && !pinAllowed){ioStage=4;endPair();Serial.println("BM pairing=failed");}
    bool advertise=enrolled && (pairing || want=='b'||(want=='a'&&macPeer)||(want=='v'&&tvPeer));
    auto adv=BLE.getAdvertising();
    if(want=='a')recon.ad(advertise,adv.isAdvertising());
    if(advertise && !adv.isAdvertising() && now-advAt>200){advAt=now;if(recon.wireless)++recon.tries;adv.start();}
    if(!advertise && adv.isAdvertising())adv.stop();
    return;
  }
  auto c=peers.front();auto id=c.getIdAddress();char role=roleOf(id);auto h=c.getHandle();
  if(recon.wireless)recon.peer(role,peers.size(),!enrolled||peers.size()!=1||!role||role!=want,c.isEncrypted());
  if(!enrolled || peers.size()!=1 || (pairing?bool(role):(!role||role!=want))){
    secure=false;connected=0;liveHandle=0xffff;pulseTrace(5,!enrolled?3:peers.size()!=1?4:pairing?5:6);ble_gap_terminate(h,0x13);return;
  }
  if(h!=liveHandle){
    liveHandle=h;connectedAt=now;connected=0;secure=false;
    if(!c.isEncrypted()){if(recon.wireless)++recon.securityStarts;BLE.getSecurity().startSecurity(c);}
  }
  if(!c.isEncrypted()||!c.isAuthenticated()||!c.isBonded()){
    secure=false;if(now-connectedAt>(pairing?30000u:10000u)){if(recon.wireless)++recon.timeouts;pulseTrace(5,7);ble_gap_terminate(h,0x13);}return;
  }
  if(pairing){
    if(pinSent!=int(h) || !id || !hasBond(id) || !hasBond(enrolled))return;
    bool mac=pairing=='a';
    if(saveID(mac?"macID":"tvID",id)){
      (mac?macPeer:tvPeer)=id;Serial.println(mac?"BM paired=mac":"BM paired=tv");
    }else Serial.println("BM pairing=storage_error");
    endPair();ble_gap_terminate(h,0x13);return;
  }
  connected=role;secure=seq==bleChanges.load();
  if(recon.wireless && secure)recon.accepted(mouse.isSubscribed(h),keyboardBLE.isSubscribed(h));
}
