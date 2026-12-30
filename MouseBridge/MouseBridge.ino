#include <Arduino.h>
#include <atomic>
#include <BLE.h>
#if !ARDUINO_USB_MODE
#include <USB.h>
#include <USBHIDMouse.h>
USBHIDMouse wired;
#include <tusb.h>
USBHID endpoint;
std::atomic<unsigned> usbChanges{0}, bleChanges{0}, wifiChanges{0};
uint32_t usbSent=0, usbFailed=0;
#else
#error Select XIAO ESP32S3 USBMode=default (TinyUSB)
#endif
#include <WiFi.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
std::atomic<bool> stopping{false};
#include <ESPmDNS.h>
#include <esp_http_server.h>
httpd_handle_t http;
#include <lwip/sockets.h>
#include <esp_random.h>
#include <psa/crypto.h>
#include "key.h"
#include "Link.h"

BLECharacteristic mouse;
BLEServer server;
std::atomic<unsigned> frames{0}, moves{0}, sent{0}, errors{0};
std::atomic<bool> secure(false),bleMouseError(false),bleKeyError(false);
psa_key_id_t key;
QueueHandle_t reports;
#include "Report.h"
#include "UsbMotion.h"
UsbMotion smoothing;
#include "Travel.h"
Travel travel;
int extraTravel=28, macScale=3;
uint32_t splitCount=0;
#include "InkLink.h"
const uint8_t descriptor[] = {
  0x05,1,0x09,2,0xa1,1,0x85,1,0x09,1,0xa1,0,
  0x05,9,0x19,1,0x29,3,0x15,0,0x25,1,0x95,3,0x75,1,0x81,2,
  0x95,1,0x75,5,0x81,1,0x05,1,0x09,0x30,0x09,0x31,
  0x15,0x81,0x25,0x7f,0x75,8,0x95,2,0x81,6,0xc0,0xc0,
  // Standard keyboard, report 2. Keep mouse report 1 and all original handles.
  0x05,1,0x09,6,0xa1,1,0x85,2,0x05,7,0x19,0xe0,0x29,0xe7,
  0x15,0,0x25,1,0x75,1,0x95,8,0x81,2,0x95,1,0x75,8,0x81,1,
  0x95,5,0x75,1,0x05,8,0x19,1,0x29,5,0x91,2,0x95,1,0x75,3,0x91,1,
  0x95,6,0x75,8,0x15,0,0x25,0x65,0x05,7,0x19,0,0x29,0x65,0x81,0,0xc0
};

bool saved=false;
#include "Radio.h"

esp_err_t stream(httpd_req_t *req) {
  if(stopping)return ESP_FAIL;
  auto *s = static_cast<Session*>(req->sess_ctx);
  // ESP-IDF 6.1 completes the upgrade itself. Allocate on the first frame.
  if (req->method == HTTP_GET) return ESP_FAIL;
  if (!s) {
    int immediate=1;
    setsockopt(httpd_req_to_sockfd(req),IPPROTO_TCP,TCP_NODELAY,&immediate,sizeof(immediate));
    s = new Session{};
    s->linkEpoch=wifiChanges.load();
    if(!++serialSession)++serialSession;
    s->id=serialSession;
    req->sess_ctx = s;
    req->free_ctx = [](void *p){
      auto* old=static_cast<Session*>(p);
      uint32_t id=old->id;
      owner.compare_exchange_strong(id,0);
      delete old;
    };
  }
  if(s->linkEpoch!=wifiChanges.load())return ESP_FAIL;
  if (!s->challenge[0]) {
    uint8_t hello[37];
    httpd_ws_frame_t frame{};
    frame.payload=hello;
    if(httpd_ws_recv_frame(req,&frame,sizeof hello)!=ESP_OK || frame.type!=HTTPD_WS_TYPE_TEXT ||
       (frame.len!=5 && frame.len!=37))return ESP_FAIL;
    if(frame.len==37){
      if(memcmp(hello,"ink01",5))return ESP_FAIL;
      for(int i=5;i<37;i++)if(nibble(hello[i])<0)return ESP_FAIL;
      memcpy(s->challenge,hello+5,32);
      s->ink=true;
    }else return ESP_FAIL; // only the signed, route-aware sender
  } else {
    // 6 lowercase hex digits (buttons, signed x and y), then HMAC in hex.
    uint8_t data[160];
    httpd_ws_frame_t frame{};
    frame.payload = data;
    if (httpd_ws_recv_frame(req,&frame,sizeof data)!=ESP_OK ||
        frame.type!=HTTPD_WS_TYPE_TEXT || (frame.len!=70 && frame.len!=160) ||
        millis()-s->issued>450) return ESP_FAIL;
    if(frame.len==160){
      if(!readDraft(s,data))return ESP_FAIL;
      clientSeen=millis();
      return respond(req,s);
    }
    uint8_t bytes[35]{};
    if(!unpack(data,bytes)) return ESP_FAIL;
    uint8_t msg[38];
    memcpy(msg,s->challenge,32);
    memcpy(msg+32,data,6);
    if (psa_mac_verify(key,PSA_ALG_HMAC(PSA_ALG_SHA_256),msg,sizeof msg,bytes+3,32)!=PSA_SUCCESS) return ESP_FAIL;
    Report r{bytes[0],int8_t(bytes[1]),int8_t(bytes[2]),millis()};
    // Only one authenticated producer at a time. Never admit a second
    // controller's heartbeat while another controller owns a drag/draft.
    if(owner && owner!=s->id)return ESP_FAIL;
    clientSeen=r.time;
    owner=s->id;
    frames++;
    if(r.x || r.y) moves++;
    if(bytes[0]==0xfe){
      InkCommand cmd{*s,s->id,r.time,bytes[1]};
      if(!s->current(snapshot()) || !xQueueSend(controls,&cmd,0))return ESP_FAIL;
    }else if(s->pointer() && s->current(snapshot())){
      Input input{r,*s};
      if(!xQueueSend(reports,&input,0))return ESP_FAIL;
    }
  }
  return respond(req,s);
}

