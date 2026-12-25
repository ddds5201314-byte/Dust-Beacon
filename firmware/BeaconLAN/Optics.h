#pragma once
#include <Arduino.h>
#include <atomic>
#include "esp_camera.h"
#include "img_converters.h"
// The original USB pinout, RGB565 mode and GC2145 JPEG encoder are preserved.
// One frame buffer avoids continuous DMA while the access point is active.
static std::atomic<bool> ready{false};
static std::atomic<uint16_t> pid{0};
static std::atomic<uint32_t> countFrames{0};
static uint32_t lastRequest=0;
static esp_err_t camError=ESP_OK;
static SemaphoreHandle_t camLock=nullptr;
static void stopCamera() {
  if (ready) esp_camera_deinit();
  ready = false;
}

static bool startCamera() {
  if (ready) return true;
  if (!psramFound()) { camError = ESP_ERR_NO_MEM; return false; }
  // V1.2 uses independent regulators. Do not write any PMIC registers.
  camera_config_t c = {};
  c.pin_pwdn = -1; c.pin_reset = -1;
  c.pin_xclk = 45; c.pin_sccb_sda = 1; c.pin_sccb_scl = 2;
  c.pin_d0 = 39; c.pin_d1 = 40; c.pin_d2 = 41; c.pin_d3 = 4;
  c.pin_d4 = 7; c.pin_d5 = 8; c.pin_d6 = 46; c.pin_d7 = 48;
  c.pin_vsync = 6; c.pin_href = 42; c.pin_pclk = 5;
  c.xclk_freq_hz = 20000000; c.ledc_timer = LEDC_TIMER_0;
  c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = PIXFORMAT_RGB565;
  c.frame_size = FRAMESIZE_QVGA;
  c.jpeg_quality = 14; c.fb_count = 1;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  camError = esp_camera_init(&c);
  if (camError != ESP_OK) return false;
  ready = true;
  sensor_t *s = esp_camera_sensor_get();
  pid = s ? s->id.PID : 0;
  for (int i=0; i<3; i++) {
    camera_fb_t *warm = esp_camera_fb_get();
    if (!warm) break;
    esp_camera_fb_return(warm);
  }
  return true;
}

static bool sendBytes(const uint8_t *bytes, size_t n) {
  uint32_t progress = millis();
  while (n) {
    size_t sent = Serial.write(bytes, n > 1024 ? 1024 : n);
    if (sent) {
      bytes += sent; n -= sent; progress = millis();
    } else if (millis() - progress > 1200) return false;
    else delay(1);
  }
  return true;
}


struct Snapshot {
  uint8_t* jpg=nullptr;
  size_t size=0;
  unsigned w=0,h=0,sensor=0,number=0;
  ~Snapshot(){free(jpg);}
  bool take(){
    if(!camLock || xSemaphoreTake(camLock,pdMS_TO_TICKS(350))!=pdTRUE)return false;
    bool valid=false;
    if(startCamera()){
      camera_fb_t *fb=esp_camera_fb_get();
      if(fb){
        w=fb->width;h=fb->height;sensor=pid.load();
        bool ok=frame2jpg(fb,79,&jpg,&size);
        esp_camera_fb_return(fb);
        valid=ok && jpg && size>4 && jpg[0]==0xff && jpg[1]==0xd8 &&
              jpg[size-2]==0xff && jpg[size-1]==0xd9;
        if(valid) number=++countFrames;
      } else stopCamera();
    }
    lastRequest=millis();
    xSemaphoreGive(camLock);
    return valid;
  }
};
static void usbFrame(){
  Snapshot s;
  if(!s.take()){Serial.printf("BCAM ERR CAPTURE 0x%x\n",(int)camError);return;}
  Serial.printf("BCAM FRAME %u %u %u %u %04X %u\n",s.number,unsigned(s.size),s.w,s.h,s.sensor,unsigned(millis()));
  if(sendBytes(s.jpg,s.size))Serial.write('\n');
}
static void releaseCamera(bool force=false){
  if(camLock && ready.load() && xSemaphoreTake(camLock,0)==pdTRUE){
    if(force || uint32_t(millis()-lastRequest)>3000)stopCamera();
    xSemaphoreGive(camLock);
  }
}
