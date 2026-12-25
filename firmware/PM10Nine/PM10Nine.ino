/*
  粉尘信标 | ESP32 EZBoard | SEN0460 + SEN0331 (SHT31)
  Arduino IDE 选 ESP32 Dev Module。使用 Wire 和 Adafruit NeoPixel 1.16.0。
  SDA = GPIO21，SCL = GPIO22。请先断电再接线，两块传感器可分别使用。
  串口 115200，每 2 秒读一次。V 详细收发（默认），T 中文简报，J 逐行 JSON。
  FIT0612  120 颗，IO13 控制。前 9 颗内按 PM10 移位，每次低亮 3 颗，每颗通道值之和不超过 8。
  黄灯上升点 50，红灯上升点 100，下降回差 5 µg/m³。仅桌面演示，不能当作防护或合规判断。
  从进线端起数。红 1–3，黄 4–6，绿 7–9。P 单次灯位预览，采样和网页保持真实数据。
  A 恢复自动，X 暂停熄灯，R 单灯自检后暂停。掉电后重新启动默认为自动。
  灯带不供电时请断电后断开其信号线。正式使用独立合规的 5V 供电、共地和逻辑转换。
  串口显示下发的命令，WS2812 无应答。仅取环境读数，未做湿度校正。摄像头 UART2 通讯。继电器仅限拔下雾化器外接电源后空载测试。

  https://github.com/DFRobot/DFRobot_AirQualitySensor
  https://wiki.dfrobot.com/sen0331/docs/21257
  https://sensirion.com/media/documents/213E6A3B/63A5A569/Datasheet_SHT3x_DIS.pdf
*/
#include <Arduino.h>
#include <Wire.h>
#include "BeaconWire.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "esp_system.h"
#include <Adafruit_NeoPixel.h>
#include "DustLamps.h"

constexpr int SDA_PIN = 21;
constexpr int SCL_PIN = 22;
constexpr uint32_t SAMPLE_MS = 2000;
constexpr uint8_t DUST_ADDR = 0x19;
constexpr uint8_t PM10_REG = 0x0F;  // 环境颗粒物质量浓度，µg/m³
constexpr uint8_t PM25_REG = 0x0D;

enum class State : uint8_t { OK, MISSING, IO_ERROR, CRC_ERROR, BUS_ERROR };

struct Sample {
  uint32_t ms = 0;
  uint16_t pm10 = 0, pm25 = 0;
  float tempC = 0, rh = 0;
  State dust = State::MISSING;
  State climate = State::MISSING;
};

bool jsonMode = false;
bool traceMode = true;
bool busReady = false;
uint32_t lastSample = 0;

