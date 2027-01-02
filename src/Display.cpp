#include "App.h"

float batteryVoltage()  {
  return analogReadMilliVolts(PIN_BATTERY_ADC) * BATTERY_DIVIDER_FACTOR / 1000.0F;
}
int batteryPercent()  {
  return constrain((int)((batteryVoltage()-3.20F)*100.0F/1.00F),0,100);
}
void drawBattery(int x,int y)  {
  int p=batteryPercent(),w=22;
  screen.drawRect(x,y,w,10,C_TEXT);
  screen.fillRect(x+w,y+3,2,4,C_TEXT);
  screen.fillRect(x+1,y+1,(w-2)*p/100,8,p<20?C_RED:C_GREEN);
}
uint16_t color565(const String &hex) {
  if(hex.length()!=7 || hex[0]!='#')return C_BLUE;
  uint32_t rgb=strtoul(hex.c_str()+1,nullptr,16);
  return ((rgb>>19)&0x1F)<<11 | ((rgb>>10)&0x3F)<<5 | ((rgb>>3)&0x1F);
}
// Herstellersequenz aus LCDWIKI ST7796_Init.txt. Der ST7796U benötigt diese
// Power-, Gamma- und Command-Set-Konfiguration zusätzlich zur Standardinitialisierung.
#ifndef HOSYOND
void lcdCommand(uint8_t command, const uint8_t *data, size_t length)  {
  SPI.beginTransaction(SPISettings(40000000,MSBFIRST,SPI_MODE0));
  digitalWrite(PIN_TFT_CS,LOW);
  digitalWrite(PIN_TFT_DC,LOW);
  SPI.transfer(command);
  if(length) {
    digitalWrite(PIN_TFT_DC,HIGH);
    SPI.writeBytes(data,length);
  }
  digitalWrite(PIN_TFT_CS,HIGH);
  SPI.endTransaction();
}
void initSt7796u()  {
  const uint8_t d36[]= {
    0x48
  },d3a[]= {
    0x55
  },df0c3[]= {
    0xC3
  },df096[]= {
    0x96
  },db4[]= {
    0x01
  },db7[]= {
    0xC6
  };
  const uint8_t dc0[]= {
    0x80,0x45
  },dc1[]= {
    0x13
  },dc2[]= {
    0xA7
  },dc5[]= {
    0x20
  };
  const uint8_t de8[]= {
    0x40,0x8A,0x00,0x00,0x29,0x19,0xA5,0x33
  };
  const uint8_t de0[]= {
    0xD0,0x08,0x0F,0x06,0x06,0x33,0x30,0x33,0x47,0x17,0x13,0x13,0x2B,0x31
  };
  const uint8_t de1[]= {
    0xD0,0x0A,0x11,0x0B,0x09,0x07,0x2F,0x33,0x47,0x38,0x15,0x16,0x2C,0x32
  };
  const uint8_t df03c[]= {
    0x3C
  },df069[]= {
    0x69
  };
  lcdCommand(0x11);
  delay(120);
  lcdCommand(0x36,d36,1);
  lcdCommand(0x3A,d3a,1);
  lcdCommand(0xF0,df0c3,1);
  lcdCommand(0xF0,df096,1);
  lcdCommand(0xB4,db4,1);
  lcdCommand(0xB7,db7,1);
  lcdCommand(0xC0,dc0,2);
  lcdCommand(0xC1,dc1,1);
  lcdCommand(0xC2,dc2,1);
  lcdCommand(0xC5,dc5,1);
  lcdCommand(0xE8,de8,8);
  lcdCommand(0xE0,de0,14);
  lcdCommand(0xE1,de1,14);
  lcdCommand(0xF0,df03c,1);
  lcdCommand(0xF0,df069,1);
  delay(120);
  lcdCommand(0x29);
}
#endif
void label(const String &text, int x, int y, uint16_t color)  {
  screen.setTextSize(1);
  screen.setTextColor(color);
  screen.setCursor(x,y);
  screen.print(text);
}
void button(int x,int y,int w,int h,const String &text,uint16_t color)  {
  screen.fillRoundRect(x,y,w,h,11,color);
  screen.setTextSize(1);
  screen.setTextDatum(MC_DATUM);
  screen.setTextColor(color==C_GREEN?C_BG:color==C_PRESSED?C_MUTED:C_TEXT);
  screen.drawString(text,x+w/2,y+h/2,screen.textWidth(text,4)<=w-12?4:2);
  screen.setTextDatum(TL_DATUM);
  screen.setTextFont(1);
}
void buttonPressed(int x,int y,int w,int h,const String &text) {
  button(x,y,w,h,text,C_PRESSED);
#ifdef HOSYOND
  updateRows(y,y+h);
  servicePanel();
#else
  flushPanel();
  delay(60);
#endif
}
// Einheitliche Gewichtsformatierung für WebUI und LCD: 0 oder 1 Nachkommastelle
// wird in den Einstellungen gewählt; auf dem LCD wird das deutsche Komma genutzt.
String formatWeightLcd(float value) {
  // Verhindert -0 bzw. -0,0 durch minimale Messabweichungen um den Nullpunkt.
  if(fabsf(value)<(weightDecimals?0.05F:0.5F))value=0.0F;
  String text(value,static_cast<unsigned int>(weightDecimals));
  text.replace(".",",");
  return text;
}
namespace {
size_t spoolOffset=0;
bool pairingOpen=false;
bool drawnWritable=false,drawnSample=false;
String pairNotice;

// Gleiche Geometrie für Darstellung und Berührung, auch in den Zwischenräumen.
struct Tile {
  int x,y;
  int w=146,h=55;
  bool hit(int px,int py)const{return px>=x && px<x+w && py>=y && py<y+h;}
  void show(const String &title,uint16_t color)const{button(x,y,w,h,title,color);}
  void press(const String &title)const{buttonPressed(x,y,w,h,title);}
};
constexpr Tile zeroTile{10,334}, weighTile{164,334}, spoolTile{10,397}, modeTile{164,397};

constexpr Tile terminal{10,397}, scaleAction{164,334,146,118}, spoolChoice{181,200,121,49};

void linkIcon(){
  bool paired=serverMode();
  auto color=paired?(scaleServerOnline()?C_GREEN:C_ORANGE):C_MUTED;
  // Zwei Kettenglieder mit gemeinsamem Steg bei aktiver Kopplung.
  screen.fillRect(169,6,36,26,C_HEADER);
  int gap=paired?0:5;
  for(int i=0;i<2;++i){
    screen.drawRoundRect(173-gap+i,13+i,17-2*i,12-2*i,6-i,color);
    screen.drawRoundRect(184+gap+i,13+i,17-2*i,12-2*i,6-i,color);
  }
  if(paired){
    screen.fillRect(182,16,10,6,C_HEADER);
    screen.fillRoundRect(180,18,14,2,1,color);
  }
}
void spoolIcon(int x,int y,uint16_t color){
  screen.fillCircle(x,y,13,color);
  screen.drawCircle(x,y,13,C_MUTED);
  screen.drawCircle(x,y,9,C_BG);
  screen.fillCircle(x,y,5,C_BG);
  screen.drawFastHLine(x,y+12,17,color);
}
void pairPage(){
  screen.fillScreen(C_BG);
  screen.setTextSize(1);
  screen.setTextDatum(MC_DATUM);
  screen.setTextColor(C_GREEN);
  screen.drawString("Spulenwerk",160,44,4);
  screen.fillRoundRect(10,84,300,222,14,C_PANEL);
  screen.setTextColor(C_TEXT);
  if(serverMode()){
    screen.drawString("Waage und AMS gekoppelt",160,136,2);
    screen.setTextColor(scaleServerOnline()?C_GREEN:C_ORANGE);
    screen.drawString(!WiFi.isConnected()?"WLAN offline":!scaleServerOnline()?"Server nicht erreichbar":inventoryWritable()?"Bestand bereit":"Bestand nicht beschreibbar",160,185,2);
    screen.setTextColor(C_MUTED);
    screen.drawString(usesCard()?"Spulenwerk + SD":"Spulenwerk ohne SD",160,235,2);
    screen.setTextDatum(TL_DATUM);
    spoolTile.show("Zur Waage",C_PANEL);
    return;
  }
  screen.drawString("Waage und AMS verbinden",160,116,2);
  screen.drawString("1. Plattform leeren",160,160,2);
  screen.drawString("2. Koppeln und neu starten",160,194,2);
  screen.drawString("3. In Spulenwerk unter Filamentwaagen",160,228,2);
  screen.drawString("die PIN vom Display eingeben",160,251,2);
  screen.setTextColor(C_MUTED);
  screen.drawString(sdReady?"SD-Bestand wird abgeglichen":"Serverbetrieb ohne SD-Karte",160,331,2);
  screen.setTextColor(C_ORANGE);
  screen.drawString(pairNotice,160,364,2);
  screen.setTextDatum(TL_DATUM);
  spoolTile.show("Abbrechen",C_PANEL);
  modeTile.show("Koppeln",C_GREEN);
}
}

