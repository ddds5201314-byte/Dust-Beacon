#pragma once
#include <Arduino.h>
// 115200 8N1, @body*XX LF. XX is a two-character XOR for detecting line noise.
struct BeaconWire {
  char bytes[130] = {};
  unsigned used=0;
  bool inside=false;
  uint32_t errors=0;
  static uint8_t check(const char *s) {
    uint8_t x=0;
    while (*s) x^=(uint8_t)*s++;
    return x;
  }
  static void writeTo(HardwareSerial &port, const char *s) {
    port.printf("@%s*%02X\n", s, (unsigned)check(s));
  }
  bool readFrom(HardwareSerial &port) {
    for(int consumed=0;consumed<256 && port.available();++consumed) {
      int ch=port.read();
      if (ch=='@'){inside=true;used=0;continue;}
      if(!inside||ch=='\r')continue;
      if(ch=='\n'){
        inside=false;bytes[used]=0;
        if(used>=4 && bytes[used-3]=='*'){
          bytes[used-3]=0; char wanted[3];
          snprintf(wanted,sizeof(wanted),"%02X",(unsigned)check(bytes));
          if(!strcmp(wanted,bytes+used-2))return true;
        }
        ++errors; continue;
      }
      if(ch<32||ch>126||used>=sizeof(bytes)-1){inside=false;++errors;continue;}
      bytes[used++]=char(ch);
    }
    return false;
  }
};