void waitForBootRelease(){
  ReleaseGate gate;
  while(!gate.ready(digitalRead(0)==HIGH,millis()))delay(5);
}

void setup() {
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis(gpio_num_t(LED_BUILTIN));
  if(esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_EXT0){
    rtc_gpio_deinit(GPIO_NUM_0);
    pinMode(0,INPUT_PULLUP);
    waitForBootRelease();
  }
  Serial.begin(115200);
#if !ARDUINO_USB_MODE
  bool opened=settings.begin("pulse-v2",false);
  saved=opened;
  route.choose(opened?settings.getUChar("target",'g'):'g');
  mode=route.idle();publish({epoch.load(),mode,route.target});
  USB.onEvent([](void*,esp_event_base_t,int32_t id,void*){
    if(id==ARDUINO_USB_STOPPED_EVENT)++recon.stops;
    if(id==ARDUINO_USB_SUSPEND_EVENT)++recon.suspends;
    if(id==ARDUINO_USB_STOPPED_EVENT || id==ARDUINO_USB_SUSPEND_EVENT ||
       id==ARDUINO_USB_STARTED_EVENT || id==ARDUINO_USB_RESUME_EVENT)usbChanges++;
  });
  keyboardUSB.begin();
  wired.begin();
  USB.begin();
#endif
  reports=xQueueCreate(12,sizeof(Input));
  if(!reports || psa_crypto_init()!=PSA_SUCCESS) abort();
  psa_key_attributes_t attrs=PSA_KEY_ATTRIBUTES_INIT;
  psa_set_key_type(&attrs,PSA_KEY_TYPE_HMAC);
  psa_set_key_usage_flags(&attrs,PSA_KEY_USAGE_VERIFY_MESSAGE|PSA_KEY_USAGE_SIGN_MESSAGE);
  psa_set_key_algorithm(&attrs,PSA_ALG_HMAC(PSA_ALG_SHA_256));
  if(psa_import_key(&attrs,(const uint8_t*)secret,64,&key)!=PSA_SUCCESS) abort();

  initInk();
  if(!BLE.begin("Band Mouse")) abort();
  setupRadio();
  BLEHIDDevice hid(server);
  hid.manufacturer("Pulse Link");
  hid.hidInfo(0,2);
  hid.reportMap(descriptor,sizeof descriptor);
  mouse=hid.inputReport(1);
  uint8_t neutral[3]{};
  mouse.setValue(neutral,sizeof neutral);
  mouse.onStatus([](BLECharacteristic&,BLECharacteristic::NotifyStatus result,uint32_t){
    if(result==BLECharacteristic::SUCCESS_NOTIFY) sent++;
    else {errors++;bleMouseError=true;}
  });
  keyboardBLE=hid.inputReport(2);
  keyboardBLE.onStatus([](BLECharacteristic&,BLECharacteristic::NotifyStatus result,uint32_t){
    if(result!=BLECharacteristic::SUCCESS_NOTIFY){errors++;bleKeyError=true;}
  });
  uint8_t up[8]{};
  keyboardBLE.setValue(up,8);
  hid.outputReport(2).setValue(up,1);
  server.start();
  auto adv=BLE.getAdvertising();
  adv.setAppearance(BLE_APPEARANCE_HID_MOUSE);
  adv.setScanResponse(true);


  pulseLink.begin();
  httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
  cfg.stack_size=8192;
  cfg.lru_purge_enable=true;
  httpd_uri_t uri{};
  uri.uri="/mouse-v2";
  uri.method=HTTP_GET;
  uri.handler=stream;
  uri.is_websocket=true;
  if(httpd_start(&http,&cfg)!=ESP_OK || httpd_register_uri_handler(http,&uri)!=ESP_OK) abort();
}

