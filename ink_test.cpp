#include "MouseBridge/Ink.h"
#include <cassert>
int main(){
 for(int c=0;c<256;c++){
   Stroke k=asciiKey(c);
   assert(bool(k.usage)==(c>=32&&c<127));
   assert(k.usage!=40 && k.usage!=43 && (k.shift==0||k.shift==2));
 }
 assert(asciiKey('A').shift==2 && asciiKey('z').usage==29 && asciiKey('?').usage==56);
 Draft d{};assert(!d.valid()); d.text[0]='x';assert(d.valid()); d.text[2]='z';assert(!d.valid());
 Button b;
 auto press=[&](bool v,unsigned t){b.poll(v,t);return b.poll(v,t+35);};
 press(true,1);press(false,80);assert(b.poll(false,450)==Button::Tap);
 press(true,500);press(false,600);press(true,700);assert(press(false,800)==Button::Double);
 assert(b.poll(false,1200)==Button::None);
 press(true,1300);assert(b.poll(true,2150)==Button::Hold);
 press(false,2200);assert(b.poll(false,2600)==Button::None);
 b.poll(true,3000);b.poll(false,3010);assert(b.poll(false,3500)==Button::None);
}
