#pragma once
#include <Arduino.h>
#include "BeaconWire.h"
#include "Telemetry.h"
#include "Optics.h"
#include "Radio.h"
#include "esp_http_server.h"
#include "Viewer.h"
#include "Router.h"
#include "lwip/sockets.h"
#if !ARDUINO_USB_MODE || !ARDUINO_USB_CDC_ON_BOOT
#error "Select Hardware CDC and JTAG, and enable USB CDC On Boot"
#endif

static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static DustSample latest;
static httpd_handle_t server=nullptr;
static esp_err_t service=ESP_FAIL;
static std::atomic<uint32_t> pages{0},statusReads{0},webImages{0};
static DustSample copyLatest(){
  portENTER_CRITICAL(&mux);
  DustSample copy=latest;
  portEXIT_CRITICAL(&mux);
  return copy;
}

// The only output to the large board is the original checked reply to D1,Q.
static void sensorTask(void*) {
  BeaconWire wire;
  DustSample current;
  for(;;){
    while(wire.readFrom(Serial0)){
      if(!current.update(wire.bytes,millis())){++wire.errors;continue;}
      current.errors=wire.errors;
      portENTER_CRITICAL(&mux);
      latest=current;
      portEXIT_CRITICAL(&mux);
      char response[110];
      snprintf(response,sizeof(response),"D1,A,%08X,%02X,%u,%04X,%u,%u",
        unsigned(current.seq),unsigned(BeaconWire::check(current.body)),
        unsigned(ready.load()),unsigned(pid.load()),unsigned(countFrames.load()),unsigned(current.total));
      BeaconWire::writeTo(Serial0,response);
    }
    if(current.errors!=wire.errors){
      current.errors=wire.errors;
      portENTER_CRITICAL(&mux);
      latest.errors=current.errors;
      portEXIT_CRITICAL(&mux);
    }
    delay(2);
  }
}

static bool goodRequest(httpd_req_t *r,bool api){
  if(routerMode){
    char key[60]={};
    return api && !r->content_len &&
      httpd_req_get_hdr_value_str(r,"X-Beacon",key,sizeof(key))==ESP_OK && !strcmp(key,sessionKey);
  }
  char host[40]={},expected[32]={};
  snprintf(expected,sizeof(expected),"%s:80",ipText);
  if(httpd_req_get_hdr_value_str(r,"Host",host,sizeof(host))!=ESP_OK ||
     (strcmp(host,ipText) && strcmp(host,expected)))return false;
  if(!api)return true;
  char header[18]={};
  return httpd_req_get_hdr_value_str(r,"X-Beacon",header,sizeof(header))==ESP_OK &&
         !strcmp(header,"local") && !r->content_len;
}
static esp_err_t reject(httpd_req_t *r){
  httpd_resp_set_status(r,"403 Forbidden");
  httpd_resp_set_type(r,"text/plain");
  httpd_resp_sendstr(r,"Local viewer only");
  return ESP_FAIL;
}
static void headers(httpd_req_t *r,const char *type){
  httpd_resp_set_type(r,type);
  httpd_resp_set_hdr(r,"Cache-Control","no-store, max-age=0");
  httpd_resp_set_hdr(r,"X-Content-Type-Options","nosniff");
  httpd_resp_set_hdr(r,"Referrer-Policy","no-referrer");
  httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
  httpd_resp_set_hdr(r,"Cross-Origin-Resource-Policy","same-origin");
}
static esp_err_t page(httpd_req_t *r){
  if(!goodRequest(r,false))return reject(r);
  headers(r,"text/html; charset=utf-8");
  httpd_resp_set_hdr(r,"Content-Security-Policy","default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; img-src blob: data:; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'");
  ++pages;
  return httpd_resp_send(r,VIEWER,sizeof(VIEWER)-1);
}
static esp_err_t readings(httpd_req_t *r){
  if(!goodRequest(r,true))return reject(r);
  headers(r,"application/json");
  char buf[360];
  auto d=copyLatest();
  int n=d.json(buf,sizeof(buf),millis(),ready.load(),countFrames.load());
  if(n<0 || n>=int(sizeof(buf)))return ESP_FAIL;
  ++statusReads;
  return httpd_resp_send(r,buf,n);
}
static esp_err_t snapshot(httpd_req_t *r){
  if(!goodRequest(r,true))return reject(r);
  Snapshot image;
  if(!image.take()){
    headers(r,"text/plain");
    httpd_resp_set_status(r,"503 Service Unavailable");
    return httpd_resp_sendstr(r,"Camera unavailable");
  }
  headers(r,"image/jpeg");
  esp_err_t result=httpd_resp_send(r,reinterpret_cast<const char*>(image.jpg),image.size);
  if(result==ESP_OK)++webImages;
  return result;
}
static esp_err_t install(const char *path,httpd_method_t method,esp_err_t(*handler)(httpd_req_t*)){
  httpd_uri_t u={};u.uri=path;u.method=method;u.handler=handler;
  return httpd_register_uri_handler(server,&u);
}
static esp_err_t runWeb(){
  if(routerMode){
    httpd_ssl_config_t s=HTTPD_SSL_CONFIG_DEFAULT();
    s.servercert=(const uint8_t*)cert; s.servercert_len=sizeof(cert);
    s.prvtkey_pem=(const uint8_t*)privateKey;s.prvtkey_len=sizeof(privateKey);
    s.httpd.max_open_sockets=2;
    s.httpd.lru_purge_enable=true;
    s.httpd.stack_size=12288;
    s.httpd.recv_wait_timeout=4;s.httpd.send_wait_timeout=4;
    esp_err_t e=httpd_ssl_start(&server,&s);if(e!=ESP_OK)return e;
    if((e=install("/api/data",HTTP_GET,readings))==ESP_OK &&
       (e=install("/api/frame",HTTP_POST,snapshot))==ESP_OK)return ESP_OK;
    httpd_ssl_stop(server);server=nullptr;
    return e;
  }
  httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
  cfg.max_req_hdr_len=3072;
  cfg.max_open_sockets=5;
  cfg.stack_size=10240;
  cfg.lru_purge_enable=true;
  cfg.send_wait_timeout=3;cfg.recv_wait_timeout=3;
  esp_err_t e=httpd_start(&server,&cfg);if(e!=ESP_OK)return e;
  if((e=install("/",HTTP_GET,page))==ESP_OK &&
     (e=install("/api/data",HTTP_GET,readings))==ESP_OK &&
     (e=install("/api/frame",HTTP_POST,snapshot))==ESP_OK)return ESP_OK;
  httpd_stop(server); server=nullptr;
  return e;
}

