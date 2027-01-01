#pragma once
#include <stdint.h>
#include <stddef.h>

// NetworkClientSecure can return -1 while the next TLS record is in transit.
// Wait for data or a real disconnect instead of treating a gap as EOF.
template<class Source>
struct ResponseBody {
  Source &source;
  int length;
  static constexpr uint32_t idleLimit=4500,totalLimit=20000;
  uint32_t started,lastData;
  uint8_t buffer[512]={};
  size_t cursor=0,used=0,received=0;
  bool timedOut=false,closed=false;

  constexpr ResponseBody(Source &s,int size)
    :source(s),length(size),started(s.now()),lastData(started){}

  constexpr bool fill(){
    if(length>=0 && received>=size_t(length))return false;
    while(!timedOut && !closed){
      uint32_t now=source.now();
      if(now-started>=totalLimit || now-lastData>=idleLimit){
        timedOut=true;
        return false;
      }
      int available=source.available();
      if(available>0){
        size_t want=size_t(available);
        if(want>sizeof buffer)want=sizeof buffer;
        if(length>=0 && want>size_t(length)-received)want=size_t(length)-received;
        int n=source.read(buffer,want);
        if(n>0){
          lastData=source.now();
          cursor=0;used=size_t(n);received+=used;
          return true;
        }
      }
      if(!source.connected()){closed=true;return false;}
      source.pause();
    }
    return false;
  }
  constexpr int read(){
    if(cursor==used && !fill())return -1;
    return buffer[cursor++];
  }
  size_t readBytes(char *dst,size_t n){
    size_t i=0;
    for(;i<n;++i){
      int c=read();
      if(c<0)break;
      dst[i]=char(c);
    }
    return i;
  }
  constexpr bool complete(){
    // For a response without Content-Length, JSON framing is sufficient.
    while(cursor<used || (length>=0 && received<size_t(length))){
      int c=read();
      if(c!=' ' && c!='\n' && c!='\r' && c!='\t')return false;
    }
    return !timedOut && !closed;
  }
};
