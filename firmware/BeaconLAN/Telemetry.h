#pragma once
#include <stdio.h>
#include <stdint.h>
#include <string.h>

// Old D1,Q format. Readings are always passed through; no fabricated values.
struct DustSample {
  uint32_t seq=0, at=0, total=0, errors=0;
  int pm10=-1, pm25=-1, temp=-9999, rh=-1;
  char body[130]="NO_DATA";
  bool received=false;
  bool update(const char *in, uint32_t now) {
    unsigned id=0; int a=0,b=0,c=0,d=0,consumed=0;
    if(sscanf(in,"D1,Q,%8X,%d,%d,%d,%d%n",&id,&a,&b,&c,&d,&consumed)!=5 ||
       consumed<=0 || in[consumed] || a< -1 || b< -1 || a>65535 || b>65535 ||
       (c!=-9999 && (c< -500 || c>1500)) || d< -1 || d>1000) return false;
    pm10=a; pm25=b; temp=c; rh=d; seq=id; ++total; at=now; received=true;
    snprintf(body,sizeof(body),"%s",in);
    return true;
  }
  int json(char *buf,size_t cap,uint32_t now,bool camera,uint32_t frames) const {
    const uint32_t age=now-at;
    bool live=received && age<=6000;
    char a[14]="null",b[14]="null",c[14]="null",d[14]="null",ageStr[15]="null";
    if(received)snprintf(ageStr,sizeof(ageStr),"%u",unsigned(age));
    if(live && pm10>=0)snprintf(a,sizeof(a),"%d",pm10);
    if(live && pm25>=0)snprintf(b,sizeof(b),"%d",pm25);
    if(live && temp!=-9999)snprintf(c,sizeof(c),"%.1f",double(temp)/10);
    if(live && rh>=0)snprintf(d,sizeof(d),"%.1f",double(rh)/10);
    return snprintf(buf,cap,
      "{\"link\":\"%s\",\"seq\":\"%08X\",\"age_ms\":%s,\"pm10\":%s,\"pm25\":%s,"
      "\"temp_c\":%s,\"rh_pct\":%s,\"rx\":%u,\"errors\":%u,\"camera\":%s,\"frames\":%u}",
      !received?"waiting":live?"live":"stale",unsigned(seq),ageStr,a,b,c,d,
      unsigned(total),unsigned(errors),camera?"true":"false",unsigned(frames));
  }
};
