from pathlib import Path
from tempfile import TemporaryDirectory
from subprocess import run,check_output
stub=r'''
#include <cstdio>
#include <cassert>
#include <vector>
#include <atomic>
#include <cstdint>
struct {operator bool(){return true;} void println(const char*){} int (*printf)(const char*,...)=std::printf;} Serial;
unsigned esp_random(){return 888;}
#include "Reconnect.h"
std::atomic<unsigned> bleChanges{0};
unsigned t=1000,connectedAt=0,pairStarted=0;
unsigned millis(){return t;}
char pairing=0,connected=0,enrolled='b',macPeer='a',tvPeer='v';
bool secure=false,pinAllowed=false,liveAd=false;
int ioStage=0,liveHandle=0xffff,pinSent=-1,terminations=0,security=0;
void endPair(){pairing=0;}
void pulseTrace(int i,int x){recon.event(i,x);}
void ble_gap_terminate(int,int){++terminations;}
char roleOf(char id){return id;}
bool hasBond(char){return true;}
bool saveID(const char*,char){assert(false);return false;}
struct C {char id;bool enc=false,auth=false,bond=false;
 char getIdAddress(){return id;} int getHandle(){return 1;} bool isEncrypted(){return enc;}bool isAuthenticated(){return auth;}bool isBonded(){return bond;}};
struct {std::vector<C> v;auto getConnections(){return v;}} server;
struct A {bool isAdvertising(){return liveAd;} void start(){liveAd=true;} void stop(){liveAd=false;}};
struct B {void startSecurity(C){++security;}};
struct {A getAdvertising(){return {};} B getSecurity(){return {};}} BLE;
struct Sub {bool on=false;bool isSubscribed(int){return on;}} mouse,keyboardBLE;
'''
check=r'''
void poll(bool usb=false,bool active=false){t+=100;recon.mode(usb,true,active,t);serviceRadio(usb?0:'a');}
void up(C p){liveAd=false;server.v={p};pulseTrace(9,t);poll();}
void drop(bool usb=false){server.v.clear();pulseTrace(0,534);poll(usb);}
int main(){
 poll(true);poll(true);assert(!liveAd&&!recon.starts);
 poll();poll();assert(recon.drops==1&&recon.tries==1&&recon.advertised==1);
 up({'b'});poll();assert(recon.phone==1&&!secure&&!security);drop();
 up({0});assert(recon.unknown==1&&!secure&&!security&&recon.preReject==2);drop();
 up({'b',true,true,true});assert(recon.otherReject==1&&!secure);drop();
 up({'a'});assert(recon.mac==1&&security==1&&!secure);t+=11000;poll();assert(recon.timeouts==1);drop();
 up({'a',true,false,true});assert(!secure);server.v[0].auth=true;server.v[0].bond=false;poll();assert(!secure);drop();
 up({'a',true,true,true});assert(secure&&!recon.subscribed);mouse.on=true;poll();poll();assert(recon.secureLinks==1&&recon.subscribed==1&&!recon.keys);
 keyboardBLE.on=true;poll(false,true);assert(recon.keys==1&&recon.routed==1);
 pulseTrace(7,1);pulseTrace(1,0);poll(true);assert(!secure&&!recon.wireless&&recon.elapsed>11000&&recon.rises==2);
 drop(true);poll(true);assert(recon.starts==1&&recon.drops==1&&!liveAd&&recon.ups==6&&recon.downs==6&&recon.authOK==1&&recon.encOK==1);recon.dump(t);
}
'''
with TemporaryDirectory() as d:
    folder=Path(__file__).resolve().parent/'MouseBridge'
    r=(folder/'Radio.h').read_text()
    src=stub+r[r.index('void serviceRadio('):]+check
    out=Path(d)/'test'
    run(['c++','-std=c++17','-I',str(folder),'-x','c++','-','-o',out],input=src,text=True,check=True)
    assert b'BM rc3' in check_output([out])
    print('PASS: simulated reconnect, guards, USB return and readout')
