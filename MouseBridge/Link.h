#pragma once
#include <esp_wifi.h>
#include <esp_netif.h>
#include <esp_event.h>
#include "Policy.h"
#include "LocalPass.h"
// Exclusive roles: the stock lwIP build enables forwarding. Never expose a
// simultaneous uplink, a factory/default SSID, or a transient open beacon.
struct PulseLinkManager {
  PulsePolicy policy;
  bool ready=false,mdns=false,started=false,initialized=false,occupied=false;
  uint32_t pollAt=0,attempt=0,retry=0,discovery=0;
  wifi_config_t home{};
  esp_netif_t *sta=nullptr,*ap=nullptr;
  static void event(void*,esp_event_base_t base,int32_t id,void*){
    if((base==WIFI_EVENT&&(id==WIFI_EVENT_STA_DISCONNECTED||id==WIFI_EVENT_AP_STADISCONNECTED||id==WIFI_EVENT_AP_STOP)) ||
       (base==IP_EVENT&&id==IP_EVENT_STA_LOST_IP))++wifiChanges;
  }
  void stopDiscovery(){if(mdns)MDNS.end();mdns=false;}
  void switchTo(bool hotspot,uint32_t now){
    ++wifiChanges;ready=started=occupied=false;stopDiscovery();attempt=now;
    policy.reset(now,hotspot);
    if(!initialized || esp_wifi_stop()!=ESP_OK || esp_wifi_set_storage(WIFI_STORAGE_RAM)!=ESP_OK)return;
    if(esp_wifi_set_mode(hotspot?WIFI_MODE_AP:WIFI_MODE_STA)!=ESP_OK)return;
    if(hotspot){
      static_assert(sizeof(linkPass)==33,"Expected 32 printable characters");
      wifi_config_t cfg{};
      memcpy(cfg.ap.ssid,"Pulse-Link",10);cfg.ap.ssid_len=10;
      memcpy(cfg.ap.password,linkPass,32);
      cfg.ap.channel=6;cfg.ap.max_connection=1;cfg.ap.beacon_interval=100;
      cfg.ap.authmode=WIFI_AUTH_WPA2_PSK;cfg.ap.pairwise_cipher=WIFI_CIPHER_TYPE_CCMP;
      if(esp_wifi_set_config(WIFI_IF_AP,&cfg)!=ESP_OK)return;
      wifi_config_t check{};
      if(esp_wifi_get_config(WIFI_IF_AP,&check)!=ESP_OK || check.ap.authmode!=WIFI_AUTH_WPA2_PSK ||
         memcmp(check.ap.password,linkPass,32)||memcmp(check.ap.ssid,"Pulse-Link",10)||check.ap.max_connection!=1)return;
    }
    if(!hotspot&&home.sta.ssid[0]&&esp_wifi_set_config(WIFI_IF_STA,&home)!=ESP_OK)return;
    if(esp_wifi_start()!=ESP_OK)return;
    started=true;esp_wifi_set_ps(WIFI_PS_NONE);retry=now;
    if(!hotspot)esp_wifi_connect();
  }
  void begin(){
    WiFi.setAutoReconnect(false);
    if(!WiFi.mode(WIFI_STA))return;
    sta=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");ap=esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    if(!sta||!ap||esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,event,this)!=ESP_OK ||
       esp_event_handler_register(IP_EVENT,IP_EVENT_STA_LOST_IP,event,this)!=ESP_OK)return;
    if(esp_wifi_get_config(WIFI_IF_STA,&home)!=ESP_OK)return;
    initialized=true;started=true;retry=millis();policy.reset(retry,false);
    esp_wifi_set_ps(WIFI_PS_NONE);esp_wifi_connect(); // saved STA NVS, never replace its credentials
  }
  void poll(bool client){
    uint32_t now=millis();if(now-pollAt<100u)return;pollAt=now;
    if(!initialized)return;
    if(!started){if(now-attempt>=10000u)switchTo(false,now);return;}
    const bool hotspot=policy.ap;
    esp_netif_t *net=hotspot?ap:sta;esp_netif_ip_info_t ip{};
    wifi_ap_record_t record{};
    const bool joined=hotspot||esp_wifi_sta_get_ap_info(&record)==ESP_OK;
    const bool up=joined&&esp_netif_is_netif_up(net)&&esp_netif_get_ip_info(net,&ip)==ESP_OK&&ip.ip.addr;
    if(hotspot){
      wifi_sta_list_t list{};occupied=esp_wifi_ap_get_sta_list(&list)!=ESP_OK||list.num>0;
      if(!up&&now-attempt>=12000u){switchTo(false,now);return;}
    }else if(!joined&&now-retry>=6500u){retry=now;esp_wifi_connect();}
    if(up!=ready){ready=up;++wifiChanges;}
    if(policy.switchRole(now,up,client,occupied)){switchTo(!hotspot,now);return;}
    if(!up){stopDiscovery();return;}
    if(!mdns && now-discovery>=2500u){discovery=now;mdns=MDNS.begin("bandmouse");if(!mdns)MDNS.end();}
  }
  void end(){ready=false;stopDiscovery();esp_wifi_stop();}
  void status(){Serial.printf("BM link=%s ready=%d associated=%d mdns=%d\n",policy.ap?"AP":"STA",ready,occupied,mdns);}
};
static PulseLinkManager pulseLink;
