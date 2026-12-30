#pragma once
#include <stdint.h>
#include <string.h>

struct Button {
  enum Action {None, Tap, Double, Hold, Scroll, Sleep};
  bool raw=false, down=false, held=false, waiting=false, sleeping=false;
  uint32_t change=0, pressed=0, released=0;
  Action poll(bool input,uint32_t now){
    if(sleeping)return None;
    if(input!=raw){raw=input;change=now;}
    if(raw!=down && now-change>=30){
      down=raw;
      if(down){pressed=change;held=false;}
      else if(!held){
        if(waiting){waiting=false;return Double;}
        waiting=true;released=now;
      }
    }
    // Use the start of a debounced press. Never count release debounce
    // toward a sleep request, and never emit a tap on a hold's release.
    if(down && raw && now-pressed>=3000){
      sleeping=held=true;waiting=false;return Sleep;
    }
    if(down && !held && now-pressed>=800 && (raw || change-pressed>=800)){
      held=true;bool chord=waiting;waiting=false;return chord?Scroll:Hold;
    }
    if(waiting && !down && !raw && now-released>=330){waiting=false;return Tap;}
    return None;
  }
};

struct Stroke { uint8_t shift,usage; };
inline Stroke asciiKey(uint8_t c){
  if(c<' ' || c>126)return {};
  if(c>='a' && c<='z')return {0,uint8_t(c-'a'+4)};
  if(c>='A' && c<='Z')return {2,uint8_t(c-'A'+4)};
  if(c==' ')return {0,44};
  const char* plain="1234567890-=[]\\;'\x60,./";
  const char* upper="!@#$%^&*()_+{}|:\"~<>?";
  const uint8_t usage[]={30,31,32,33,34,35,36,37,38,39,45,46,47,48,49,51,52,53,54,55,56};
  for(unsigned i=0;i<sizeof usage;i++){
    if(c==plain[i])return {0,usage[i]};
    if(c==upper[i])return {2,usage[i]};
  }
  return {};
}
struct Draft {
  uint8_t text[64];
  uint32_t epoch;
  bool valid()const{
    bool end=false;
    for(auto c:text){
      if(!c)end=true;
      else if(end || !asciiKey(c).usage)return false;
    }
    return text[0]!=0;
  }
};

// Require stable release on BOTH sides of sleep; the wake press must not
// be interpreted as a click, a target change, or a new long press.
struct ReleaseGate {
  uint32_t since=0;
  bool high=false;
  bool ready(bool released,uint32_t now){
    if(!released){high=false;return false;}
    if(!high){high=true;since=now;}
    return now-since>=80;
  }
};
