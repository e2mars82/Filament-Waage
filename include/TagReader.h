#pragma once
#include "PhoneTag.h"

// Das Lesen der UID ist unabhängig vom Zugriff auf die NTAG-Nutzerseiten.
namespace TagReader {
enum class Format { Uid, UidOnly, Legacy, Phone, Incomplete };
struct Result {
  Format format;
  uint8_t failedPage;
  bool preserve;
};

template<class ReadPage>
Result read(ReadPage get, char *out) {
  uint8_t bytes[PhoneTag::capacity]={};
  out[0]=0;
  if(!get(4,bytes))return {Format::UidOnly,4,true};
  const bool fs1=!memcmp(bytes,"FS1:",4), fs2=!memcmp(bytes,"FS2|",4);
  const bool ndef=bytes[0]<=3 && (bytes[0] || bytes[1] || bytes[2] || bytes[3]);
  if(!fs1 && !fs2 && !ndef)return {Format::Uid,0,false};
  for(size_t n=4;n<=sizeof(bytes);n+=4) {
    const uint8_t page=3+n/4;
    if(n>4 && !get(page,bytes+n-4))return {Format::Incomplete,page,true};
    if(ndef) {
      int status=PhoneTag::decode(bytes,n,out);
      if(status==1)return {Format::Phone,0,true};
      if(status<0)return {Format::Uid,0,true};
    } else if(n>4) {
      for(size_t i=n-4;i<n;i++) {
        if(!bytes[i] || (fs2 && bytes[i]=='|')) {
          if(i==4 || (fs2 && !bytes[i]))return {Format::Incomplete,0,true};
          memcpy(out,bytes+4,i-4);
          out[i-4]=0;
          return {Format::Legacy,0,false};
        }
      }
    }
  }
  return {Format::Incomplete,0,true};
}

enum class Selection { Display, Create, Queue, Wait };
inline Selection select(bool known,bool writable,bool reliable) {
  if(known)return Selection::Display;
  if(!reliable)return Selection::Wait;
  return writable ? Selection::Create : Selection::Queue;
}
}
