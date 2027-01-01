#include "App.h"
#include "NfcProtocol.h"
#include "TagReader.h"
#include "SharedI2c.h"

bool tagIdReliable=true;

namespace {
bool fieldOffConfirmed = false;
bool preserveNdef=false,uidOnly=false,hardwareReliable=true;

// NFC Forum Type 2, ein kurzer URI-Record. Nur die Kennung ist dauerhaft.
String linkId(const String &url) {
  int marker=url.indexOf("/#nfc=");
  if(marker<8 || !(url.startsWith("http://") || url.startsWith("https://")))return "";
  String id;
  for(int i=marker+6;i<int(url.length());++i){
    char c=url[i];
    if(c=='%'){
      if(i+2>=int(url.length()) || !isxdigit((unsigned char)url[i+1]) ||
         !isxdigit((unsigned char)url[i+2]))return "";
      c=char(strtol(url.substring(i+1,i+3).c_str(),nullptr,16));
      i+=2;
    }
    if((unsigned char)c<32 || c=='<' || c=='>')return "";
    id+=c;
  }
  return id;
}

bool writeLink(const String &url,const String &id) {
  if(linkId(url)!=id)return false;
  uint8_t cc[4];
  if(!nfc.ntag2xx_ReadPage(3,cc) || cc[0]!=0xe1 || (cc[3]&15)!=0)return false;
  uint8_t bytes[PhoneTag::capacity]={};
  const size_t size=PhoneTag::encode(bytes,url.c_str());
  if(!size || size>size_t(cc[2])*8)return false;
  // Erst nach allen Nutzdaten den Längenwert freigeben.
  uint8_t empty[4]={3,0,0xfe,0};
  if(!nfc.ntag2xx_WritePage(4,empty))return false;
  for(size_t i=4;i<size;i+=4)if(!nfc.ntag2xx_WritePage(4+i/4,bytes+i))return false;
  if(!nfc.ntag2xx_WritePage(4,bytes))return false;
  for(size_t i=0;i<size;i+=4){
    uint8_t page[4];
    if(!nfc.ntag2xx_ReadPage(4+i/4,page) || memcmp(page,bytes+i,4))return false;
  }
  return true;
}

// RFConfiguration wie im Beispiel: 0x32 / CfgItem / Nutzdaten.
// Zusätzlich die vollständige Antwort konsumieren und prüfen; nur ein ACK
// bestätigt noch nicht, dass der gewünschte Befehl ausgeführt wurde.
bool rfConfiguration(uint8_t *command, uint8_t length) {
  if(!nfc.sendCommandCheckAck(command,length,PN532_SCAN_TIMEOUT_MS))return false;
  SharedI2c busGuard;
  uint8_t frame[10] = {};
  if(Wire.requestFrom(int(PN532_I2C_ADDRESS),int(sizeof(frame)))!=sizeof(frame)) {
    while(Wire.available())Wire.read();
    return false;
  }
  for(auto &byte:frame)byte=Wire.read();
  // I²C-RDY + 00 00 FF + LEN/LCS + D5 33 + DCS + Postamble.
  return validRfConfigurationResponse(frame,sizeof(frame));
}

bool setRFField(bool enabled) {
  uint8_t command[] = {0x32,0x01,uint8_t(enabled ? 0x01 : 0x00)};
  fieldOffConfirmed=false;
  const bool ok=rfConfiguration(command,sizeof(command));
  fieldOffConfirmed=ok && !enabled;
  debugPrintf("[NFC] Feld %s: %s bei %lu ms\n",enabled?"EIN":"AUS",
              ok?"bestätigt":"FEHLER",(unsigned long)millis());
  return ok;
}

bool beginFieldSession() {
  sensorTiming.cancelMeasurements();
  if(!nfcReady && !initNfc())return false;
  if(!setRFField(true))return false;
  delay(PN532_FIELD_SETTLE_MS); // Nur die kurze 10-ms-Feldstabilisierung.
  return true;
}

bool endFieldSession() {
  bool off=setRFField(false); // Immer versuchen, auch nach Scan-/Schreibfehlern.
  if(!off && ENABLE_PN532_RESET) {
    debugPrintln("[NFC] Feld AUS nicht bestätigt: Hardware-Reset als Rückfallebene");
    off=initNfc();
  }
  if(off && ENABLE_HX711)startWeightMeasurements(millis());
  else if(!off) {
    sensorTiming.cancelMeasurements();
    debugPrintln("[HX711] Keine Messung: NFC-Feld AUS nicht bestätigt");
  }
  return off;
}
} // namespace

bool nfcFieldIsOff() { return !ENABLE_PN532 || fieldOffConfirmed; }

