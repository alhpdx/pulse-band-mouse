#pragma once
#include "Ink.h"
#include <USBHIDKeyboard.h>
#include <services/gatt/ble_svc_gatt.h>
USBHIDKeyboard keyboardUSB;
BLECharacteristic keyboardBLE;
psa_key_id_t inkKey;
#include "Route.h"
#include <Preferences.h>
Preferences settings;
Route route;
Wheel wheel;
struct Input { Report r; Permit permit; };
char mode='g';
portMUX_TYPE permitLock=portMUX_INITIALIZER_UNLOCKED;
Permit published{1,'g','g'};
Permit snapshot(){
  portENTER_CRITICAL(&permitLock);
  Permit p=published;
  portEXIT_CRITICAL(&permitLock);
  return p;
}
void publish(Permit p){
  portENTER_CRITICAL(&permitLock);
  published=p;
  portEXIT_CRITICAL(&permitLock);
}
std::atomic<uint32_t> owner{0};
uint32_t serialSession=0; // httpd task only

std::atomic<uint32_t> epoch{1}, clientSeen{0};
QueueHandle_t drafts,controls;
struct Session : Permit {
  char challenge[33];
  uint32_t issued, id;
  bool ink;
  unsigned linkEpoch;

};
inline int nibble(uint8_t v){
  return v>='0' && v<='9'? v-'0' : v>='a'&&v<='f'? v-'a'+10 : -1;
}
bool decodeHex(const uint8_t *src,uint8_t *dst,int n){
  for(int i=0;i<n;i++){
    int a=nibble(src[2*i]),b=nibble(src[2*i+1]);
    if(a<0||b<0)return false;
    dst[i]=16*a+b;
  }
  return true;
}
void initInk(){
  pinMode(0,INPUT_PULLUP);
  pinMode(LED_BUILTIN,OUTPUT);
  digitalWrite(LED_BUILTIN,HIGH);
  controls=xQueueCreate(2,sizeof(InkCommand));
  drafts=xQueueCreate(1,sizeof(Draft));
  uint8_t derived[32];size_t size;
  if(!controls || !drafts || psa_mac_compute(key,PSA_ALG_HMAC(PSA_ALG_SHA_256),(const uint8_t*)"ink-v1",6,derived,32,&size)!=PSA_SUCCESS)abort();
  psa_key_attributes_t a=PSA_KEY_ATTRIBUTES_INIT;
  psa_set_key_type(&a,PSA_KEY_TYPE_AES);
  psa_set_key_usage_flags(&a,PSA_KEY_USAGE_DECRYPT);
  psa_set_key_algorithm(&a,PSA_ALG_GCM);
  if(psa_import_key(&a,derived,32,&inkKey)!=PSA_SUCCESS)abort();
  memset(derived,0,sizeof derived);
}
bool readDraft(Session* s,uint8_t *data){
  if(!s->ink || s->command!='c' || !s->current(snapshot()) || owner.load()!=s->id)return false;
  uint8_t enc[80],nonce[12];size_t n=0;
  Draft d{};d.epoch=s->generation;
  if(!decodeHex(data,enc,80) || !decodeHex((uint8_t*)s->challenge,nonce,12))return false;
  if(psa_aead_decrypt(inkKey,PSA_ALG_GCM,nonce,12,(uint8_t*)s->challenge,32,enc,sizeof enc,d.text,sizeof d.text,&n)!=PSA_SUCCESS || n!=sizeof d.text || !d.valid())return false;
  bool ok=xQueueSend(drafts,&d,0);
  memset(&d,0,sizeof d);
  return ok;
}
esp_err_t respond(httpd_req_t *req,Session* s){
  char buf[99]{};
  char input[67]="B";
  memcpy(input+1,s->challenge,32);
  for(int i=0;i<32;i+=8)snprintf(s->challenge+i,9,"%08lx",(unsigned long)esp_random());
  memcpy(buf,s->challenge,32);
  if(s->ink){
    auto p=snapshot();
    // Even a rapid switch away and back cannot preserve an open preview.
    if(s->generation!=p.generation && s->command=='w' && (p.command=='w'||p.command=='c'))return ESP_FAIL;
    static_cast<Permit&>(*s)=p;
    buf[32]=s->command;
    buf[33]=s->target=='v'?'b':s->target; // legacy display only; retain internal TV permit
    memcpy(input+33,buf,34);
    uint8_t tag[32];size_t len;
    if(psa_mac_compute(key,PSA_ALG_HMAC(PSA_ALG_SHA_256),(uint8_t*)input,sizeof input,tag,32,&len)!=PSA_SUCCESS)return ESP_FAIL;
    for(int i=0;i<32;i++)snprintf(buf+34+i*2,3,"%02x",tag[i]);
  }
  s->issued=millis();
  httpd_ws_frame_t reply{};
  reply.type=HTTPD_WS_TYPE_TEXT;
  reply.payload=(uint8_t*)buf;
  reply.len=s->ink?98:32;
  return httpd_ws_send_frame(req,&reply);
}