#if !ARDUINO_USB_MODE
bool mounted(){return bool(USB) && tud_ready();}
bool usbReport(Report r,int8_t ticks){
  hid_mouse_report_t packet{r.buttons,r.x,r.y,ticks,0};
  bool ok=mounted() && wired.sendReport(packet);
  if(ok) ++usbSent;
  else ++usbFailed;
  return ok;
}
#endif

#include "InkControl.h"

void sleepPulse(){
  stopping=true;
  // No application reports can run after this point. Retry only neutral
  // mouse and keyboard reports on available transports, then allow drain.
  for(int i=0;i<3;i++){
    if(mounted()){rawStroke('u',{});usbReport({},0);}
    if(keysReady(connected))rawStroke(connected,{});
    uint8_t zero[3]{};
    if(connected!='v')radioSend(connected,false,zero,3);
    delay(50);
  }
  pulseLink.end();
  httpd_stop(http);

  BLE.end(false);
  digitalWrite(LED_BUILTIN,HIGH); // XIAO user LED is active low
  waitForBootRelease(); // Never arm a low-level wake on a still-held paddle.
  gpio_hold_en(gpio_num_t(LED_BUILTIN));
  gpio_deep_sleep_hold_en();
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  rtc_gpio_pullup_en(GPIO_NUM_0);
  rtc_gpio_pulldown_dis(GPIO_NUM_0);
  if(esp_sleep_enable_ext0_wakeup(GPIO_NUM_0,0)!=ESP_OK){
    // Don't strand the user with no working wake source.
    esp_restart();
  }
  esp_deep_sleep_start();
}

