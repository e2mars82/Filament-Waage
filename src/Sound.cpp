#include "App.h"
#ifdef HOSYOND
#include <ESP_I2S.h>

namespace {
I2SClass audio;
QueueHandle_t events=nullptr;
constexpr int rate=16000;
struct Pulse { uint16_t hz, ms; };
constexpr Pulse patterns[][4]={
  {{1550,22}},                            // Berührung
  {{880,55},{1320,85}},                   // NFC
  {{660,80},{660,80}},                    // Tara
  {{1040,50},{1560,60}},                  // Touch bereit
  {{660,70},{880,80},{1320,140}},         // Waage bereit
  {{520,120},{390,120},{260,210}}         // Fehler
};
static_assert(sizeof(patterns)/sizeof(patterns[0])==int(Cue::Error)+1);

// Kurze Ein- und Ausblendung gegen Knacken. Beide I2S-Kanäle identisch.
void pulse(Pulse p){
  int16_t samples[256];
  int length=p.ms*(rate/1000);
  for(int base=0;base<length+480;base+=128){
    int count=min(128,length+480-base);
    for(int i=0;i<count;++i){
      int t=base+i;
      float gain=max(0,min(64,min(t,length-t)))/64.f;
      samples[i*2]=samples[i*2+1]=int16_t(6800*gain*sinf(6.2831853f*p.hz*t/rate));
    }
    if(audio.write(reinterpret_cast<uint8_t*>(samples),count*4)!=size_t(count*4)){
      debugPrintln("[Audio] I2S-Ausgabe abgebrochen");
      return;
    }
  }
}
void player(void*){
  Cue cue;
  for(;;){
    if(xQueueReceive(events,&cue,portMAX_DELAY)==pdTRUE)
      for(auto p:patterns[int(cue)])if(p.ms)pulse(p);
  }
}
bool initCodec(){
  // ES8311, Slave, MCLK=256*Fs, Philips I2S 16 Bit, nur Wiedergabe.
  // Erst nach dem Power-on die Taktteiler setzen (4,096 MHz / 16 kHz).
  uint8_t addr=0;
  for(uint8_t candidate:{0x18,0x19}){
    auto readId=[candidate](uint8_t reg)->int{
      Wire.beginTransmission(candidate);
      Wire.write(reg);
      if(Wire.endTransmission(false)!=0 || Wire.requestFrom(candidate,size_t(1))!=1)return -1;
      return Wire.read();
    };
    int hi=readId(0xfd);
    if(hi>=0){
      int lo=readId(0xfe);
      debugPrintf("[Audio] I2C 0x%02X ID %02X%02X\n",candidate,hi,lo);
      if(hi==0x83 && lo==0x11){addr=candidate;break;}
    }
  }
  if(!addr){debugPrintln("[Audio] Kein ES8311 an 0x18/0x19");return false;}
  static constexpr uint8_t regs[][2]={
    {0,0x1f},{0,0},{0,0x80},{1,0x3f},{2,0},{3,0x10},{4,0x10},{5,0},
    {6,3},{7,0},{8,0xff},{9,0x0c},{10,0x0c},{0x0b,0},{0x0c,0},
    {0x0d,1},{0x0e,2},{0x12,0},{0x13,0x10},{0x31,0},
    {0x1c,0x6a},{0x37,8},{0x32,0xbf}
  };
  for(auto &reg:regs){
    Wire.beginTransmission(addr);
    Wire.write(reg,2);
    if(Wire.endTransmission()!=0){
      debugPrintf("[Audio] ES8311 Register 0x%02X nicht gesetzt\n",reg[0]);
      return false;
    }
    if(!reg[0])delay(20);
  }
  return true;
}
}
void startSound(){
  if(!ENABLE_SOUNDS)return;
  audio.setPins(AUDIO_BCLK,AUDIO_WS,AUDIO_DATA,-1,AUDIO_MCLK);
  if(!audio.begin(I2S_MODE_STD,rate,I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO) ||
     !initCodec()){
    debugPrintln("[Audio] I2S oder ES8311 nicht bereit");
    audio.end();
    return;
  }
  events=xQueueCreate(6,sizeof(Cue));
  if(!events || xTaskCreate(player,"Speaker",4096,nullptr,1,nullptr)!=pdPASS){
    debugPrintln("[Audio] Kein Speicher fuer Wiedergabe");
    if(events)vQueueDelete(events);
    events=nullptr;
    audio.end();
    return;
  }
  digitalWrite(AUDIO_ENABLE,LOW);
  delay(60);
  debugPrintf("[Audio] ES8311 bereit, I2S GPIO%d, Verstaerker GPIO%d aktiv\n",AUDIO_DATA,AUDIO_ENABLE);
}
void sound(Cue cue){
  if(events)xQueueSend(events,&cue,0);
}
#endif
