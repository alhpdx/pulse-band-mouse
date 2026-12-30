#pragma once
struct Nav {
  int x=0,y=0;uint32_t last=0,issued=0;bool pressed=false,armed=false;
  uint8_t move(Report r,uint32_t now){
    if(!r.buttons){armed=true;pressed=false;}
    if(r.buttons){x=y=0;if(!armed||pressed)return 0;pressed=true;issued=now;return 40;}
    if(now-last>175)x=y=0;
    if(now-issued<260)return 0;
    last=now;x+=r.x;y+=r.y;
    int ax=x<0?-x:x,ay=y<0?-y:y;
    if(ax<22&&ay<22)return 0;
    uint8_t k=ax>ay?(x>0?79:80):(y>0?81:82);
    issued=now;x=y=0;return k;
  }
};