// Nur beim Start oder mit gehaltenem sensorMutex aufrufen.
bool initNfc() {
  if(!ENABLE_PN532)return true;
  fieldOffConfirmed=false;
  if(ENABLE_PN532_RESET && PN532_RESET_PIN==26) {
    // GPIO26 ist sonst Audio-DAC: Verstärker deaktivieren (Enable aktiv LOW).
    pinMode(4,OUTPUT);
    digitalWrite(4,HIGH);
  }
  nfc.begin(); // Bibliothek pulst den konfigurierten RSTPD_N-Eingang.
  nfcReady=nfc.getFirmwareVersion()!=0;
  if(nfcReady)nfcReady=nfc.SAMConfig();
  // Keine endlose Suche nach Ablauf des Host-Timeouts im Hintergrund.
  uint8_t retries[] = {0x32,0x05,0xFF,0x01,0x00};
  if(nfcReady)nfcReady=rfConfiguration(retries,sizeof(retries));
  const bool off=setRFField(false);
  nfcReady=nfcReady && off;
  if(!nfcReady && ENABLE_PN532_RESET) {
    // Defekten Leser in Reset halten. Ohne bestätigte Antwort trotzdem keine
    // Gewichtswerte freigeben: die Resetleitung könnte unverdrahtet sein.
    digitalWrite(PN532_RESET_PIN,LOW);
  }
  debugPrintf("[PN532] %s | Reset GPIO%d: %s\n",nfcReady?"bereit, Feld AUS":"Initialisierung fehlgeschlagen",
              PN532_RESET_PIN,ENABLE_PN532_RESET?"aktiv":"deaktiviert");
  return nfcReady.load();
}

String scanNfc() {
  if(!ENABLE_PN532)return "";
  String id;
  if(beginFieldSession())id=readTagHardware();
  if(!endFieldSession())return "";
  return id;
}

// Speichert die Rolleninformationen kompakt in den NTAG-Nutzerseiten 4–39.
bool writeTag(const Roll &roll,const String &link)  {
  if(!ENABLE_PN532)return false;
  SensorLock lock(pdMS_TO_TICKS(1000));
  if(!lock) {
    debugPrintln("[NFC] Schreiben nicht möglich: Sensorzugriff belegt");
    return false;
  }
  String material=roll.material.substring(0,10),maker=roll.maker.substring(0,16);
  material.replace("|","_");maker.replace("|","_");
  String text="FS2|"+roll.id+"|"+String(roll.weight,1)+"|"+roll.color+"|"+material+"|"+maker;
  // Nach Feld AUS ist die alte Tag-Auswahl ungültig: neu auswählen und ID
  // vergleichen, damit niemals versehentlich eine andere Rolle beschrieben wird.
  bool selected=beginFieldSession();
  if(selected) {
    selected=readTagHardware()==roll.id && hardwareReliable && !uidOnly;
  }
  if(!selected) {
    endFieldSession();
    rgbOff();
    return false;
  }
  rgbWriteStart();
  if(link.length() || preserveNdef || text.length()>144){
    bool ok=link.length()?writeLink(link,roll.id):preserveNdef;
    const bool off=endFieldSession();
    rgbOff();
    return ok && off;
  }
  uint8_t p=4, data[5];
  bool ok=true;
  for (uint16_t offset=0;
  offset<text.length();
  offset+=4,p++)  {
    memset(data,0,5);
    text.substring(offset,offset+4).getBytes(data,5);
    if(!nfc.ntag2xx_WritePage(p,data)) {
      ok=false;
      break;
    }
  }
  const bool off=endFieldSession();
  rgbOff();
  return ok && off;
}
// Nur mit gehaltenem SensorLock. Bei nicht lesbaren Seiten nie eine
// unvollständige FS-Kennung verwenden oder versehentlich den Tag überschreiben.
String readTagHardware() {
  preserveNdef=false;
  uidOnly=false;
  hardwareReliable=true;
  if(!ENABLE_PN532 || !nfcReady)return "";
  uint8_t uid[10]={},len=0;
  if(!nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A,uid,&len,PN532_SCAN_TIMEOUT_MS))return "";
  if(len!=4 && len!=7)return "";

  String hardwareId="UID-";
  for(uint8_t i=0;i<len;i++){
    if(uid[i]<16)hardwareId+='0';
    hardwareId+=String(uid[i],HEX);
  }

  char value[PhoneTag::capacity+12]={};
  const auto tag=TagReader::read([](uint8_t page,uint8_t *bytes){
    return nfc.ntag2xx_ReadPage(page,bytes)!=0;
  },value);
  preserveNdef=tag.preserve;
  String id=hardwareId;
  if(tag.format==TagReader::Format::Legacy)id=value;
  if(tag.format==TagReader::Format::Phone){
    String linked=linkId(String(value));
    if(linked.length())id=linked;
  }
  if(tag.format==TagReader::Format::UidOnly || tag.format==TagReader::Format::Incomplete) {
    uidOnly=true;
    // Inventory is shared with the web/server and UI. Never hold its lock
    // across PN532 waits; only the in-memory UID lookup needs protection.
    { InventoryLock inventory;
      hardwareReliable=tag.format==TagReader::Format::UidOnly && (len==4 || findRoll(hardwareId)); }
    debugPrintf("[NFC] %s: Nutzdaten unvollständig (Seite %u), kein Schreiben\n",
                hardwareId.c_str(),tag.failedPage);
    if(!hardwareReliable && tag.format==TagReader::Format::Incomplete)return "";
  }
  if(!id.length() || id.length()>120)return "";
  for(char c:id)if((unsigned char)c<32 || c=='<' || c=='>')return "";
  rgbReadOk();
  return id;
}

bool hardwareTagReliability(){return hardwareReliable;}
