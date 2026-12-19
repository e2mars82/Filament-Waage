#include "../include/TagReader.h"
#include <assert.h>
#include <stdio.h>
using namespace TagReader;

int main(){
  uint8_t bytes[144]={};
  char out[156];
  int fail=0;
  auto page=[&](uint8_t p,uint8_t *dst){
    assert(p>=4 && p<=39);
    if(p==fail)return false;
    memcpy(dst,bytes+(p-4)*4,4);
    return true;
  };
  assert(read(page,out).format==Format::Uid);
  fail=4;
  assert(read(page,out).format==Format::UidOnly);
  fail=0;
  strcpy((char*)bytes,"FS1:UID-00ab");
  assert(read(page,out).format==Format::Legacy && !strcmp(out,"UID-00ab"));
  strcpy((char*)bytes,"FS2|UID-0145|33.0|#122635|PLA|Firma");
  assert(read(page,out).format==Format::Legacy && !strcmp(out,"UID-0145"));
  fail=5;
  assert(read(page,out).format==Format::Incomplete);
  const char *url="https://spulenwerk.local/#nfc=UID-00ab";
  PhoneTag::encode(bytes,url);
  assert(read(page,out).format==Format::Incomplete);
  fail=0;
  assert(read(page,out).format==Format::Phone && !strcmp(out,url));
  assert(TagReader::select(true,false,true)==Selection::Display);
  assert(TagReader::select(false,false,true)==Selection::Queue);
  assert(TagReader::select(false,true,true)==Selection::Create);
  assert(TagReader::select(false,true,false)==Selection::Wait);
  puts("OK: UID, FS1, FS2, NDEF, Lesefehler, Bestandssperre");
}
