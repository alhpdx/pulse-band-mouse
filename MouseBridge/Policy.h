#pragma once
#include <stdint.h>
struct PulsePolicy {
  uint32_t lastSTA=0,lastControl=0,lastOccupied=0;
  bool ap=false;
  void reset(uint32_t now,bool hotspot){ap=hotspot;lastSTA=lastControl=lastOccupied=now;}
  bool switchRole(uint32_t now,bool ready,bool authenticated,bool associated){
    if(ap){
      if(associated||authenticated)lastOccupied=now;
      return now-lastOccupied>=180000u;
    }
    if(ready)lastSTA=now;
    if(authenticated)lastControl=now;
    return (!ready&&now-lastSTA>=15000u)||(!authenticated&&now-lastControl>=60000u);
  }
};
