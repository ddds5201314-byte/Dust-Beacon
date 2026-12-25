#pragma once
#include <Preferences.h>
#include "bootloader_random.h"
#include "esp_random.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_mac.h"

// Local, WPA2 protected AP only. The password is generated on this device and
// retrieved on explicit request over USB. It is absent from the source and app binary.
static char ssid[28] = {};
static char wifiPass[19] = {};
static char ipText[20] = {};
static esp_netif_t *apNet = nullptr;
static bool loadKey() {
  Preferences store;
  if (!store.begin("dust-display",false)) return false;
  String saved=store.getString("ap-pass","");
  if(saved.length()==18) saved.toCharArray(wifiPass,sizeof(wifiPass));
  else {
    static const char symbols[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    static_assert(sizeof(symbols)==33,"alphabet");
    uint8_t bytes[18];
    // Before the camera or radio starts. No ADC or Wi-Fi is in use here.
    bootloader_random_enable();
    esp_fill_random(bytes,sizeof(bytes));
    bootloader_random_disable();
    for(size_t i=0;i<sizeof(bytes);++i)wifiPass[i]=symbols[bytes[i]&31];
    wifiPass[18]=0;
    if(store.putString("ap-pass",wifiPass)!=18) {store.end();return false;}
  }
  store.end(); return strlen(wifiPass)==18;
}
static esp_err_t startRadio(){
  if(!loadKey()) return ESP_FAIL;
  uint8_t mac[6];
  esp_err_t e=esp_read_mac(mac,ESP_MAC_WIFI_SOFTAP); if(e!=ESP_OK)return e;
  snprintf(ssid,sizeof(ssid),"DUST-%02X%02X",unsigned(mac[4]),unsigned(mac[5]));
  e=esp_netif_init(); if(e!=ESP_OK&&e!=ESP_ERR_INVALID_STATE)return e;
  e=esp_event_loop_create_default();if(e!=ESP_OK&&e!=ESP_ERR_INVALID_STATE)return e;
  apNet=esp_netif_create_default_wifi_ap();if(!apNet)return ESP_FAIL;
  wifi_init_config_t init=WIFI_INIT_CONFIG_DEFAULT();
  e=esp_wifi_init(&init); if(e!=ESP_OK)return e;
  e=esp_wifi_set_storage(WIFI_STORAGE_RAM); if(e!=ESP_OK)return e;
  e=esp_wifi_set_mode(WIFI_MODE_AP);if(e!=ESP_OK)return e;
  wifi_config_t cfg={};
  cfg.ap.ssid_len=strlen(ssid);
  memcpy(cfg.ap.ssid,ssid,strlen(ssid));
  memcpy(cfg.ap.password,wifiPass,strlen(wifiPass));
  cfg.ap.channel=6;
  cfg.ap.max_connection=2;
  cfg.ap.authmode=WIFI_AUTH_WPA2_PSK;
  cfg.ap.pairwise_cipher=WIFI_CIPHER_TYPE_CCMP;
  cfg.ap.pmf_cfg.capable=true;
  cfg.ap.beacon_interval=100;
  e=esp_wifi_set_config(WIFI_IF_AP,&cfg);if(e!=ESP_OK)return e;
  e=esp_wifi_start();if(e!=ESP_OK)return e;
  esp_netif_ip_info_t ip={};
  e=esp_netif_get_ip_info(apNet,&ip);
  if(e!=ESP_OK || !ip.ip.addr){esp_wifi_stop();return ESP_FAIL;}
  snprintf(ipText,sizeof(ipText),IPSTR,IP2STR(&ip.ip));
  return ESP_OK;
}
static int wifiCount(){
  wifi_sta_list_t stations={};
  return esp_wifi_ap_get_sta_list(&stations)==ESP_OK?int(stations.num):-1;
}