constexpr uint8_t LED_PIN = 13;
constexpr uint16_t LED_COUNT = 120;
constexpr uint32_t STEP_MS = 1000;
static_assert(DustLamps::windowSize <= LED_COUNT, "Check physical strip length");
Adafruit_NeoPixel pixels(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
DustLamps::Bands bands;
bool ledReady = false, autoLamps = true;
uint8_t ledPhase=0, litCount=0, litFirst=0, litLast=0;
uint32_t stepStart=0;
const char *ledCommand="idle";
DustLamps::Hue currentHue=DustLamps::Hue::Dark;
constexpr uint32_t PREVIEW_STEP_MS=2500;
uint8_t previewStep=0;
uint32_t previewStart=0;

const char *lampMode() {
  if(!ledReady) return "init_failed";
  if(ledPhase) return "test";
  if(previewStep) return "preview";
  return autoLamps ? "auto" : "paused";
}

// 120 颗统一刷新。先清零整帧，再写当前组，严禁两组同时亮。
// 显示编号从 1 开始；熄灭时首尾编号均为 0。R 指令保留原首颗单灯自检。
void outputLamps(DustLamps::Hue hue,uint8_t number) {
  using namespace DustLamps;
  if(!ledReady){
    ledCommand="init_failed";litFirst=litLast=litCount=0;currentHue=Hue::Dark;return;
  }
  const bool single=(ledPhase!=0 && number==1);
  const uint8_t start=single?0:firstIndex(hue);
  RGB c=color(hue);
  if(hue==Hue::Dark || (!single && number!=DustLamps::count) ||
     unsigned(start)+number>windowSize || int(c.r)+c.g+c.b>channelBudget) {
    number=0;hue=Hue::Dark;c={0,0,0};
  }
  pixels.clear();
  for(uint8_t i=0;i<number;++i) pixels.setPixelColor(start+i,c.r,c.g,c.b);
  pixels.show();
  litCount=number;litFirst=number?start+1:0;litLast=number?start+number:0;
  currentHue=hue;ledCommand=DustLamps::name(hue);
  if(jsonMode){
    Serial.printf("{\"event\":\"led\",\"ms\":%lu,\"pin\":%u,\"mode\":\"%s\",\"command\":\"%s\",\"pixels\":%u,\"first\":%u,\"last\":%u,\"grb\":[%u,%u,%u],\"other_pixels\":%u,\"feedback\":null}\n",
      (unsigned long)millis(),unsigned(LED_PIN),lampMode(),ledCommand,unsigned(number),
      unsigned(litFirst),unsigned(litLast),unsigned(c.g),unsigned(c.r),unsigned(c.b),unsigned(LED_COUNT-number));
  } else {
    if(number) Serial.printf("灯带指令  IO13  %s  %s灯  第 %u–%u 颗  |  其余 %u 颗熄灭  |  无回传\n",
      lampMode(),DustLamps::zh(hue),unsigned(litFirst),unsigned(litLast),unsigned(LED_COUNT-number));
    else Serial.printf("灯带指令  IO13  %s  全部熄灭  |  无回传\n",lampMode());
    if(traceMode && number) Serial.printf("  发送 WS2812  前 %u 颗关闭  GRB %02X %02X %02X × %u  后 %u 颗关闭\n",
      unsigned(start),unsigned(c.g),unsigned(c.r),unsigned(c.b),unsigned(number),unsigned(LED_COUNT-litLast));
  }
}

void setLampMode(bool enabled) {
  previewStep=ledPhase=0;autoLamps=enabled;bands.reset();
  outputLamps(DustLamps::Hue::Dark,0);
  if(!jsonMode) Serial.println(enabled?"PM10 自动移位已恢复，等待新采样":"灯带已暂停，发送 A 恢复联动");
}
void sendLight(uint8_t phase) {
  using DustLamps::Hue;
  previewStep=0;autoLamps=false;bands.reset();
  ledPhase=(phase>=1 && phase<=3 && ledReady)?phase:0;
  const Hue seq[]={Hue::Dark,Hue::Red,Hue::Green,Hue::Blue};
  outputLamps(seq[ledPhase],ledPhase?1:0);
  stepStart=millis();
}

// 仅手动 P 指令临时预览。每档 2.5 秒，真实传感器仍更新，结束后立即重显真实档位。
// X 随时熄灭，采样失效或过期也终止预览。程序开机不演示。
void previewFrame(uint8_t step) {
  using DustLamps::Hue;
  const Hue seq[]={Hue::Dark,Hue::Green,Hue::Yellow,Hue::Red};
  previewStep=step;
  outputLamps(step?seq[step]:bands.level,DustLamps::count);
}
void startPreview(){
  if(!autoLamps || !ledReady || bands.level==DustLamps::Hue::Dark || bands.expired(millis())){
    if(!jsonMode)Serial.println("预览需要自动模式和有效的 PM10 读数");
    return;
  }
  if(!jsonMode)Serial.println("九格预览  绿 7–9 → 黄 4–6 → 红 1–3 → 恢复实时 PM10，传感器数据不变");
  previewStart=millis();previewFrame(1);
}
void serviceLight() {
  if(ledPhase && uint32_t(millis()-stepStart)>=STEP_MS)
    sendLight(ledPhase<3?ledPhase+1:0);
  if(!autoLamps)return;
  if(bands.expired(millis())){
    previewStep=0;bands.reset();outputLamps(DustLamps::Hue::Dark,0);
  }
  if(previewStep){
    const uint32_t idx=uint32_t(millis()-previewStart)/PREVIEW_STEP_MS;
    if(idx>=3)previewFrame(0);
    else if(idx+1!=previewStep)previewFrame(uint8_t(idx+1));
  }
}
void applySampleToLights(const Sample &s) {
  if(ledReady && autoLamps){
    const bool valid=s.dust==State::OK && uint32_t(millis()-s.ms)<DustLamps::staleMs;
    const auto hue=bands.update(valid,s.pm10,s.ms);
    if(hue==DustLamps::Hue::Dark)previewStep=0;
    if(!previewStep)outputLamps(hue,DustLamps::count);
  }
  if(!jsonMode){
    if(litCount)Serial.printf("FIT0612  IO13  模式 %s  |  最近指令 %s  |  %s灯 第 %u–%u 颗  |  灯带无回传\n",
        lampMode(),ledCommand,DustLamps::zh(currentHue),unsigned(litFirst),unsigned(litLast));
    else Serial.printf("FIT0612  IO13  模式 %s  |  最近指令 %s  |  全部熄灭  |  灯带无回传\n",
        lampMode(),ledCommand);
    if(autoLamps && s.dust!=State::OK)Serial.println("粉尘读数无效，灯带熄灭，恢复后自动继续");
  }
}

// 显示 Wire 实际发送的指令及返回码。地址是 7 位 I2C 地址。
void showBytes(const uint8_t *data, size_t count) {
  for (size_t i = 0; i < count; ++i)
    Serial.printf(" %02X", unsigned(data[i]));
}

uint8_t sendBytes(uint8_t address, const uint8_t *data, size_t count) {
  Wire.beginTransmission(address);
  for (size_t i = 0; i < count; ++i) Wire.write(data[i]);
  const uint8_t code = Wire.endTransmission();
  if (traceMode) {
    Serial.printf("  %s  0x%02X ", count ? "发送" : "探测", unsigned(address));
    showBytes(data, count);
    if (code == 0) Serial.print("  ACK 已应答\n");
    else if (code == 2) Serial.print("  NACK 无应答 (2)\n");
    else Serial.printf("  通信错误 (%u)\n", unsigned(code));
  }
  return code;
}

bool receiveBytes(uint8_t address, uint8_t *out, size_t count) {
  const size_t received = Wire.requestFrom(address, count);
  size_t n = 0;
  while (n < received && n < count) {
    const int b = Wire.read();
    if (b < 0) break;
    out[n++] = static_cast<uint8_t>(b);
  }
  if (traceMode) {
    Serial.printf("  接收  0x%02X ", unsigned(address));
    showBytes(out, n);
    Serial.printf("  (%u/%u 字节)\n", unsigned(n), unsigned(count));
  }
  return n == count && received == count;
}

uint16_t wordBE(const uint8_t *p) {
  return (uint16_t(p[0]) << 8) | p[1];
}

bool readPM(uint8_t reg, uint16_t &value) {
  if (sendBytes(DUST_ADDR, &reg, 1) != 0) return false;
  uint8_t bytes[2];
  if (!receiveBytes(DUST_ADDR, bytes, sizeof(bytes))) return false;
  value = wordBE(bytes);
  return value != 0xFFFF;  // 0 是有效值，不能拿来代表断线
}

State readDust(Sample &s) {
  const uint8_t code = sendBytes(DUST_ADDR, nullptr, 0);
  if (code) return code == 2 ? State::MISSING : State::IO_ERROR;
  if (!readPM(PM10_REG, s.pm10) || !readPM(PM25_REG, s.pm25))
    return State::IO_ERROR;
  return State::OK;
}

// SHT31 分别为温度、湿度提供一个 CRC-8 校验字节。
uint8_t shtCRC(const uint8_t *p) {
  uint8_t crc = 0xFF;
  for (int i = 0; i < 2; ++i) {
    crc ^= p[i];
    for (int j = 0; j < 8; ++j)
      crc = uint8_t((crc << 1) ^ ((crc & 0x80) ? 0x31 : 0));
  }
  return crc;
}

State readClimate(Sample &s) {
  uint8_t addr = 0x45;
  uint8_t code = sendBytes(addr, nullptr, 0);
  if (code == 2) {
    addr = 0x44;
    code = sendBytes(addr, nullptr, 0);
  }
  if (code) return code == 2 ? State::MISSING : State::IO_ERROR;
  const uint8_t cmd[] = {0x24, 0x00};  // 单次测量，高重复性，无时钟延展
  if (sendBytes(addr, cmd, sizeof(cmd)) != 0) return State::IO_ERROR;
  delay(20);
  uint8_t b[6];
  if (!receiveBytes(addr, b, sizeof(b))) return State::IO_ERROR;
  const bool tOK = shtCRC(b) == b[2], hOK = shtCRC(b + 3) == b[5];
  if (traceMode) Serial.printf("  校验  温度 %s  湿度 %s\n",
                              tOK ? "通过" : "失败", hOK ? "通过" : "失败");
  if (!tOK || !hOK) return State::CRC_ERROR;
  s.tempC = -45.0f + 175.0f * wordBE(b) / 65535.0f;
  s.rh = 100.0f * wordBE(b + 3) / 65535.0f;
  return State::OK;
}

const char *label(State state, bool json) {
  switch (state) {
    case State::OK:        return json ? "ok" : "正常";
    case State::MISSING:   return json ? "offline" : "未检测到";
    case State::IO_ERROR:  return json ? "read_error" : "读取失败";
    case State::CRC_ERROR: return json ? "crc_error" : "校验失败";
    default:               return json ? "bus_error" : "I2C 初始化失败";
  }
}

void printText(const Sample &s) {
  Serial.printf("[%lu s]  ", (unsigned long)(s.ms / 1000));
  if (s.dust == State::OK)
    Serial.printf("PM10 %u µg/m³  PM2.5 %u µg/m³", unsigned(s.pm10), unsigned(s.pm25));
  else
    Serial.printf("粉尘 SEN0460 %s", label(s.dust, false));
  if (s.climate == State::OK)
    Serial.printf("  |  温度 %.1f °C  湿度 %.1f %%RH\n", s.tempC, s.rh);
  else
    Serial.printf("  |  温湿度 SEN0331 %s\n", label(s.climate, false));
}

void printJSON(const Sample &s) {
  Serial.printf("{\"ms\":%lu,", (unsigned long)s.ms);
  if (s.dust == State::OK)
    Serial.printf("\"pm10\":%u,\"pm25\":%u,", unsigned(s.pm10), unsigned(s.pm25));
  else
    Serial.print("\"pm10\":null,\"pm25\":null,");
  if (s.climate == State::OK)
    Serial.printf("\"temp_c\":%.1f,\"rh_pct\":%.1f,", s.tempC, s.rh);
  else
    Serial.print("\"temp_c\":null,\"rh_pct\":null,");
  Serial.printf("\"led_command\":\"%s\",\"led_mode\":\"%s\",\"led_count\":%u,\"led_first\":%u,\"led_last\":%u,\"led_feedback\":null,",
                ledCommand,lampMode(),unsigned(litCount),unsigned(litFirst),unsigned(litLast));
  Serial.printf("\"sen0460\":\"%s\",\"sen0331\":\"%s\"}\n",
                label(s.dust, true), label(s.climate, true));
}


// The USB port stays independent of UART2. Only matching checked replies count as round trips.
static BeaconWire fromCam;
static uint32_t token=0, sentTime=0, okCount=0, failures=0, lastOK=0;
static bool awaiting=false;
static uint8_t requestCheck=0;

static void readCameraLink(){
  while(fromCam.readFrom(Serial2)){
    unsigned seq=0, echo=0, active=0, model=0, frames=0, remote=0;
    int consumed=0;
    if(sscanf(fromCam.bytes,"D1,A,%8X,%2X,%u,%4X,%u,%u%n",&seq,&echo,&active,&model,&frames,&remote,&consumed)!=6
       ||consumed<=0||fromCam.bytes[consumed]||!awaiting||seq!=token||echo!=requestCheck||active>1){
      ++fromCam.errors;continue;
    }
    awaiting=false; ++okCount; lastOK=millis();
    if(jsonMode)
      Serial.printf("{\"event\":\"cam_ack\",\"seq\":\"%08X\",\"active\":%u,\"pid\":\"%04X\",\"frames\":%u,\"s3_rx\":%u,\"rtt_ms\":%u,\"ok\":%u,\"timeout\":%u,\"bad\":%u}\n",
              seq,active,model,frames,remote,unsigned(lastOK-sentTime),unsigned(okCount),unsigned(failures),unsigned(fromCam.errors));
    else {
      if(traceMode)Serial.printf("  串口接收 IO26  @%s*%02X\n",fromCam.bytes,unsigned(BeaconWire::check(fromCam.bytes)));
      Serial.printf("  摄像头双向确认 %08X | %s | 累计 %u 帧 | 往返 %u ms | 正常 %u 次  超时 %u  异常 %u\n",
              seq,active?"预览中":"待机",frames,unsigned(lastOK-sentTime),unsigned(okCount),unsigned(failures),unsigned(fromCam.errors));
    }
  }
  if(awaiting && uint32_t(millis()-sentTime)>1650){
    awaiting=false;++failures;
    if(jsonMode)Serial.printf("{\"event\":\"cam_timeout\",\"seq\":\"%08X\"}\n",unsigned(token));
    else Serial.printf("  摄像头回复超时 %08X，保留独立传感器采样\n",unsigned(token));
  }
}
static void reportToCamera(const Sample &s){
  char body[100];
  ++token;
  snprintf(body,sizeof(body),"D1,Q,%08X,%d,%d,%d,%d",unsigned(token),
        s.dust==State::OK?int(s.pm10):-1,s.dust==State::OK?int(s.pm25):-1,
        s.climate==State::OK?int(lroundf(s.tempC*10)):-9999,
        s.climate==State::OK?int(lroundf(s.rh*10)):-1);
  requestCheck=BeaconWire::check(body);
  sentTime=millis();awaiting=true;
  BeaconWire::writeTo(Serial2,body);
  if(jsonMode)Serial.printf("{\"event\":\"cam_tx\",\"seq\":\"%08X\",\"data\":\"%s\",\"xor\":\"%02X\"}\n",unsigned(token),body,unsigned(requestCheck));
  else if(traceMode)Serial.printf("  串口发送 IO25  @%s*%02X\n",body,unsigned(requestCheck));
}

// Bench diagnostic only. Disconnect the atomizer wall adaptor throughout. No auto trigger.
// Never infer a relay contact state from the GPIO level. Only the operator can confirm the click.
static constexpr uint8_t TEST_PIN=27;
static constexpr uint32_t TEST_US=450000;
static esp_timer_handle_t cutOff=nullptr;
static volatile bool highNow=false;
static bool reportEnd=false, pulsed=false, armed=false;
static uint32_t challenge=0,armMs=0,highMs=0;
static char special[55];static unsigned specLen=0; static bool collecting=false;
static void endHigh(void*){
  gpio_set_level(GPIO_NUM_27,0);
  highNow=false;
}
static void initDiagnostic(){
  pinMode(TEST_PIN,INPUT); // no forced state until the explicit disconnected-load test
  esp_timer_create_args_t args={};
  args.callback=endHigh;args.name="bench_off";
  if(esp_timer_create(&args,&cutOff)!=ESP_OK)cutOff=nullptr;
}
static void specialCommand(const char *s) {
  if(!strcmp(s,"!STATUS")){
    Serial.printf("PAIR STATUS RX=%u TIMEOUT=%u BAD=%u IO27=%d PULSE=%u COUNT=%u\n",
                  unsigned(okCount),unsigned(failures),unsigned(fromCam.errors),digitalRead(TEST_PIN),unsigned(highNow),unsigned(pulsed));
    return;
  }
  if(!strcmp(s,"!LOAD_UNPLUGGED") && !pulsed && cutOff && !highNow &&
     okCount>=2 && uint32_t(millis()-lastOK)<3500 && !digitalRead(TEST_PIN)){
    armMs=millis();armed=true;challenge=esp_random();
    Serial.printf("BENCH READY %08X 8s\n",unsigned(challenge));return;
  }
  char match[34];snprintf(match,sizeof(match),"!DRY_ONCE %08X",unsigned(challenge));
  bool allow=armed && !pulsed && !highNow && cutOff && uint32_t(millis()-armMs)<8000 &&
             uint32_t(millis()-lastOK)<3500 && !strcmp(s,match) && !digitalRead(TEST_PIN);
  armed=false;
  if(!allow){Serial.println("BENCH LOCKED");return;}
  gpio_set_level(GPIO_NUM_27,0);
  pinMode(TEST_PIN,OUTPUT);
  digitalWrite(TEST_PIN,LOW);
  if(esp_timer_start_once(cutOff,TEST_US)!=ESP_OK){Serial.println("BENCH TIMER ERROR");return;}
  pulsed=true;reportEnd=true;highMs=millis();highNow=true;
  gpio_set_level(GPIO_NUM_27,1);
  Serial.println("BENCH IO27 HIGH 450ms NO_CONTACT_FEEDBACK");
}
static void handleSpecial(int c){
  if(c=='!'){collecting=true;specLen=0;}
  if(c=='\r'||c=='\n'){
    special[specLen]=0;collecting=false;
    specialCommand(special);specLen=0;
  } else if(specLen<sizeof(special)-1 && c>=32 && c<127)special[specLen++]=char(c);
  else {armed=false;specLen=0;collecting=false;}
}
static void serviceDiagnostic(){
  if(armed && uint32_t(millis()-armMs)>=8000)armed=false;
  if(highNow && uint32_t(millis()-highMs)>=465)endHigh(nullptr);
  if(reportEnd && !highNow){
    reportEnd=false;
    Serial.printf("BENCH IO27 LOW elapsed=%u ms NO_CONTACT_FEEDBACK\n",unsigned(millis()-highMs));
  }
}

void setup() {
  initDiagnostic();
  token=esp_random();
  Serial2.setRxBufferSize(1024);
  Serial2.begin(115200,SERIAL_8N1,26,25);
  Serial.begin(115200);
  ledReady = (pixels.numPixels() == LED_COUNT) && pixels.begin();
  if (!ledReady) ledCommand = "init_failed";
  else outputLamps(DustLamps::Hue::Dark,0);
  delay(1500);
  lastSample = millis() - SAMPLE_MS;  // 第一次进入 loop 即可读数
}

void loop() {
  serviceDiagnostic();readCameraLink();
  while (Serial.available() > 0) {
    const int c = Serial.read();
    if(collecting || c=='!'){handleSpecial(c);continue;}
    if (c == 'P' || c == 'p') startPreview();
    if (c == 'R' || c == 'r') sendLight(1);
    if (c == 'X' || c == 'x') setLampMode(false);
    if (c == 'A' || c == 'a') setLampMode(true);
    if (c == 'J' || c == 'j') { jsonMode = true; traceMode = false; }
    if (c == 'T' || c == 't') { jsonMode = false; traceMode = false; }
    if (c == 'V' || c == 'v') { jsonMode = false; traceMode = true; }
  }
  serviceLight();
  const uint32_t now = millis();
  if (now - lastSample < SAMPLE_MS) {
    delay(5);
    return;
  }
  lastSample = now;
  Sample s;   // 每轮重新采样。断线时不沿用上次的数值。
  s.ms = now;
  if (traceMode) Serial.printf("\n[%lu ms] 粉尘信标  |  I2C 21/22  |  V 详细  T 简报  J 数据  A 九格联动  P 预览三档  X 暂停熄灯  R 单灯自检\n",
                               (unsigned long)now);
  if (!busReady) {
    busReady = Wire.begin(SDA_PIN, SCL_PIN, 100000);
    if (busReady) Wire.setTimeOut(50);
  }
  if (busReady) {
    if (traceMode) Serial.print("SEN0460  粉尘  ·  0F 读 PM10   0D 读 PM2.5\n");
    s.dust = readDust(s);
    if (traceMode) Serial.print("SEN0331  温湿度  ·  查找 0x45 或 0x44\n");
    s.climate = readClimate(s);
  } else {
    s.dust = s.climate = State::BUS_ERROR;
  }
  applySampleToLights(s);
  if (jsonMode) printJSON(s);
  else printText(s);
  reportToCamera(s);
}

