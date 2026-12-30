"""Host build of the actual network lifecycle with deterministic SDK doubles."""
from pathlib import Path
from tempfile import TemporaryDirectory
from subprocess import run
src=r'''
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cassert>
uint32_t now=0,wifiChanges=0;uint32_t millis(){return now;}
using esp_event_base_t=int;
enum{ESP_OK,WIFI_EVENT,WIFI_EVENT_STA_DISCONNECTED,WIFI_EVENT_AP_STADISCONNECTED,WIFI_EVENT_AP_STOP,IP_EVENT,IP_EVENT_STA_LOST_IP,WIFI_STORAGE_RAM,WIFI_MODE_AP,WIFI_MODE_STA,WIFI_AUTH_WPA2_PSK,WIFI_CIPHER_TYPE_CCMP,WIFI_IF_AP,WIFI_IF_STA,WIFI_PS_NONE,WIFI_STA,ESP_EVENT_ANY_ID};
struct wifi_config_t {struct {char ssid[32],password[64];int ssid_len,channel,max_connection,beacon_interval,authmode,pairwise_cipher;}ap;struct {char ssid[32];}sta;} config{};
struct esp_netif_t{} sta,ap;
struct esp_netif_ip_info_t{struct{int addr;}ip;};struct wifi_ap_record_t{};struct wifi_sta_list_t{int num;};
bool joined=false,occupied=false,running=false,corrupt=false;int role=0,connections=0;
struct {void setAutoReconnect(bool b){assert(!b);}bool mode(int m){assert(m==WIFI_STA);role=WIFI_MODE_STA;running=true;return true;}}WiFi;
struct {bool up=false;bool begin(const char *host){assert(!strcmp(host,"bandmouse"));return up=true;}void end(){up=false;}}MDNS;
struct {int (*printf)(const char*,...)=std::printf;}Serial;
esp_netif_t* esp_netif_get_handle_from_ifkey(const char* k){return strstr(k,"STA")?&sta:&ap;}
int esp_event_handler_register(int,int,void(*)(void*,int,int32_t,void*),void*){return 0;}
int esp_wifi_stop(){running=joined=false;return 0;}
int esp_wifi_set_storage(int m){assert(!running&&m==WIFI_STORAGE_RAM);return 0;}
int esp_wifi_set_mode(int m){assert(!running&&(m==WIFI_MODE_AP||m==WIFI_MODE_STA));role=m;return 0;}
int esp_wifi_get_config(int f,wifi_config_t* c){if(f==WIFI_IF_STA)strcpy(c->sta.ssid,"fixture");else {*c=config;if(corrupt)c->ap.authmode=0;}return 0;}
int esp_wifi_set_config(int f,wifi_config_t* c){assert(!running);if(f==WIFI_IF_STA)assert(!strcmp(c->sta.ssid,"fixture"));else config=*c;return 0;}
int esp_wifi_start(){assert(!running);if(role==WIFI_MODE_AP)assert(!corrupt&&config.ap.authmode==WIFI_AUTH_WPA2_PSK&&strlen(config.ap.password)==32&&!strcmp(config.ap.ssid,"Pulse-Link")&&config.ap.max_connection==1);running=true;return 0;}
int esp_wifi_connect(){assert(role==WIFI_MODE_STA&&running);++connections;return 0;}
int esp_wifi_set_ps(int){return 0;}
int esp_wifi_sta_get_ap_info(wifi_ap_record_t*){return joined?0:1;}
bool esp_netif_is_netif_up(esp_netif_t* n){return running&&(role==WIFI_MODE_STA?n==&sta&&joined:n==&ap);}
int esp_netif_get_ip_info(esp_netif_t*,esp_netif_ip_info_t *ip){ip->ip.addr=1;return 0;}
int esp_wifi_ap_get_sta_list(wifi_sta_list_t*l){l->num=occupied;return 0;}
#include <Link.h>
void poll(uint32_t t,bool signedClient=false){now=t;pulseLink.poll(signedClient);}
int main(){
 auto &m=pulseLink;m.begin();poll(7000);assert(connections==2);poll(14900);assert(role==WIFI_MODE_STA);
 poll(15000);poll(15200);assert(role==WIFI_MODE_AP&&m.ready&&MDNS.up);
 occupied=true;poll(300000);assert(m.ready&&m.policy.ap);occupied=false;poll(479900);assert(m.policy.ap);
 poll(480000);assert(!m.policy.ap&&!MDNS.up&&!m.ready);joined=true;poll(485000,true);assert(m.ready&&MDNS.up);
 poll(610000,true);assert(!m.policy.ap);poll(669900);assert(!m.policy.ap);poll(670000);poll(671000);assert(m.policy.ap&&MDNS.up);
 m.end();assert(!MDNS.up&&!m.ready&&!running);now=0;m=PulseLinkManager{};m.begin();joined=true;poll(3000,true);assert(m.ready&&MDNS.up);
 joined=false;poll(3100);assert(!m.ready&&!MDNS.up);corrupt=true;poll(18000);assert(!running&&!m.started);poll(28000);assert(running&&role==WIFI_MODE_STA);
}
'''
with TemporaryDirectory() as tmp:
    d=Path(tmp);inc=Path(__file__).resolve().parent/'MouseBridge'
    for n in ['Link.h','Policy.h']:(d/n).write_bytes((inc/n).read_bytes())
    for n in ['esp_wifi.h','esp_event.h','esp_netif.h']:(d/n).touch()
    (d/'LocalPass.h').write_text('constexpr char linkPass[33]={' + ','.join(['65']*32) + '};')
    run(['c++','-std=c++17','-I',d,'-I',inc,'-x','c++','-','-o',d/'sim'],check=True,text=True,input=src)
    run([d/'sim'],check=True)
    print('PASS: simulated SDK lifecycle, protected AP only, no concurrent uplink, wake and fail-closed config')