static void renderScaleMonitor();

void draw()  {
  if(Ams::active()){Ams::paint();return;}
  #ifdef HOSYOND
  if(Ams::scaleGestureActive())return;
  #endif
  DisplayUpdate update;
  if(pairingOpen && touchCalStep>=4){pairPage();return;}
  if(spoolMenu) {
    screen.fillScreen(C_BG);
    screen.setTextSize(2);screen.setTextColor(C_TEXT);
    screen.setCursor(12,21);screen.print("Spulenart");
    screen.setTextSize(1);screen.setTextColor(C_MUTED);
    screen.setCursor(12,50);screen.print("Leergewicht vom Gesamtgewicht abziehen");
    if(spoolOffset>=spoolTypes.size())spoolOffset=0;
    for(size_t i=spoolOffset;i<spoolTypes.size()&&i<spoolOffset+6;i++){
      int bx=10+(i%2)*154,by=76+((i-spoolOffset)/2)*82;
      screen.fillRoundRect(bx,by,146,74,11,C_PANEL);
      screen.setTextSize(2);screen.setTextColor(C_TEXT);
      screen.setCursor(bx+9,by+14);screen.print(spoolTypes[i].name.substring(0,10));
      screen.setTextSize(1);screen.setTextColor(C_GREEN);
      screen.setCursor(bx+10,by+48);screen.printf("%.0f g",spoolTypes[i].weight);
    }
    zeroTile.show("Vorherige",spoolOffset?C_BLUE:C_PRESSED);
    weighTile.show("Weitere",spoolOffset+6<spoolTypes.size()?C_BLUE:C_PRESSED);
    spoolTile.show("Abbrechen",C_PANEL);
    screen.setTextColor(C_MUTED);screen.setCursor(204,421);
    screen.printf("Seite %u / %u",unsigned(spoolOffset/6+1),unsigned((spoolTypes.size()+5)/6));
    return;
  }
  if(touchCalStep<4)  {
    screen.fillScreen(C_BG);
    screen.setTextColor(C_TEXT);
    screen.setTextSize(2);
    screen.setCursor(18,175);
    screen.print("Touch kalibrieren");
    screen.setTextSize(1);
    screen.setCursor(18,205);
    screen.print("Bitte das Fadenkreuz beruehren");
    int x=TOUCH_CAL_X[touchCalStep],y=TOUCH_CAL_Y[touchCalStep];
    screen.drawCircle(x,y,18,C_ORANGE);
    screen.drawFastHLine(x-25,y,51,C_ORANGE);
    screen.drawFastVLine(x,y-25,51,C_ORANGE);
    screen.setCursor(18,230);
    screen.printf("Punkt %d von 4",touchCalStep+1);
    return;
  }
  renderScaleMonitor();
}

