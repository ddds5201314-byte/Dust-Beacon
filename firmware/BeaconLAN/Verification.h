#pragma once
#include <fcntl.h>
#include <errno.h>
// Explicit USB-only diagnostic. Checks the real HTTP server via its on-board socket.
// It does not verify RF reception on the user's phone. Never stores any frames.
static void localDiagnostic(bool jpeg){
  int sock=-1;
  if(service!=ESP_OK || (sock=socket(AF_INET,SOCK_STREAM,0))<0){Serial.println("BCAM SELF NO_SERVER");return;}
  struct timeval t={5,0};
  setsockopt(sock,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof(t));
  setsockopt(sock,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof(t));
  sockaddr_in a={};a.sin_family=AF_INET;a.sin_port=htons(80);a.sin_addr.s_addr=inet_addr("127.0.0.1");
  char req[230];
  int n=snprintf(req,sizeof(req),"%s HTTP/1.1\r\nHost: %s\r\nX-Beacon: local\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
     jpeg?"POST /api/frame":"GET /api/data",ipText);
  int flags=fcntl(sock,F_GETFL,0);
  if(flags<0 || fcntl(sock,F_SETFL,flags|O_NONBLOCK)!=0){
    close(sock);Serial.println("BCAM SELF NO_SOCKET");return;
  }
  bool okConnect=connect(sock,(sockaddr*)&a,sizeof(a))==0;
  if(!okConnect && errno==EINPROGRESS){
    fd_set f;FD_ZERO(&f);FD_SET(sock,&f);struct timeval waitFor={1,0};
    int err=0;socklen_t len=sizeof(err);
    okConnect=select(sock+1,nullptr,&f,nullptr,&waitFor)>0 &&
      getsockopt(sock,SOL_SOCKET,SO_ERROR,&err,&len)==0 && err==0;
  }
  if(!okConnect || fcntl(sock,F_SETFL,flags)!=0 || send(sock,req,n,0)!=n){
    close(sock);Serial.println("BCAM SELF NO_CONNECT");return;
  }
  char head[1200]={};
  int p=0;
  while(p<int(sizeof(head))-1 && recv(sock,head+p,1,0)==1){
    p++;
    if(p>=4 && !memcmp(head+p-4,"\r\n\r\n",4))break;
  }
  const char* len=strstr(head,"Content-Length:");
  int count=len?atoi(len+15):0;
  if(!strstr(head," 200 ") || count<=0 || count>250000){
    close(sock);Serial.printf("BCAM SELF HTTP_ERR %.12s\n",head);return;
  }
  int got=0;
  uint8_t b[400]={};
  uint8_t start[2]={},end[2]={};
  while(got<count){
    int m=recv(sock,b,std::min(count-got,int(sizeof(b)-1)),0);if(m<1)break;
    for(int i=0;i<m;i++){
      if(got<2)start[got]=b[i];
      end[0]=end[1];end[1]=b[i];++got;
    }
    if(!jpeg){b[m]=0;Serial.print((const char*)b);}
  }
  close(sock);
  bool ok=got==count && (!jpeg || (start[0]==255&&start[1]==216&&end[0]==255&&end[1]==217));
  if(!jpeg)Serial.println();
  Serial.printf("BCAM SELF %s %s %d\n",jpeg?"JPEG":"DATA",ok?"OK":"BAD",got);
}
