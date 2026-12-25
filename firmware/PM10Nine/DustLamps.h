#pragma once
#include <stdint.h>

// 桌面演示分档。输入为 SEN0460 的环境 PM10（µg/m³）。
// 这些瞬时分档不能用于判断职业暴露、环保达标或是否需要佩戴防护用品。
namespace DustLamps {
constexpr uint8_t count = 3;
constexpr uint16_t yellowAt = 50, redAt = 100, hysteresis = 5;
constexpr uint8_t channelBudget = 8;  // 每颗 R + G + B 的最大值，非电流测量
constexpr uint32_t staleMs = 5000;
static_assert(count <= 3 && channelBudget <= 8, "Keep the three-pixel bench limit");
static_assert(yellowAt > hysteresis && redAt > yellowAt + hysteresis, "Invalid demo bands");

enum class Hue : uint8_t { Dark, Green, Yellow, Red, Blue };
// 固定从灯带数据输入端开始数，第 1 颗装在顶部。下列位置为 0 起始的下标。
constexpr uint8_t firstRed=0;
constexpr uint8_t firstYellow=firstRed+count;
constexpr uint8_t firstGreen=firstYellow+count;
constexpr uint8_t windowSize=firstGreen+count;
static_assert(firstRed==0 && firstYellow==3 && firstGreen==6 &&
              count==3 && windowSize==9, "Three adjacent groups covering pixels 1-9");
inline uint8_t firstIndex(Hue hue) {
  switch(hue) {
    case Hue::Red: return firstRed;        // 第 1–3 颗
    case Hue::Yellow: return firstYellow; // 第 4–6 颗
    case Hue::Green: return firstGreen;   // 第 7–9 颗
    default: return windowSize;          // 禁止蓝色或关灯状态误入三灯模式
  }
}
struct RGB { uint8_t r,g,b; };
inline RGB color(Hue h) {
  switch(h) {
    case Hue::Green: return {0,8,0};
    case Hue::Yellow:return {5,3,0};
    case Hue::Red:   return {8,0,0};
    case Hue::Blue:  return {0,0,8};  // 仅保留旧版首灯自检
    default:         return {0,0,0};
  }
}
inline const char *name(Hue h) {
  switch(h) {
    case Hue::Green:return "green";
    case Hue::Yellow:return "yellow";
    case Hue::Red:return "red";
    case Hue::Blue:return "blue";
    default:return "off";
  }
}
inline const char *zh(Hue h) {
  switch(h) {
    case Hue::Green:return "绿";
    case Hue::Yellow:return "黄";
    case Hue::Red:return "红";
    case Hue::Blue:return "蓝";
    default:return "熄灭";
  }
}
struct Bands {
  Hue level = Hue::Dark;
  uint32_t lastGood = 0;
  void reset(){ level=Hue::Dark; lastGood=0; }
  bool expired(uint32_t t) const {
    return level!=Hue::Dark && uint32_t(t-lastGood)>=staleMs;
  }
  Hue update(bool valid,uint16_t pm,uint32_t t) {
    if (!valid || pm==0xffff) {reset(); return level;}
    if (expired(t)) reset();
    lastGood=t;
    // 上升立即换挡，下降时留 5 µg/m³ 余量，避免临界值附近来回跳色。
    if (pm>=redAt || (level==Hue::Red && pm>=redAt-hysteresis)) level=Hue::Red;
    else if (pm>=yellowAt ||
             ((level==Hue::Yellow || level==Hue::Red) && pm>=yellowAt-hysteresis))
      level=Hue::Yellow;
    else level=Hue::Green;
    return level;
  }
};
} // namespace DustLamps
