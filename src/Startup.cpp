#include "App.h"
#include "Startup.h"

extern bool localReadFailed;
#ifdef HOSYOND
bool panelReady=false;
#endif

namespace Startup {
namespace {
// Farben, Spulensymbol, Schriften und Animation des AMS-Terminals.
constexpr uint16_t bg=0x08E4,card=0x19EB,mint=0x56D7,white=0xFFFF,gray=0xB658,amber=0xFD88;
enum Row { Wifi, Nfc, Cell, Sd, Server, Count };
const char *const names[Count]={"WLAN","NFC","Wiegezelle","SD-Karte","Spulenwerk"};
uint16_t colors[Count]={};
bool wide;
int left,top,center;
int dot=-1;
bool online() { return WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())!=0; }

void text(const String &value,int x,int y,int font,uint16_t color,uint16_t background) {
  screen.setTextColor(color,background);
  screen.drawString(value,x,y,font);
}
void row(Row i,const String &value,uint16_t color) {
  int y=top+17+29*i;
  colors[i]=color;
  screen.fillCircle(left+15,y,5,color);
  screen.fillRect(left+121,y-10,174,21,card);
  text(value,left+207,y,2,color,card);
  debugPrintf("[START] %s: %s\n",names[i],value.c_str());
}
void footer(const String &value,uint16_t color=gray) {
  int y=top+169;
  screen.fillRect(left,y-10,304,21,bg);
  text(value,left+152,y,2,color,bg);
}
void animate() {
  int next=int((millis()/180)%5);
  if(dot==next)return;
  DisplayUpdate update;
  dot=next;
  for(int i=0;i<5;i++)screen.fillCircle(center-28+14*i,wide?247:274,3,i==dot?mint:card);
}
void wifiLine(bool configured) {
  if(online())row(Wifi,WiFi.localIP().toString(),mint);
  else if(wifiSetupMode)row(Wifi,"AP "+WiFi.softAPIP().toString(),amber);
  else row(Wifi,configured?"Verbinde ...":"Einrichtung",gray);
}
}

void begin() {
  wide=screen.width()>screen.height();
  left=wide?170:8;
  top=wide?78:291;
  center=wide?84:160;
  const int y=wide?134:115;
  screen.setTextSize(1);
  screen.setTextDatum(MC_DATUM);
  screen.fillScreen(bg);
  screen.fillCircle(center,y,67,card);
  for(int r:{54,49,44,39,34,29})screen.drawCircle(center,y,r,mint);
  screen.fillCircle(center,y,23,bg);
  screen.drawCircle(center,y,14,gray);
  screen.drawFastHLine(center,y+54,74,mint);
  screen.fillCircle(center+74,y+54,3,mint);
  text("SPULENWERK",wide?322:center,wide?29:216,4,white,bg);
  text("F I L A M E N T W A A G E",wide?322:center,wide?57:246,2,mint,bg);
  animate();
  screen.fillRoundRect(left,top,304,150,14,card);
  for(int i=0;i<Count;i++) {
    text(names[i],left+70,top+17+29*i,2,white,card);
    row(Row(i),"Pruefe ...",gray);
  }
  footer(String("v")+FIRMWARE_VERSION+"   Plattform leer lassen");
  // Erst nach dem vollständigen ersten Bild beleuchten.
  flushPanel();
  digitalWrite(PIN_TFT_BL,HIGH);
}

