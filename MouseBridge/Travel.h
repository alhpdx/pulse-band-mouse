#pragma once
#include "Report.h"

// Quarter-count carry preserves slow motion. Limit additional travel on fast sweeps.
struct Travel {
  // Reach is per axis so a horizontal sweep does not magnify vertical tremor.
  struct Sweep {
    int distance=0;
    uint32_t at=0;
    int gain(int v,uint32_t now,int peak){
      if(!v)return 3;
      if(now-at>=100 || v*distance<0)distance=0;
      at=now;
      int d=distance<0?-distance:distance;
      int level=d<=12?0:(d-12)/4;
      // A single late packet cannot arm the full boost.
      distance+=v>12?12:v< -12?-12:v;
      if(distance>48)distance=48;
      if(distance< -48)distance=-48;
      // Scale only sustained travel. Keep the first 12 counts unchanged.
      return peak==12 ? 3+level : 3+(d<=12?0:(d-12)*(peak-3)/36);
    }
  } horizontal,vertical;
  int rx=0,ry=0;
  uint32_t last=0;
  static int8_t axis(int v,int &carry,int extra){
    if(!v)return 0;
    if((v<0 && carry>0)||(v>0 && carry<0))carry=0;
    int q=v*extra+carry;
    carry=q%4;
    int add=q/4;
    int cap=extra>3?8+5*(extra-3):8;
    int n=v+(add>cap?cap:add< -cap?-cap:add);
    return int8_t(n>127?127:n< -127?-127:n);
  }
  void apply(Report &r,uint8_t held,int extra){
    if(held || r.buttons || !extra){*this={};return;}
    if(r.time-last>=150)rx=ry=0;
    last=r.time;
    r.x=axis(r.x,rx,extra>=12?horizontal.gain(r.x,r.time,extra):extra);
    r.y=axis(r.y,ry,extra>=12?vertical.gain(r.y,r.time,extra):extra);
  }
};