void loop() {
  pulseLink.poll(owner.load()!=0 && millis()-clientSeen.load()<500u);
  static MouseState state;
  Serial.setTimeout(30);
  const bool rcUsb=mounted();
  recon.mode(rcUsb,route.target=='u'&&!pairing,channel=='a'&&route.active,millis());
  serviceRadio(route.target=='u'?(rcUsb?0:'a'):route.target=='g'?0:route.target);
  serviceLinks(state);
  serviceInk(state);
  if(bootKey.sleeping){sleepPulse();return;}
  // The 800 ms action still takes effect immediately, including cancel.
  // Suppress new motion/scroll while deciding if the user wants sleep.
  if(bootKey.down && bootKey.held){xQueueReset(reports);delay(2);return;}
  if(Serial.available()){
    // V2 accepts local controls, never new Wi-Fi credentials.
    String line=Serial.readStringUntil('\n');
#if !ARDUINO_USB_MODE
    line.trim();
    if(line=="pair mac"||line=="pair tv"){
      cancelInk(state);
      if(beginPair(line=="pair mac"?'a':'v')){
        chooseTarget('g',state);Serial.println("BM pairing=open");
      }else Serial.println("BM pairing=blocked");
    }
    if(line=="cancel"){pulseTrace(8,3);endPair();}
    if(line=="reconnect")recon.dump(millis());
    if(line=="trace")pulseReport();
    if(line.startsWith("pin "))acceptPin(line);
    if(line=="tv" && tvPeer && !pairing){chooseTarget('v',state);line="status";}
    if(line=="ultra" || line=="standard" || line=="panorama"){
      macScale=line=="standard"?1:line=="ultra"?3:5;
      travel={};
      line="status";
    }
    if(line=="wide" || line=="reach" || line=="normal" || line=="easy" || line=="light"){
      extraTravel=line=="normal"?0:line=="easy"?2:line=="light"?3:line=="wide"?28:12;
      travel={};
      line="status";
    }
    if(!pairing && (line=="mac" || line=="fast" || line=="phone" || line=="glasses")){
      chooseTarget(line=="phone"?'b':line=="glasses"?'g':'u',state);
      line="status";
    }
    if(line.startsWith("status")){
      Serial.printf("BM radio=1 mac=%d tv=%d peer=%c pin=%d slots=%d transport=%c\n",bool(macPeer),bool(tvPeer),connected?connected:'-',pinRequest>=0,CONFIG_BT_NIMBLE_MAX_BONDS,channel);
      Serial.printf("BM mounted=%d active=%d enrolled=%d saved=%d\n",mounted(),route.active,bool(enrolled),saved);
      Serial.printf("BM macScale=%d\n",macScale);
      Serial.printf("BM maxTravel=%d%%\n",100+25*extraTravel);
      Serial.printf("BM target=%s usbSent=%lu usbErrors=%lu split=%lu\n",route.target=='u'?"Mac":route.target=='b'?"iPhone":route.target=='v'?"AppleTV":"Glasses",(unsigned long)usbSent,(unsigned long)usbFailed,(unsigned long)splitCount);
    }
#endif
    if(line.startsWith("status")){
      Serial.printf("BM mode=%c keyboard=%d client=%d boot=%d typed=%u\n",mode,keyboardReady(),inkClient(),digitalRead(0),typedCount);
      pulseLink.status();
      Serial.printf("BM wifiSleep=%d\n",int(WiFi.getSleep()));
      Serial.printf("BM wifi=%d peers=%u secure=%d subscribed=%u frames=%u moves=%u sent=%u errors=%u\n",
        pulseLink.ready,unsigned(server.getConnectedCount()),int(secure.load()),unsigned(mouse.getSubscribedCount()),
        frames.load(),moves.load(),sent.load(),errors.load());
      for(auto c:server.getConnections()) Serial.printf("BM encrypted=%d authenticated=%d bonded=%d\n",c.isEncrypted(),c.isAuthenticated(),c.isBonded());
    }

  }
  if(cleanup().keys || cleanup().buttons || !route.accepts(mode) || !inkClient() || !linkValid()){delay(2);return;}
  bool wiredActive=channel=='u';
  if(wiredActive && smoothing.steps){
    uint32_t now=millis();
    if(now-smoothing.rest.time>=150){smoothing={};return;}
    if(int32_t(now-smoothing.due)<0){delay(1);return;}
    Report step=smoothing.pop(now);
    state.sent(step,usbReport(step,0));
    if(!state.ready){cleanup().buttons=true;cancelInk(state);}
    return;
  }
  Input input{};
  bool received=(channel=='v'||state.ready) && xQueueReceive(reports,&input,pdMS_TO_TICKS(4));
  if(!linkValid() || !inkClient())return;
  if(received && !input.permit.current(snapshot()))return;
  Report r=input.r;
  if(channel=='v'){if(received && millis()-r.time<150 && !downInk){uint8_t k=nav.move(r,millis());if(k)tvPress(k,state);}return;}
  if(!state.prepare(r,received,millis()))return;
  if(mode=='s'){
    int8_t ticks=wheel.move(r.y);
    if(!state.ready || ticks)state.sent({},usbReport({},ticks));
  }else{
    travel.apply(r,state.held,extraTravel);
    if(wiredActive){
      smoothing.begin(r,state.held,uxQueueMessagesWaiting(reports)>0,travel.horizontal.distance,macScale);
      if(smoothing.steps>1)splitCount++;
      Report first=smoothing.pop(millis());
      state.sent(first,usbReport(first,0));
    }else{
      uint8_t payload[]={r.buttons,uint8_t(r.x),uint8_t(r.y)};
      state.sent(r,radioSend(channel,false,payload,sizeof payload));
    }
  }
  if(!state.ready){cleanup().buttons=true;cancelInk(state);delay(10);}
}