// Render the scale monitor without committing a mode change or LCD transfer.
static void renderScaleMonitor(){
  screen.fillScreen(C_BG);
  screen.fillRect(0,0,320,36,C_HEADER);
  screen.setTextColor(C_TEXT);
  screen.setTextSize(2);
  spoolIcon(23,20,C_GREEN);
  screen.setCursor(48,13);
  screen.setTextSize(1);
  screen.setTextColor(C_GREEN);
  screen.drawString("SPULENWERK",44,11,2);
  linkIcon();
  screen.setTextFont(1);
  screen.setTextColor(C_TEXT);
  screen.setTextSize(1);
  screen.setCursor(210,14);
  screen.print(clockText());
  drawBattery(290,13);
  screen.fillRoundRect(10,48,145,96,10,C_PANEL);
  screen.fillRoundRect(165,48,145,96,10,C_PANEL);
  label("Gesamtgewicht",22,62);
  screen.setTextColor(C_TEXT);
  screen.setTextSize(3);
  screen.setCursor(22,88);
  if(hxHasSample)screen.print(formatWeightLcd(liveWeight));
  else screen.print(formatWeightLcd(0));
  screen.setTextSize(1);screen.print(" g");
  label("Material",177,62,C_GREEN);
  screen.setTextColor(C_TEXT);
  screen.setTextSize(3);
  screen.setCursor(177,88);
  if(hxHasSample)screen.print(formatWeightLcd(max(0.0F,liveWeight-(findRoll(activeId)?findRoll(activeId)->spoolWeight:0.0F))));
  else screen.print(formatWeightLcd(0));
  screen.setTextSize(1);screen.print(" g");
  Roll*r=findRoll(activeId);
  screen.fillRoundRect(10,154,300,168,13,C_PANEL);
  if(r) {
    label(tagQueued(activeId)?"NEUE ROLLE - SYNC OFFEN":inventoryWritable()?"AKTIVE ROLLE":"NFC ERKANNT - NUR LESEN",22,170,C_GREEN);
    spoolIcon(282,181,color565(r->color));
    screen.setTextColor(C_MUTED);
    screen.setTextSize(1);
    screen.setCursor(22,187);
    screen.print("ID: ");
    screen.print(r->id.substring(0,28));
    screen.setTextColor(C_TEXT);
    screen.setTextSize(2);
    screen.setCursor(22,204);
    screen.print(r->material.substring(0,13));
    screen.setCursor(22,229);
    screen.print(r->maker.substring(0,13));
    screen.fillRoundRect(181,200,121,49,8,C_BG);
    screen.fillTriangle(285,222,295,222,290,228,C_GREEN);
    label(r->spoolType.length()?r->spoolType.substring(0,15):String("Spulenart"),190,211,C_GREEN);
    label(String(r->spoolWeight,0)+" g Offset",190,232);
    label("Verbrauch seit letzter Wiegung",22,258);
    screen.setTextColor(C_ORANGE);
    screen.setTextSize(2);
    screen.setCursor(22,274);
    // Verbrauch gemäß Datenmodell: aktuelles Materialgewicht minus zuletzt
    // in der Rollen-Datenbank gespeichertes Materialgewicht.
    if(hxHasSample)screen.print(formatWeightLcd(max(0.0F,liveWeight-r->spoolWeight)-r->weight)+" g");
    else screen.print(formatWeightLcd(0)+" g");
  }
  else {
    screen.setTextColor(C_TEXT);
    screen.setTextSize(2);
    screen.setCursor(22,190);
    if(activeId.length()) {
      screen.print("NFC erkannt");
      screen.setTextSize(1);
      screen.setCursor(22,219);
      screen.print(activeId.substring(0,42));
      screen.setCursor(22,244);
      screen.print(waitForRemoval?"Rolle bitte abnehmen":!tagIdReliable?"Tag-Daten nicht lesbar":!inventoryWritable()?"Bestand gesperrt - nur Anzeige":"Neue Rolle: Auswahl im WebUI");
    } else {
      spoolIcon(160,194,C_GREEN);
      screen.setCursor(58,228);screen.print("Rolle auflegen");
      label("NFC-Tag am Leser platzieren",79,266);
    }
  }
  drawnWritable=inventoryWritable();
  drawnSample=hxHasSample;
  const bool writable=r && drawnWritable;
  zeroTile.show("Tara",ENABLE_HX711?C_BLUE:C_PRESSED);
#ifdef HOSYOND
  scaleAction.show(tagWriteBusy()?"NFC ...":"Wiegen",writable && hxHasSample && !tagWriteBusy()?C_GREEN:C_PRESSED);
#else
  scaleAction.show("Wiegen",writable && hxHasSample?C_GREEN:C_PRESSED);
#endif
  terminal.show("AMS-Terminal",serverMode()?C_BLUE:C_PRESSED);
  screen.setTextSize(1);
  screen.setTextColor(C_MUTED);
  screen.setCursor(10,458);
  screen.printf("v%s",FIRMWARE_VERSION);
  String ip=WiFi.status()==WL_CONNECTED?WiFi.localIP().toString():WiFi.softAPIP().toString();
  screen.setCursor(314-ip.length()*6,458);
  screen.print(ip);
}

