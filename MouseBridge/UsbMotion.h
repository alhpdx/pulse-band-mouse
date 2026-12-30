#pragma once
#include "Report.h"

// Spread large USB deltas across a few polls. Preserve the signed displacement.
// Do not delay edges or carry a partial stroke across destination changes.
struct UsbMotion {
  Report rest{};
  int steps=0, remainingX=0;
  bool extended=false;
  uint32_t due=0;
  void begin(Report r,uint8_t held,bool queued,int distance=0,int scale=1){
    int x=r.x<0?-r.x:r.x,y=r.y<0?-r.y:r.y;
    int peak=x>y?x:y;
    steps=queued || held!=r.buttons || peak<=4 ? 1 : peak<=9 ? 2 : peak<=18 ? 3 : peak<=30 ? 4 : 5;
    rest=r;
    remainingX=r.x;
    int d=distance<0?-distance:distance;
    // Distance includes the current report. One isolated report adds at most 12.
    if(!held && !r.buttons && d>12 && scale>1 && scale<=5){
      int ramp=d>=36?24:d-12;
      remainingX+=r.x*(scale-1)*ramp/24;
    }
    extended=remainingX!=r.x;
    int magnitude=remainingX<0?-remainingX:remainingX;
    int required=(magnitude+126)/127;
    if(steps<required)steps=required;
  }
  static int8_t part(int n,int count){
    return (n+(n<0?-count/2:count/2))/count;
  }
  Report pop(uint32_t now){
    Report r{rest.buttons,part(remainingX,steps),part(rest.y,steps),rest.time};
    remainingX-=r.x;
    rest.y-=r.y;
    --steps;
    due=now+(extended?2:4);
    return r;
  }
};
