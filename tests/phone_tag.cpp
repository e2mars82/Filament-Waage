#include "../include/PhoneTag.h"
#include <assert.h>
#include <stdio.h>

int main(){
  uint8_t bytes[144]={};
  char out[156];
  const char *uri="https://192.168.1.7:8080/#nfc=UID-001abc";
  size_t n=PhoneTag::encode(bytes,uri);
  assert(n==strlen(uri) && bytes[6]==4 && bytes[n-1]==0xfe);
  for(size_t i=0;i<n-1;i++)assert(PhoneTag::decode(bytes,i,out)==0);
  assert(PhoneTag::decode(bytes,n,out)==1 && !strcmp(out,uri));
  memmove(bytes+5,bytes,n);
  memcpy(bytes,"\x01\x03\xa0\x0c\x34",5);
  assert(PhoneTag::decode(bytes,n+5,out)==1 && !strcmp(out,uri));
  bytes[6]=255;
  assert(PhoneTag::decode(bytes,n+5,out)==-1);
  char full[146];
  memset(full,'x',sizeof(full));memcpy(full,"https://",8);full[145]=0;
  assert(!PhoneTag::encode(bytes,full));
  full[144]=0;
  assert(PhoneTag::encode(bytes,full)==144);
  assert(PhoneTag::decode(bytes,144,out)==1 && !strcmp(out,full));
  assert(PhoneTag::encode(bytes,"http://example.local/#nfc=A")>0 && bytes[6]==3);
  puts("NDEF OK");
}
