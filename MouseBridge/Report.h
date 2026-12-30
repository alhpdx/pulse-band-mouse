#pragma once
#include <stdint.h>
struct Report { uint8_t buttons; int8_t x, y; uint32_t time; };

inline bool unpack(const uint8_t *data,uint8_t *bytes){
  for (int i=0;i<70;i++) {
    int c=data[i];
    int n=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;
    if(n<0) return false;
    bytes[i/2]=(i%2)?bytes[i/2]*16+n:n;
  }
  // Reserved and exact: never forward a control as HID.
  if(bytes[0]==0xfe)return bytes[1]>=1 && bytes[1]<=3 && !bytes[2];
  return bytes[0]<=1 && bytes[1]!=128 && bytes[2]!=128;
}

struct MouseState {
  bool ready=false;
  uint8_t held=0;
  uint32_t last=0;
  bool prepare(Report &r,bool received,uint32_t now){
    if(ready && received && now-r.time<150){
      last=r.time;
      if(!r.x && !r.y && held==r.buttons) return false;
    } else {
      if(ready && (!held || now-last<500)) return false;
      r={};
    }
    return true;
  }
  void sent(Report r,bool ok){
    ready=ok;
    if(ok) held=r.buttons;
  }
};
