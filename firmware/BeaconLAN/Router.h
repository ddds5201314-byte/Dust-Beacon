#pragma once
#include "esp_https_server.h"
#include "mdns.h"
#include "LocalIdentity.h"

static bool routerMode=false;
static esp_netif_t* sta=nullptr;
static std::atomic<bool> connected{false};
static std::atomic<int> lastReason{0};
static std::atomic<bool> attempt{false};
static uint32_t lastTry=0;
static bool dnsReady=false;
struct SavedNetwork { char name[33]; char password[65]; };
static int hexDigit(char c){
 if(c>='0' && c<='9')return c-'0';
 if(c>='a' && c<='f')return c-'a'+10;
 if(c>='A' && c<='F')return c-'A'+10;
 return -1;
}
static bool decode(const char *src,size_t n,char *dest,size_t cap){
 if(!n || n%2 || n/2>=cap)return false;
 for(size_t i=0;i<n;i+=2){
   int a=hexDigit(src[i]),b=hexDigit(src[i+1]);
   if(a<0||b<0||(!a&&!b))return false;
   dest[i/2]=char(a*16+b);
 }
 dest[n/2]=0;return true;
}
// Called only from the physical USB serial interface. No credentials in logs.
static bool setProfile(const char *arg){
 SavedNetwork cfg={};
 if(arg){
  const char *space=strchr(arg,' ');
  if(!space || !decode(arg,size_t(space-arg),cfg.name,sizeof(cfg.name)) ||
     !decode(space+1,strlen(space+1),cfg.password,sizeof(cfg.password)) ||
     strlen(cfg.password)<8 || strlen(cfg.password)>63)return false;
 }
 Preferences pref;
 if(!pref.begin("dust-router",false))return false;
 bool ok=arg?pref.putBytes("profile",&cfg,sizeof(cfg))==sizeof(cfg):
           (!pref.isKey("profile")||pref.remove("profile"));
 pref.end();memset(&cfg,0,sizeof(cfg));return ok;
}
static void wifiEvent(void*,esp_event_base_t base,int32_t id,void* data){
 if(base==WIFI_EVENT && id==WIFI_EVENT_STA_DISCONNECTED){
   connected=false;
   lastReason=static_cast<wifi_event_sta_disconnected_t*>(data)->reason;
   attempt=true;
 }else if(base==IP_EVENT && id==IP_EVENT_STA_GOT_IP){
   connected=true;attempt=false;lastReason=0;
 }else if(base==IP_EVENT && id==IP_EVENT_STA_LOST_IP){
   connected=false;attempt=true;
 }
}
static esp_err_t beginRouter(){
 Preferences pref;
 SavedNetwork saved={};
 if(pref.begin("dust-router",true)){
   if(pref.getBytesLength("profile")==sizeof(saved))routerMode=pref.getBytes("profile",&saved,sizeof(saved))==sizeof(saved);
   pref.end();
 }
 if(!routerMode)return startRadio();
 strcpy(ssid,"DUST-BEACON");strcpy(ipText,"0.0.0.0");
 esp_err_t e=esp_netif_init(); if(e!=ESP_OK&&e!=ESP_ERR_INVALID_STATE)return e;
 e=esp_event_loop_create_default(); if(e!=ESP_OK&&e!=ESP_ERR_INVALID_STATE)return e;
 sta=esp_netif_create_default_wifi_sta(); if(!sta)return ESP_FAIL;
 esp_netif_set_hostname(sta,"dust-beacon");
 wifi_init_config_t init=WIFI_INIT_CONFIG_DEFAULT();
 e=esp_wifi_init(&init); if(e!=ESP_OK)return e;
 e=esp_wifi_set_storage(WIFI_STORAGE_RAM); if(e!=ESP_OK)return e;
 e=esp_wifi_set_mode(WIFI_MODE_STA); if(e!=ESP_OK)return e;
 e=esp_event_handler_register(WIFI_EVENT,WIFI_EVENT_STA_DISCONNECTED,&wifiEvent,nullptr); if(e!=ESP_OK)return e;
 e=esp_event_handler_register(IP_EVENT,IP_EVENT_STA_GOT_IP,&wifiEvent,nullptr); if(e!=ESP_OK)return e;
 e=esp_event_handler_register(IP_EVENT,IP_EVENT_STA_LOST_IP,&wifiEvent,nullptr); if(e!=ESP_OK)return e;
 wifi_config_t cfg={};
 memcpy(cfg.sta.ssid,saved.name,32);memcpy(cfg.sta.password,saved.password,64);
 cfg.sta.threshold.authmode=WIFI_AUTH_WPA2_PSK;
 cfg.sta.pmf_cfg.capable=true;
 cfg.sta.sae_pwe_h2e=WPA3_SAE_PWE_BOTH;
 cfg.sta.scan_method=WIFI_ALL_CHANNEL_SCAN;
 e=esp_wifi_set_config(WIFI_IF_STA,&cfg);
 memset(&saved,0,sizeof(saved));memset(&cfg,0,sizeof(cfg));
 if(e!=ESP_OK)return e;
 e=esp_wifi_start(); if(e!=ESP_OK)return e;
 esp_wifi_set_ps(WIFI_PS_NONE);
 lastTry=millis();attempt=esp_wifi_connect()!=ESP_OK;
 return ESP_OK;
}
static void manageNetwork(){
 if(!routerMode || !sta)return;
 if(connected.load()){
   if(!dnsReady){
    if(mdns_init()==ESP_OK){
      mdns_hostname_set("dust-beacon");
      mdns_instance_name_set("Dust Beacon");
      mdns_service_add(nullptr,"_https","_tcp",443,nullptr,0);
    }
    dnsReady=true;
   }
 } else if(attempt.load()&&uint32_t(millis()-lastTry)>6000){
   lastTry=millis();attempt=false;
   if(esp_wifi_connect()!=ESP_OK)attempt=true;
 }
}
static void statusRouter(esp_err_t err){
 char ip[20]="0.0.0.0";
 if(connected.load()&&sta){
   esp_netif_ip_info_t info={};
   if(esp_netif_get_ip_info(sta,&info)==ESP_OK)snprintf(ip,sizeof(ip),IPSTR,IP2STR(&info.ip));
 }
 Serial.printf("BCAM LAN DEMO %s %s %d %d\n",!routerMode?"SETUP":connected.load()?"ONLINE":"JOINING",
     ip,lastReason.load(),(int)err);
}
static void profileCommand(const char *value){
 if(!setProfile(value)){Serial.println("BCAM PROFILE ERROR");return;}
 Serial.println("BCAM PROFILE OK");
 Serial.flush();delay(250);ESP.restart();
}
