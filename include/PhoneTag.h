#pragma once
#include <stdint.h>
#include <string.h>

namespace PhoneTag {
constexpr size_t capacity=144;

inline size_t encode(uint8_t *bytes,const char *url) {
  const bool https=strncmp(url,"https://",8)==0;
  if(!https && strncmp(url,"http://",7)!=0)return 0;
  const char *suffix=url+(https?8:7);
  size_t n=strlen(suffix);
  if(!n || n+8>capacity)return 0;
  uint8_t header[]={3,uint8_t(n+5),0xd1,1,uint8_t(n+1),'U',uint8_t(https?4:3)};
  memcpy(bytes,header,sizeof(header));
  memcpy(bytes+7,suffix,n);
  bytes[n+7]=0xfe;
  return n+8;
}

// 0 = noch eine Seite lesen, -1 = kein passender URI-Record, 1 = vollständig.
inline int decode(const uint8_t *bytes,size_t size,char *url) {
  if(size>capacity)return -1;
  size_t i=0;
  while(i<size){
    uint8_t type=bytes[i++];
    if(type==0)continue;
    if(type!=1 && type!=2 && type!=3)return -1;
    if(i==size)return 0;
    size_t n=bytes[i++];
    if(!n || i+n>capacity)return -1;
    if(i+n>size)return 0;
    if(type!=3){i+=n;continue;}
    const uint8_t *r=bytes+i;
    if(n<6 || r[0]!=0xd1 || r[1]!=1 || r[2]+4!=n || r[3]!='U' || r[4]>4)return -1;
    const char *prefix[]={"","http://www.","https://www.","http://","https://"};
    const size_t p=strlen(prefix[r[4]]);
    if(memchr(r+5,0,n-5))return -1;
    memcpy(url,prefix[r[4]],p);
    memcpy(url+p,r+5,n-5);
    url[p+n-5]=0;
    return 1;
  }
  return 0;
}
}