#include "Verification.h"
static void usbCommand(const char *in){
  if(!strcmp(in,"BCAM LAN")){
    statusRouter(service);
  } else if(!strncmp(in,"BCAM JOIN ",10)){
    profileCommand(in+10);
  } else if(!strcmp(in,"BCAM RESTORE AP")){
    profileCommand(nullptr);
  } else if(!strcmp(in,"BCAM INFO")){
    Serial.printf("BCAM INFO 1 S3 %u %s %04X %u\n",unsigned(ESP.getPsramSize()),
      ready.load()?"ACTIVE":"IDLE",unsigned(pid.load()),unsigned(countFrames.load()));
  } else if(!strcmp(in,"BCAM LINK")){
    auto d=copyLatest();
    Serial.printf("BCAM LINK 1 %u %u %u %s\n",unsigned(d.total),unsigned(d.errors),
      unsigned(d.received?millis()-d.at:0),d.body);
  } else if(!strcmp(in,"BCAM FRAME")){
    usbFrame();
  } else if(!strcmp(in,"BCAM STOP")){
    releaseCamera(true);
    Serial.println("BCAM STOPPED");
  } else if(!strcmp(in,"BCAM WIFI")){
    // Password is available only by explicit physical USB request. Never serve it over HTTP.
    if(!routerMode&&service==ESP_OK)Serial.printf("BCAM WIFI %s %s %s\n",ssid,wifiPass,ipText);
    else Serial.printf("BCAM WIFI ERR %x\n",int(service));
  } else if(!strcmp(in,"BCAM NET")){
    if(routerMode){statusRouter(service);return;}
    Serial.printf("BCAM NET %s %s %s connected=%d pages=%u data=%u jpg=%u free=%u err=%x\n",
       service==ESP_OK?"UP":"DOWN",ssid,ipText,service==ESP_OK?wifiCount():-1,
       unsigned(pages.load()),unsigned(statusReads.load()),unsigned(webImages.load()),
       unsigned(ESP.getFreeHeap()),int(service));
  } else if(!strcmp(in,"BCAM SELF")){
    if(!routerMode)localDiagnostic(false);
  } else if(!strcmp(in,"BCAM SELF JPG")){
    if(!routerMode)localDiagnostic(true);
  }
}
static void beginStation(){
  Serial.setTxBufferSize(4096);
  Serial.begin(115200);Serial.setTxTimeoutMs(800);
  Serial0.setRxBufferSize(1024);
  Serial0.begin(115200,SERIAL_8N1,44,43);
  Serial0.setDebugOutput(false);
  camLock=xSemaphoreCreateMutex();
  if(!camLock || xTaskCreate(sensorTask,"dust_uart",4608,nullptr,3,nullptr)!=pdPASS){
    service=ESP_ERR_NO_MEM;return;
  }
  service=beginRouter();
  if(service==ESP_OK){
    service=runWeb();
    if(service!=ESP_OK)esp_wifi_stop();
  }
}
static void runStation(){
  static char line[244]={};
  static size_t used=0;
  while(Serial.available()){
    int c=Serial.read();
    if(c=='\n'||c=='\r'){
      line[used]=0;
      if(used)usbCommand(line);
      memset(line,0,sizeof(line));
      used=0;
    } else if(c>=32 && c<127 && used<sizeof(line)-1)line[used++]=char(c);
    else used=0;
  }
  manageNetwork();releaseCamera();delay(2);
}