void checkHardwareAndWifi(bool configured) {
  const bool readerOk=nfcReady && nfcFieldIsOff();
  if(!ENABLE_PN532)row(Nfc,"Deaktiviert",gray);
  else row(Nfc,readerOk?"PN532 bereit":"PN532 Fehler",readerOk?mint:amber);
  if(!ENABLE_SD_CARD)row(Sd,"Deaktiviert",gray);
  else if(!sdReady)row(Sd,preferences.isKey("swLogin")?"Serverbetrieb":"Optional",gray);
  else if(localReadFailed)row(Sd,"Lesefehler",amber);
  else row(Sd,String("Bereit, ")+String(rolls.size())+" Rollen",mint);
  wifiLine(configured);
  bool wifiDone=!configured || online();
  bool cellDone=true;
  if(!ENABLE_HX711)row(Cell,"Deaktiviert",gray);
  else if(!sensorMutex)row(Cell,"Sensorfehler",amber);
  else if(!nfcFieldIsOff())row(Cell,"NFC-Feld unklar",amber);
  else if(!isfinite(hxCalibration) || fabsf(hxCalibration)<1)row(Cell,"Faktor pruefen",amber);
  else {
    row(Cell,"Pruefe HX711 ...",gray);
    cellDone=false;
  }

  // WLAN verbindet parallel. Keine NFC-Feldaktivierung während der ADC-Prüfung.
  const uint32_t start=millis();
  Samples samples;
  bool discarded=false;
  uint32_t last=0;
  while(!cellDone || !wifiDone) {
    const uint32_t elapsed=millis()-start;
    animate();
    if(!wifiDone && (online() || elapsed>=15000)){
      wifiDone=true;
      if(online())wifiLine(true);
      else row(Wifi,"Keine Verbindung",amber);
    }
    if(!cellDone) {
      if(elapsed>=HX711_AFTER_NFC_DELAY_MS+1800) {
        row(Cell,"Keine Messwerte",amber);
        cellDone=true;
      } else if(scale.is_ready() && (!samples.count || elapsed-last>=HX711_SAMPLE_INTERVAL_MS)) {
        long raw=scale.read();
        if(discarded && elapsed>=HX711_AFTER_NFC_DELAY_MS) {
          samples.add(raw);
          last=elapsed;
          if(samples.count==3) {
            cellDone=true;
            if(samples.valid()) {
              // Wie im Messbetrieb kommt die Tara aus genau einer Wandlung.
              scale.set_offset(samples.latest);
              sound(Cue::Tare);
              tareRequested.store(false);
              hxReady=true;
              row(Cell,"HX711 bereit",mint);
            } else row(Cell,samples.saturated?"Messbereich":"Signal pruefen",amber);
          }
        }
        discarded=true;
      }
    }
    delay(8);
  }
}

void finish() {
  const uint32_t start=millis();
  Link previous=Link::Checking;
  bool first=true;
  while(true) {
    const Link state=inventoryLink();
    if(first || state!=previous) {
      first=false;
      previous=state;
      wifiLine(true);
      switch(state) {
        case Link::Local: row(Server,"Lokal",gray); break;
        case Link::Invalid: row(Server,"Kopplung pruefen",amber); break;
        case Link::Offline: row(Server,"Kein WLAN",amber); break;
        case Link::Checking: row(Server,"Pruefe Kopplung ...",gray); break;
        case Link::Syncing: row(Server,"Lade Bestand ...",gray); break;
        case Link::Connected: row(Server,"Verbunden",mint); break;
        case Link::Conflict: row(Server,"Versionskonflikt",amber); break;
        case Link::Blocked: row(Server,"Gesperrt",amber); break;
        case Link::Failed: row(Server,"Verbindung pruefen",amber); break;
      }
    }
    if(state!=Link::Checking && state!=Link::Syncing)break;
    if(millis()-start>=9000) {
      row(Server,state==Link::Syncing?"Abgleich offen":"Keine Antwort",amber);
      break;
    }
    animate();
    delay(30);
  }
  bool warning=false;
#ifdef HOSYOND
  warning=!panelReady;
#endif
  for(auto color:colors)warning|=color==amber;
  footer(wifiSetupMode?"WLAN einrichten: FilamentScale":warning?"Hinweise in WebUI pruefen":"Waage bereit",warning?amber:mint);
#ifdef HOSYOND
  if(!panelReady)footer("Touch nicht erkannt",amber);
#endif
  flushPanel();
  sound(warning?Cue::Error:Cue::Ready);
  uint32_t shown=millis();
  while(millis()-shown<(warning?3200UL:1500UL)) {
    if(wifiSetupMode)dns.processNextRequest();
    animate();
    delay(20);
  }
  screen.setTextDatum(TL_DATUM);
  screen.setTextFont(1);
  screen.setTextSize(1);
}
}
