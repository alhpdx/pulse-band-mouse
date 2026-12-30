#pragma once
#include <stdint.h>

// Selection is persistent; permission to send is always volatile.
struct Route {
  char target='g';
  bool active=false, probing=false;
  uint32_t since=0;
  static char checked(char t){return t=='u'||t=='b'||t=='v'?t:'g';}
  char next()const{return target=='g'?'u':target=='u'?'b':'g';}
  void choose(char t){target=checked(t);active=probing=false;}
  // A live USB bus is not an enumerated host. Require stable configuration
  // or an authenticated, single subscribed BLE peer. Revoke immediately.
  bool update(bool usb,bool phone,uint32_t now,bool changed=false){
    bool before=active;
    bool ok=target=='u'?usb:(target=='b'||target=='v')&&phone;
    if(!ok||changed)active=probing=false;
    if(ok && !probing){since=now;probing=true;}
    if(ok && now-since>=350)active=true;
    return active!=before;
  }
  char idle()const{return target=='g'?'g':active?'m':'d';}
  bool accepts(char m)const{return active && (m=='m'||(m=='s'&&target=='u'));}
};
struct Wheel {
  int residue=0;
  int8_t move(int y){
    residue-=y;
    int ticks=residue/24;
    residue%=24;
    return ticks>3?3:ticks< -3?-3:ticks;
  }
};
// Snapshot attached to a signed challenge. Never re-label an old input
// with the currently selected destination when it finally arrives.
struct Permit {
  uint32_t generation;
  char command,target;
  bool current(const Permit& p)const{
    return generation==p.generation && command==p.command && target==p.target;
  }
  bool pointer()const{return (command=='m' && (target=='b'||target=='u'||target=='v')) || (command=='s'&&target=='u');}
};

struct InkCommand {
  Permit permit;
  uint32_t client,time;
  uint8_t action; // 1 begin, 2 request confirmation, 3 abandon
};
