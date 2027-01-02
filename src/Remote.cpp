// Netzwerk im Bestands-Worker. Hardwarebefehle am Hosyond im Sensor-Worker.
#include "App.h"
#include <WiFiClientSecure.h>
#include <sys/time.h>

namespace {
std::atomic<bool> timeRequested{true};
uint32_t syncedAt=0;
bool timeSet=false;
bool updateTime(uint64_t utcMs,bool force) {
  if(utcMs<1700000000000ULL || utcMs>=4102444800000ULL)return false;
  const time_t seconds=time_t(utcMs/1000);
  if(!force && timeSet && !timeRequested.load() && millis()-syncedAt<900000UL &&
     fabs(difftime(seconds,time(nullptr)))<3)return true;
  timeval tv{};
  tv.tv_sec=seconds;
  tv.tv_usec=(utcMs%1000)*1000;
  if(settimeofday(&tv,nullptr)!=0)return false;
  syncedAt=millis();timeSet=true;timeRequested=false;
  return true;
}
String bootId, commandId, action, target, base, spoolName, ack, feedback, phoneLink;
uint32_t queuedAt, scanBefore, sampleAt, sampleNo, previousSample;
float value;
String sampleTag;
bool fresh() {
  return hxHasSample && sampleNo && millis()-sampleAt<3000 && isfinite(liveWeight);
}
void finish(const String &result) {
  ack=commandId;
  feedback=result;
  action="";
}
bool timedOut() { return millis()-queuedAt>6000; }
bool canWrite() {
  return inventoryWritable() && base==currentRevision() && target.length() &&
    activeId==target && lastScannedId==target && findRoll(target);
}
void commitRoll(Roll &r) {
  saveDb();
  if(inventoryResult()==507)finish("SD-Fehler. Bestand prüfen.");
  else {
    action="waitSync";
    queuedAt=millis();
    draw();
  }
}
}

bool remoteRestartBusy(){return action.length()!=0;}
void requestServerTime() {timeRequested=true;}

void remoteSampleReady() {
  sampleAt=millis();
  sampleTag=lastScannedId;
  ++sampleNo;
}

// Der HX711 hat einen frischen Messwert. Kein dauerhaft vorgemerktes Remote-Tara.
bool remoteTareDue(long raw) {
  if(Ams::active())return false;
  if(action!="tare" || timedOut() || lastScanFinishedAt==scanBefore || restartAt)return false;
  if(!inventoryWritable() || activeId.length() || lastScannedId.length() || !fresh() ||
      fabsf(liveWeight-value)>3 || fabs((double(raw)-scale.get_offset())/scale.get_scale()-value)>3) {
    finish("Tara abgebrochen. Plattform und Gewicht prüfen.");
    return false;
  }
  action="afterTare";
  sampleNo=0;
  return true;
}