#ifdef HOSYOND
void renderScalePreview(){renderScaleMonitor();}
#endif

// Aktualisiert nur die dynamischen Zahlenfelder. So bleibt die Gewichtsanzeige
// flüssig, ohne dass das komplette LCD bei jedem HX711-Messwert flackert.
void drawLiveWeight() {
  if(Ams::active())return;
#ifdef HOSYOND
  if(Ams::scaleGestureActive())return;
#endif
  if(pairingOpen || spoolMenu || touchCalStep<4)return;
  if(drawnWritable!=inventoryWritable() || drawnSample!=hxHasSample){
    draw();
    return;
  }
  static bool online=false;
  if(online!=scaleServerOnline()){
    online=scaleServerOnline();
    screen.fillRect(174,5,26,29,C_HEADER);
    linkIcon();
#ifdef HOSYOND
    updateRows(0,36);
#endif
  }
  static time_t lastMinute=-1;
  const time_t minute=time(nullptr)/60;
  const bool clockChanged=minute!=lastMinute;
  if(clockChanged) {
    lastMinute=minute;
    screen.fillRect(210,14,78,10,C_HEADER);
    screen.setTextColor(C_TEXT);
    screen.setTextSize(1);
    screen.setCursor(210,14);
    screen.print(clockText());
  }

  Roll *r=findRoll(activeId);
  float netWeight=max(0.0F,liveWeight-(r?r->spoolWeight:0.0F));

  screen.fillRect(18,80,135,54,C_PANEL);
  screen.setTextColor(C_TEXT);
  screen.setTextSize(3);
  screen.setCursor(22,88);
  if(hxHasSample)screen.print(formatWeightLcd(liveWeight));
  else screen.print(formatWeightLcd(0));
  screen.setTextSize(1);
  screen.print(" g");

  screen.fillRect(173,80,135,54,C_PANEL);
  screen.setTextColor(C_TEXT);
  screen.setTextSize(3);
  screen.setCursor(177,88);
  if(hxHasSample)screen.print(formatWeightLcd(netWeight));
  else screen.print(formatWeightLcd(0));
  screen.setTextSize(1);
  screen.print(" g");

  if(r) {
    screen.fillRect(20,270,260,27,C_PANEL);
    screen.setTextColor(C_ORANGE);
    screen.setTextSize(2);
    screen.setCursor(22,274);
    if(hxHasSample)screen.print(formatWeightLcd(netWeight-r->weight)+" g");
    else screen.print(formatWeightLcd(0)+" g");
  }
#ifdef HOSYOND
  flushReadings(clockChanged,r!=nullptr);
#endif
}