#ifdef HOSYOND
void remoteWriteFinished(bool ok){
  if(action=="writePending")finish(ok?"Tag bestaetigt. Vorhandene Handy-Links bleiben erhalten.":"Schreiben fehlgeschlagen. Tag pruefen.");
  else if(action=="linkPending")finish(ok?"Handy-Link geschrieben und geprueft.":"Schreiben fehlgeschlagen. Tag und Speicherplatz pruefen.");
}
#endif
void serviceRemote() {
  if(!action.length())return;
#ifdef HOSYOND
  // Do not acknowledge or time out an accepted write while hardware is busy.
  if(action=="writePending"||action=="linkPending")return;
#endif
  if(Ams::active()){finish("AMS-Terminal aktiv.");return;}
  if(restartAt || !serverMode()) {finish("Waage nicht verfügbar.");return;}
  if(action=="waitSync") {
    if(inventoryWritable())finish("Bestand synchronisiert.");
    else if(millis()-queuedAt>12000)finish("Abgleich noch offen. Bestand prüfen.");
    return;
  }
  if(timedOut()){finish("Zeitüberschreitung. Sensor und NFC prüfen.");return;}
  if(action=="wake"){wakeDisplay=true;finish("Display aktiviert.");return;}
  if(action=="scan"){
    if(lastScanFinishedAt!=scanBefore)
      finish(lastScannedId.length()?"NFC gelesen: "+lastScannedId:String("Kein Tag erkannt."));
    return;
  }
  if(!inventoryWritable()){finish("Waage gesperrt. Abgleich abwarten.");return;}
  if(action=="led" && (value==0 || value==1)){
    SensorLock lock;
    if(!lock)return;
    JsonDocument led;
    if(deserializeJson(led,ledSettingsJson())){finish("LED-Einstellungen ungültig.");return;}
    led["enabled"]=bool(value);
    String json;
    serializeJson(led,json);
    if(json.isEmpty() || preferences.putString("ledcfg",json)!=json.length()){
      finish("LED-Speicherfehler.");return;
    }
    loadLedSettings();
    finish(value?"Status-LED eingeschaltet.":"Status-LED ausgeschaltet.");return;
  }
  if(action=="sync"){requestRemoteRefresh();action="waitSync";return;}
  if(action=="minutes" && value>=0 && value<=1440) {
    if(!preferences.putUInt("lcdMinutes",unsigned(value))){finish("Speicherfehler.");return;}
    displayMinutes=unsigned(value);
    finish("Displayzeit gespeichert.");return;
  }
  if(action=="decimals" && (value==0 || value==1)) {
    if(!preferences.putUChar("wdec",uint8_t(value))){finish("Speicherfehler.");return;}
    weightDecimals=uint8_t(value);
    finish("Anzeigeformat gespeichert.");return;
  }
  if(action=="factor" && fabsf(value)>=1 && fabsf(value)<=1000000) {
    if(!preferences.putFloat("hxcal",value)){finish("Speicherfehler.");return;}
    hxCalibration=value;
    requestedHxCalibration.store(value);
    sampleNo=0;
    finish("Kalibrierfaktor gespeichert.");return;
  }
  if(action=="tare" || lastScanFinishedAt==scanBefore)return;
  if(action=="link" || action=="write" || action=="spool" || action=="save") {
    if(!canWrite()){finish("Rolle oder Bestand geändert. Abgebrochen.");return;}
    Roll *r=findRoll(target);
#ifdef HOSYOND
    if(action=="link" || action=="write"){
      if(action=="link" && !phoneLink.length()){finish("Handy-Link fehlt.");return;}
      if(tagWriteBusy())return;
      if(requestTagWrite(*r,action=="link"?phoneLink:String(),true))
        action=action=="link"?"linkPending":"writePending";
      else finish("NFC-Schreibauftrag nicht angenommen.");
      return;
    }
#else
    if(action=="link"){
      finish(phoneLink.length() && writeTag(*r,phoneLink)?"Handy-Link geschrieben und geprüft.":"Schreiben fehlgeschlagen. Tag und Speicherplatz prüfen.");return;
    }
    if(action=="write"){
      finish(writeTag(*r)?"Tag bestätigt. Vorhandene Handy-Links bleiben erhalten.":"Schreiben fehlgeschlagen. Tag prüfen.");return;
    }
#endif
    if(action=="spool"){
      for(const auto &type:spoolTypes)if(type.name==spoolName) {
        r->spoolType=type.name;r->spoolWeight=type.weight;
        commitRoll(*r);return;
      }
      finish("Spulentyp nicht vorhanden.");return;
    }
  }
  if(!fresh() || sampleNo==previousSample || int32_t(sampleAt-lastScanFinishedAt)<0)return;
  if(action=="afterTare" || action=="measure"){
    finish(String(action=="measure"?"Brutto: ":"Tara gesetzt. Brutto: ")+String(liveWeight,1)+" g");return;
  }
  if(action=="save"){
    Roll *r=findRoll(target);
    if(sampleTag!=target || liveWeight<r->spoolWeight || liveWeight>=SCALE_MAX_WEIGHT_G ||
       fabsf(liveWeight-value)>3) {
      finish("Messwert verändert oder außerhalb des Bereichs. Erneut wiegen.");return;
    }
    r->previous=r->weight;
    r->weight=liveWeight-r->spoolWeight;
    commitRoll(*r);
  }
}

void pollRemote(const String &host,const String &device,const String &key,const String &revision) {
  if(!bootId.length()){
    char buf[17];
    snprintf(buf,sizeof(buf),"%08x%08x",unsigned(esp_random()),unsigned(esp_random()));
    bootId=buf;
  }
  String body;
  {
    InventoryLock guard;
    JsonDocument d;
    d["boot"]=bootId;d["firmware"]=FIRMWARE_VERSION;
    d["phoneLinks"]=true;
    d["clock"]=clockText();
    if(timeSet)d["syncAge"]=(millis()-syncedAt)/1000;
    d["revision"]=revision;d["writable"]=inventoryWritable();
    d["reader"]=nfcReady.load();
    d["led"]=rgbEnabled.load();
    d["nfc"]=scanCompleted && millis()-lastScanFinishedAt<3000?lastScannedId:String();
    if(fresh() && sampleTag==lastScannedId)d["gross"]=liveWeight;
    d["battery"]=batteryPercent();d["minutes"]=displayMinutes.load();
    d["decimals"]=weightDecimals;d["factor"]=requestedHxCalibration.load();
    d["ack"]=ack;d["result"]=feedback;
    if(d.overflowed() || !serializeJson(d,body))return;
  }
  WiFiClientSecure tls;
  tls.setPreSharedKey(device.c_str(),key.c_str());
  tls.setHandshakeTimeout(4);
  HTTPClient http;
  http.setConnectTimeout(2500);http.setTimeout(3000);http.setReuse(false);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if(!http.begin(tls,"https://"+host+":8443/v1/control"))return;
  http.addHeader("Content-Type","application/json");
  const int status=http.PUT(body);
  String response;
  if(status==200 && http.getSize()>2 && http.getSize()<=1536)response=http.getString();
  http.end();
  if(!response.length())return;
  JsonDocument cmd;
  if(deserializeJson(cmd,response) || cmd["boot"]!=bootId)return;
  const bool manual=cmd["action"]=="time";
  const bool clockOk=updateTime(cmd["utcMs"].as<uint64_t>(),manual);
  InventoryLock guard;
  String id=cmd["id"]|"";
  if(restartAt || action.length() || !id.length() || id==commandId)return;
  commandId=id;action=cmd["action"]|"";
  if(manual){finish(clockOk?"Systemzeit von Spulenwerk übernommen.":"Zeitübernahme fehlgeschlagen.");return;}
  base=cmd["revision"]|"";target=cmd["nfc"]|"";
  phoneLink=cmd["link"]|"";
  spoolName=cmd["spool"]|"";value=cmd["value"]|0.0F;
  queuedAt=millis();scanBefore=lastScanFinishedAt;previousSample=sampleNo;
}