// Direkter XPT2046-Zugriff: vermeidet, dass eine Bibliothek den LCD-SPI-Bus erneut umbelegt.
#ifndef HOSYOND
uint16_t xptRead(uint8_t command)  {
  SPI.beginTransaction(SPISettings(2500000,MSBFIRST,SPI_MODE0));
  digitalWrite(PIN_TOUCH_CS,LOW);
  SPI.transfer(command);
  uint16_t value=(SPI.transfer(0)<<8)|SPI.transfer(0);
  digitalWrite(PIN_TOUCH_CS,HIGH);
  SPI.endTransaction();
  return value>>3;
}
#endif
void mapTouch(uint16_t rawX,uint16_t rawY,int &x,int &y)  {
#ifdef HOSYOND
  if(!touchCal.valid){x=rawX;y=rawY;}
  else
#endif
  if(touchCal.valid) {
    x=constrain((int)(touchCal.ax*rawX+touchCal.bx*rawY+touchCal.cx),0,319);
    y=constrain((int)(touchCal.ay*rawX+touchCal.by*rawY+touchCal.cy),0,479);
  }
  else {
    x=constrain(map(rawX,TOUCH_MIN_X,TOUCH_MAX_X,0,320),0,319);
    y=constrain(map(rawY,TOUCH_MIN_Y,TOUCH_MAX_Y,0,480),0,479);
  }
  auto logical=DisplayOrientation::fromPhysical(x,y,displayOrientation);
  x=logical.x;y=logical.y;
}
bool solveTouchAxis(float t0,float t1,float t2,float &a,float &b,float &c)  {
  float x0=touchCalRaw[0][0],x1=touchCalRaw[1][0],x2=touchCalRaw[2][0],y0=touchCalRaw[0][1],y1=touchCalRaw[1][1],y2=touchCalRaw[2][1];
  float d=x0*(y1-y2)+x1*(y2-y0)+x2*(y0-y1);
  if(fabsf(d)<1)return false;
  a=(t0*(y1-y2)+t1*(y2-y0)+t2*(y0-y1))/d;
  b=(x0*(t1-t2)+x1*(t2-t0)+x2*(t0-t1))/d;
  c=(x0*(y1*t2-y2*t1)+x1*(y2*t0-y0*t2)+x2*(y0*t1-y1*t0))/d;
  return true;
}
void finishTouchCalibration()  {
  auto a=DisplayOrientation::toPhysical(TOUCH_CAL_X[0],TOUCH_CAL_Y[0],displayOrientation);
  auto b=DisplayOrientation::toPhysical(TOUCH_CAL_X[1],TOUCH_CAL_Y[1],displayOrientation);
  auto c=DisplayOrientation::toPhysical(TOUCH_CAL_X[2],TOUCH_CAL_Y[2],displayOrientation);
  if(!solveTouchAxis(a.x,b.x,c.x,touchCal.ax,touchCal.bx,touchCal.cx)||!solveTouchAxis(a.y,b.y,c.y,touchCal.ay,touchCal.by,touchCal.cy)) {
    debugPrintln("[TOUCH] Kalibrierung ungueltig – erneut starten");
    touchCalStep=255;
    draw();
    return;
  }
  touchCal.valid=true;
  preferences.putFloat("tax",touchCal.ax);
  preferences.putFloat("tbx",touchCal.bx);
  preferences.putFloat("tcx",touchCal.cx);
  preferences.putFloat("tay",touchCal.ay);
  preferences.putFloat("tby",touchCal.by);
  preferences.putFloat("tcy",touchCal.cy);
  preferences.putBool("tcal",true);
  debugPrintf("[TOUCH] Kalibrierung gespeichert: x=%.4f/%.4f/%.1f y=%.4f/%.4f/%.1f\n",touchCal.ax,touchCal.bx,touchCal.cx,touchCal.ay,touchCal.by,touchCal.cy);
  touchCalStep=255;
  draw();
}
std::atomic<unsigned> displayMinutes{5};
bool wakeDisplay=false;
#include "TouchContact.h"
#include "TouchGesture.h"
using TouchNavigation::Gesture;
void handleTouch()  {
  if(restartAt)return; // Let the accepted restart complete without a new physical action.
  static uint32_t lastInput=millis();
  static bool asleep=false;
  static unsigned oldMinutes=5;
  unsigned minutes=displayMinutes.load();
  static bool wasPressed=false;
  static unsigned long lastIdle=0;
  // Bei diesem Board bleibt T_IRQ bei einigen Touch-Modulen dauerhaft HIGH.
  // Deshalb entscheidet der tatsächlich gelesene XPT2046-Wert, nicht die IRQ-Leitung.
  static uint32_t poll=0;
  if(millis()-poll<9)return;
  poll=millis();
  uint16_t rawX=0,rawY=0;
#ifdef HOSYOND
  const TouchContact contact=readContact(rawX,rawY);
  recordTouchPoll();
#else
  // Resistive touch may briefly lose contact while sliding. Re-use the last
  // valid coordinates through the same release debounce as the Hosyond panels.
  static TouchFilter filter;
  static uint16_t lastX=0,lastY=0;
  rawX=xptRead(0xD0);rawY=xptRead(0x90);
  const bool valid=rawX>100&&rawY>100&&rawX<4095&&rawY<4095;
  if(valid){lastX=rawX;lastY=rawY;}
  const TouchContact contact=filter.update(valid?TouchReading::Single:TouchReading::Idle,millis());
  rawX=lastX;rawY=lastY;
#endif
  bool pressed=contact==TouchContact::Down;
  if(pressed || wakeDisplay || minutes!=oldMinutes || touchCalStep<4) {
    wakeDisplay=false;
    lastInput=millis();
    oldMinutes=minutes;
    if(asleep) {
#ifndef HOSYOND
      screen.writecommand(TFT_DISPON);
#endif
      digitalWrite(PIN_TFT_BL,HIGH);
      asleep=false;
      wasPressed=pressed;
      return;
    }
  } else if(!asleep && minutes && millis()-lastInput>=minutes*60000UL) {
    digitalWrite(PIN_TFT_BL,LOW);
#ifndef HOSYOND
    screen.writecommand(TFT_DISPOFF);
#endif
    asleep=true;
  }
  static Gesture finger;
  static bool following=false,inTerminal=false,startSpool=false,startPair=false;
#ifdef HOSYOND
  static bool scaleSwipe=false;
#endif
  static uint8_t startOrientation=0;
  static uint16_t startX,startY;
  static TouchModeGate modeGate;
  const uint32_t touchNow=millis();
  const bool modeChanged=modeGate.observe(Ams::active(),touchNow);
  if(modeChanged || contact==TouchContact::Cancelled){
    if(inTerminal && following)Ams::cancelGesture();
#ifdef HOSYOND
    if(scaleSwipe){Ams::finishScaleGesture(false);scaleSwipe=false;}
#endif
    following=wasPressed=false;
    if(modeChanged)debugPrintf("[TOUCH] Moduswechsel: %s, neuer Kontakt erforderlich\n",Ams::active()?"AMS":"Waage");
  }
  // Release first, then make a new touch. A ghost contact on the old button
  // cannot act on the return button at the same display coordinates.
  const bool allowed=modeGate.allows(contact,touchNow);
  if(contact==TouchContact::Cancelled || !allowed){
    following=wasPressed=false;
    return;
  }
  if(contact==TouchContact::Pending)return;
  if(following&&(touchCalStep<4||startOrientation!=displayOrientation||startSpool!=spoolMenu||startPair!=pairingOpen||restartAt)){
    if(inTerminal)Ams::cancelGesture();
#ifdef HOSYOND
    if(scaleSwipe){Ams::finishScaleGesture(false);scaleSwipe=false;}
#endif
    following=false;wasPressed=pressed;
    return;
  }
  if(touchCalStep>=4){
    if(pressed){
      int px,py;
      mapTouch(rawX,rawY,px,py);
      if(px<0||py<0){
        if(inTerminal&&following)Ams::cancelGesture();
#ifdef HOSYOND
        if(scaleSwipe){Ams::finishScaleGesture(false);scaleSwipe=false;}
#endif
        following=false;wasPressed=true;return;
      }
      if(!wasPressed){
        startX=rawX;startY=rawY;
        startOrientation=displayOrientation;startSpool=spoolMenu;startPair=pairingOpen;
        finger=Gesture{px,py};
        following=wasPressed=true;
        inTerminal=Ams::active();
        if(inTerminal)Ams::beginGesture(px,py);
#ifdef HOSYOND
        scaleSwipe=!inTerminal&&TouchNavigation::enterAms(TouchNavigation::Horizontal,serverMode(),spoolMenu,pairingOpen,restartAt);
        if(scaleSwipe)Ams::beginScaleGesture();
#endif
      }else if(following){
        finger.update(px,py);
        if(inTerminal && finger.moved)Ams::drag(finger.axis,finger.dx,finger.dy);
#ifdef HOSYOND
        else if(scaleSwipe && finger.moved)Ams::drag(finger.axis,finger.dx,finger.dy);
#endif
      }
      return;
    }
    if(following){
      following=wasPressed=false;
      const int dir=finger.direction();
      if(inTerminal!=Ams::active()){
        if(inTerminal)Ams::cancelGesture();
#ifdef HOSYOND
        if(scaleSwipe){Ams::finishScaleGesture(false);scaleSwipe=false;}
#endif
        return;
      }
#ifdef HOSYOND
      recordTouchAction();
#endif
      if(inTerminal){
        Ams::release(dir,finger.moved,finger.sx,finger.sy);
        return;
      }
      #ifdef HOSYOND
      if(scaleSwipe){
        const bool commit=finger.moved&&TouchNavigation::enterAms(dir,serverMode(),spoolMenu,pairingOpen,restartAt);
        Ams::finishScaleGesture(commit);scaleSwipe=false;
      }
      #endif
      if(finger.moved){
        if(spoolMenu){
          if(dir==1 && spoolOffset+6<spoolTypes.size())spoolOffset+=6;
          else if(dir==-1 && spoolOffset)spoolOffset-=6;
          else return;
          draw();
        }else if(TouchNavigation::enterAms(dir,serverMode(),spoolMenu,pairingOpen,restartAt))Ams::enter(true);
        return;
      }
      rawX=startX;rawY=startY;
      pressed=true;
    }
  }
  if(!pressed)  {
    wasPressed=false;
    if(millis()-lastIdle>3000) {
      lastIdle=millis();
      debugPrintf("[TOUCH] Bereit (IRQ GPIO%d=%d, raw=%u/%u)\n",PIN_TOUCH_IRQ,digitalRead(PIN_TOUCH_IRQ),rawX,rawY);
    }
    return;
  }
  if(wasPressed)return;
  wasPressed=touchCalStep<4;
  sound(Cue::Tap);
  if(touchCalStep<4)  {
    touchCalRaw[touchCalStep][0]=rawX;
    touchCalRaw[touchCalStep][1]=rawY;
    debugPrintf("[TOUCH] Kalibrierpunkt %d: raw x=%u y=%u\n",touchCalStep+1,rawX,rawY);
    touchCalStep++;
    if(touchCalStep==4)finishTouchCalibration();
    else draw();
    return;
  }
  int x,y;
  mapTouch(rawX,rawY,x,y);
  if(x<0||y<0)return;
  if(Ams::active()){Ams::touch(x,y);return;}
  if(pairingOpen){
    if(restartAt)return;
    if(spoolTile.hit(x,y)){pairingOpen=false;draw();}
    else if(!serverMode() && modeTile.hit(x,y)){
      pairNotice=startScalePairing();
      if(!pairNotice.length())pairNotice="Neustart ...";
      draw();
    }
    return;
  }
  if(spoolMenu){
    if(spoolTile.hit(x,y)){spoolMenu=false;draw();return;}
    if(zeroTile.hit(x,y) && spoolOffset){spoolOffset-=6;draw();return;}
    if(weighTile.hit(x,y) && spoolOffset+6<spoolTypes.size()){spoolOffset+=6;draw();return;}
    if(!inventoryWritable() || y<76 || y>=314 || (y-76)%82>=74 ||
       x<10 || x>=310 || (x>=156 && x<164))return;
    size_t index=spoolOffset+((y-76)/82)*2+(x>=164);
    if(index<spoolTypes.size() && findRoll(activeId)) {
      findRoll(activeId)->spoolWeight=spoolTypes[index].weight;
      findRoll(activeId)->spoolType=spoolTypes[index].name;
      saveDb();debugPrintf("[TOUCH] Spulenart: %s, Gewicht: %.0f g\n",spoolTypes[index].name.c_str(),spoolTypes[index].weight);
    }
    spoolMenu=false;draw();return;
  }
  if(x>=164 && x<209 && y<43){
    pairingOpen=true;
    pairNotice="";
    draw();
    return;
  }
  if(!serverMode() && terminal.hit(x,y))return;
  if(terminal.hit(x,y)){
    debugPrintln("[TOUCH] AMS-Terminal");
    Ams::enter();
    return;
  }
  if(zeroTile.hit(x,y) && ENABLE_HX711){
    debugPrintln("[TOUCH] Tara");
    zeroTile.press("Tara");
    tareRequested.store(true);
    draw();
    return;
  }
  Roll *r=findRoll(activeId);
  if(!r || !inventoryWritable())return;
  if(scaleAction.hit(x,y) && hxHasSample){
#ifdef HOSYOND
    if(ENABLE_PN532 && (tagWriteBusy() || !sensorWorkerRunning())){sound(Cue::Error);return;}
#endif
    debugPrintln("[TOUCH] Wiegen");
    scaleAction.press("Wiegen");
    r->previous=r->weight;
    r->weight=max(0.0F,liveWeight-r->spoolWeight);
    saveDb();
#ifdef HOSYOND
    if(inventoryResult()!=507 && ENABLE_PN532 && !requestTagWrite(*r))sound(Cue::Error);
#else
    bool written=inventoryResult()!=507 && writeTag(*r);
    if(!written && ENABLE_PN532)sound(Cue::Error);
    debugPrintf("[NFC] Daten nach Wiegen schreiben: %s\n",written?"OK":"FEHLER");
#endif
    draw();
    return;
  }
  if(spoolChoice.hit(x,y)) {
    debugPrintln("[TOUCH] Button: Spulengewicht");
    spoolChoice.press("Spulenart");
    spoolOffset=0;
    spoolMenu=true;
    draw();
  }
}
