#include "App.h"
#include "Startup.h"
#include <WiFiClientSecure.h>
#include <WiFiUdp.h>
extern bool mirrorRolls();
extern bool localReadFailed;
static bool paired=false;
bool waitForRemoval=false;

namespace {
SemaphoreHandle_t mutex;
bool remote=false, ready=false, repaint=false, blocked=false;
bool versionConflict=false, restoreRequested=false;
bool serverConfirmed=false, requestFailed=false;
String conflictBackup;
String host, device, key, revision, pending, message="Lokal";
struct QueuedTag { String id,path; };
std::vector<QueuedTag> newTags;
bool queueError=false;

// Je ID eine separate Datei. Niemals einen gesperrten Snapshot verändern.
// Kopplungs-ID statt Tagtext als Verzeichnisname verwenden.
String queueDir() { return "/neu-"+device; }
void loadNewTags() {
  if(!SD.exists(queueDir()))return;
  File dir=SD.open(queueDir());
  if(!dir || !dir.isDirectory()){queueError=true;return;}
  for(File f=dir.openNextFile();f;f=dir.openNextFile()) {
    String path=f.path();
    if(!path.endsWith(".id"))continue;
    if(!f.size() || f.size()>144){queueError=true;continue;}
    String id=f.readString();
    if(id.length()!=f.size()){queueError=true;continue;}
    if(!tagQueued(id))newTags.push_back({id,path});
  }
}

// Erst nach bestätigtem GET und lokalem Spiegel aus der Warteliste nehmen.
// Vorhandene Rollen aus Spulenwerk haben immer Vorrang vor Platzhaltern.
void reconcileNewTags(bool confirmed) {
  bool added=false;
  for(auto it=newTags.begin();it!=newTags.end();) {
    if(findRoll(it->id)) {
      if(confirmed) {
        if(SD.remove(it->path)){it=newTags.erase(it);continue;}
        queueError=true;
      }
    } else {
      rolls.push_back({it->id,"Unbekannt","Unbekannt","#64748b",0,0});
      added=true;
    }
    ++it;
  }
  if(added && confirmed)inventoryChanged();
}
constexpr size_t limit=12288;
constexpr char journal[]="/inventory.pending";
constexpr char staging[]="/inventory.tmp";
constexpr char configFile[]="/server.json";

bool validName(const String &s) {
  if(s.isEmpty() || s.length()>32)return false;
  for(char c:s)if(!isalnum((unsigned char)c) && c!='-' && c!='_')return false;
  return true;
}

bool privateAddress(const String &s) {
  IPAddress ip;
  return s.indexOf(':')<0 && ip.fromString(s) && ip.toString()==s &&
    (ip[0]==10 || (ip[0]==172 && ip[1]>=16 && ip[1]<=31) ||
     (ip[0]==192 && ip[1]==168));
}

String snapshot() {
  JsonDocument d;
  d["schema"]=1;
  JsonArray rows=d["rolls"].to<JsonArray>();
  for(const auto &r:rolls) {
    JsonObject o=rows.add<JsonObject>();
    o["id"]=r.id; o["material"]=r.material; o["maker"]=r.maker;
    o["color"]=r.color; o["weight"]=r.weight; o["previous"]=r.previous;
    o["spoolWeight"]=r.spoolWeight; o["spoolType"]=r.spoolType;
  }
  JsonArray types=d["spools"].to<JsonArray>();
  for(const auto &s:spoolTypes) {
    JsonObject o=types.add<JsonObject>();
    o["name"]=s.name; o["weight"]=s.weight;
  }
  JsonArray makers=d["makers"].to<JsonArray>();
  for(const auto &m:customMakers)makers.add(m);
  JsonArray materials=d["materials"].to<JsonArray>();
  for(const auto &m:customMaterials)materials.add(m);
  String body;
  size_t size=measureJson(d);
  if(d.overflowed() || size>limit || !body.reserve(size+1))return "";
  serializeJson(d,body);
  return body.length()==size ? body : String();
}

bool install(const String &body) {
  JsonDocument d;
  if(deserializeJson(d,body) || d["schema"]!=1)return false;
  for(auto k:{"rolls","spools","makers","materials"})
    if(!d[k].is<JsonArray>())return false;
  std::vector<Roll> rows;
  std::vector<SpoolType> types;
  std::vector<String> makers,materials;
  for(JsonVariant o:d["rolls"].as<JsonArray>()) {
    for(auto k:{"id","maker","material","color","spoolType"})
      if(!o[k].is<const char*>())return false;
    for(auto k:{"weight","previous","spoolWeight"})
      if(!o[k].is<float>() || !isfinite(o[k].as<float>()))return false;
    Roll r;
    r.id=o["id"].as<String>(); r.material=o["material"].as<String>();
    r.maker=o["maker"].as<String>(); r.color=o["color"].as<String>();
    r.weight=o["weight"]; r.previous=o["previous"];
    r.spoolWeight=o["spoolWeight"]; r.spoolType=o["spoolType"].as<String>();
    if(!r.id.length() || r.spoolWeight<0)return false;
    for(auto &old:rows)if(old.id==r.id)return false;
    rows.push_back(r);
  }
  for(JsonVariant o:d["spools"].as<JsonArray>()) {
    if(!o["name"].is<const char*>() || !o["weight"].is<float>() ||
       o["weight"].as<float>()<0)return false;
    types.push_back({o["name"].as<String>(),o["weight"].as<float>()});
  }
  if(types.empty())return false;
  for(auto k:{"makers","materials"})for(JsonVariant v:d[k].as<JsonArray>()) {
    if(!v.is<const char*>())return false;
    (String(k)=="makers"?makers:materials).push_back(v.as<String>());
  }
  rolls.swap(rows); spoolTypes.swap(types);
  customMakers.swap(makers); customMaterials.swap(materials);
  if(!findRoll(activeId) && activeId!=lastScannedId)activeId="";
  spoolMenu=false;
  repaint=true;
  return true;
}

void stopSync(const char *reason) {
  blocked=true;
  repaint=true;
  message=reason;
  debugPrintln(reason);
}

// Nur eine offene Transaktion. Bei Neustart wird dieselbe Anfrage wiederholt.
bool queueSnapshot() {
  pending=snapshot();
  if(!pending.length()) { stopSync("Bestand zu groß oder Speicher knapp. Änderung nur im RAM."); return false; }
  String header=host+"\n"+device+"\n"+revision+"\n";
  File f=SD.open(staging,FILE_WRITE);
  bool ok=f && f.print(header)==header.length() && f.print(pending)==pending.length();
  f.close();
  if(!ok || !SD.rename(staging,journal)) {
    stopSync("SD-Schreibfehler. Änderung nur im RAM.");
    return false;
  }
  message="Übertragung ausstehend";
  return true;
}

// Nur bestätigte Bestände vom Server trennen. Die Rollen bleiben auf der SD.
bool unlinking=false, localFallback=false, workerStarted=false, refreshDue=false;
bool cleanupPairing() {
  for(const char *path:{"/server.new","/server.bak",configFile}) {
    if(SD.exists(path) && !SD.remove(path))return false;
  }
  if(preferences.getBool("remote",false) && !preferences.putBool("remote",false))return false;
  blocked=true;
  message="Entkoppelt. Neustart …";
  restartAt=millis()+5000;
  return true;
}

void unlinkDevice() {
  WiFiClientSecure tls;
  tls.setPreSharedKey(device.c_str(),key.c_str());
  tls.setHandshakeTimeout(5);
  HTTPClient http;
  http.setConnectTimeout(3500);
  http.setTimeout(5000);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  bool ok=WiFi.status()==WL_CONNECTED &&
          http.begin(tls,"https://"+host+":8443/v1/pairing") &&
          http.sendRequest("DELETE")==204;
  http.end();
  InventoryLock guard;
  if(ok && cleanupPairing())return;
  unlinking=false;
  localFallback=true;
  message=ok?"Zugang gesperrt. SD-Karte prüfen.":"Spulenwerk hat das Entkoppeln nicht bestätigt.";
}

void synchronize() {
  String outgoing,base;
  bool restoring=false;
  {
    InventoryLock guard;
    restoring=versionConflict && restoreRequested;
    if(blocked && !restoring)return;
    if(!restoring) {
      outgoing=pending; base=revision;
      if(outgoing.length()!=pending.length() || base!=revision)return;
    }
  }
  const bool writing=outgoing.length()>0;
  WiFiClientSecure tls;
  tls.setPreSharedKey(device.c_str(),key.c_str());
  tls.setHandshakeTimeout(5);
  HTTPClient http;
  http.setConnectTimeout(3500);
  http.setTimeout(5000);
  http.setReuse(false);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if(!http.begin(tls,"https://"+host+":8443/v1/inventory")){
    InventoryLock guard;
    requestFailed=true;
    if(restoring){restoreRequested=false;message="Verbindung fehlgeschlagen. Änderung bleibt gesichert.";}
    return;
  }
  const char *headers[]={"ETag"};
  http.collectHeaders(headers,1);
  if(writing)http.addHeader("Content-Type","application/json");
  if(base.length())http.addHeader(writing?"If-Match":"If-None-Match","\""+base+"\"");
  else if(writing)http.addHeader("If-None-Match","*");
  int status=writing?http.PUT(outgoing):http.GET();
  String tag=http.header("ETag");
  int size=http.getSize();
  String body;
  if(!writing && status==200 && size>0 && size<=int(limit))body=http.getString();
  http.end();
  tls.stop();

  InventoryLock guard;
  if(unlinking || (blocked && !restoring))return;
  serverConfirmed=status==200 || status==204 || status==304 || status==412;
  requestFailed=!serverConfirmed;
  // Bei 412 nur nach ausdrücklicher Auswahl ein unbedingtes GET zulassen.
  // Das Original bleibt bis nach der Prüfung und SD-Speicherung erhalten.
  if(restoring) {
    restoreRequested=false;
    if(status!=200 || !SD.exists(journal)) {
      message="Serverbestand nicht geladen. Konflikt bleibt bestehen.";
      return;
    }
  }
  // Ein zwischenzeitlich lokal geänderter Stand hat Vorrang vor einem alten GET.
  if(!restoring && !writing && pending.length())return;
  if(status==412 && writing) {
    versionConflict=true;
    stopSync("Versionskonflikt. NFC-Lesen bleibt aktiv. Offene Änderung auf SD.");
    return;
  }
  if(!writing && status==304 && ready) { localFallback=false;message="Synchronisiert"; return; }
  if(!writing && status==204 && !ready && !base.length()) {
    if(!SD.exists("/vor-pairing.json") && SD.exists(DB_FILE)) {
      // Das Original unverändert sichern, nicht nur den letzten SD-Schreibstand.
      File src=SD.open(DB_FILE);
      File dst=SD.open("/vor-pairing.tmp",FILE_WRITE);
      size_t remaining=src?src.size():0;
      bool ok=src && dst && remaining>0;
      uint8_t bytes[256];
      while(ok && remaining) {
        size_t n=src.read(bytes,min(remaining,sizeof(bytes)));
        ok=n && n<=remaining && dst.write(bytes,n)==n;
        if(ok)remaining-=n;
      }
      src.close();dst.close();
      if(!ok || !SD.rename("/vor-pairing.tmp","/vor-pairing.json")){
        stopSync("SD-Sicherung fehlgeschlagen");return;
      }
    }
    queueSnapshot();
    return;
  }
  if(status!=200 || !tag.startsWith("\"") || !tag.endsWith("\"") ||
     tag.length()<3 || !validName(tag.substring(1,tag.length()-1))) {
    message=String(writing?"Ausstehend":"Abruf fehlgeschlagen")+" (HTTP/TLS "+String(status)+")";
    return;
  }
  if(writing) {
    if(!SD.remove(journal)) { stopSync("SD-Bestätigung fehlgeschlagen"); return; }
    pending="";
    // Nach dem Import kann der Server zusätzliche Rollen enthalten.
    revision="";ready=false;refreshDue=true;message="Bestand wird abgeglichen";return;
  } else if(size<=0 || size>int(limit) || body.length()!=size || !install(body)) {
    requestFailed=true;
    message="Serverbestand ungültig oder zu groß";
    return;
  }
  {
    if(!mirrorRolls()){stopSync("SD-Abgleich fehlgeschlagen");return;}
    for(auto k:{"makers","materials","spoolTypes"}) {
      String value;
      if(String(k)=="spoolTypes")value=spoolsJson();
      else for(const auto &item:(String(k)=="makers"?customMakers:customMaterials)){
        if(value.length())value+='\n';
        value+=item;
      }
      if(value!=preferences.getString(k,"") && preferences.putString(k,value)!=value.length()){
        stopSync("Auswahllisten konnten nicht gespeichert werden");return;
      }
    }
  }
  if(restoring) {
    String backup="/konflikt-"+String(esp_random(),HEX)+".pending";
    if(SD.exists(backup) || !SD.rename(journal,backup)) {
      stopSync("SD-Sicherung fehlgeschlagen. Konflikt bleibt bestehen.");
      return;
    }
    conflictBackup=backup;
    waitForRemoval=activeId.length() && !findRoll(activeId);
    pending="";
    versionConflict=false;
    blocked=false;
  }
  revision=tag.substring(1,tag.length()-1);
  refreshDue=false;
  localFallback=false;
  ready=true;
  message="Synchronisiert";
  reconcileNewTags(true);
  if(findRoll(activeId))waitForRemoval=false;
}

void worker(void*) {
  uint32_t last=0;
  for(;;) {
    bool urgent,detach,control;
    {
      InventoryLock guard;
      detach=unlinking && !restartAt;
      urgent=!ready || pending.length();
      control=paired && !unlinking && !restartAt;
      if(!unlinking && !localFallback && !blocked && WiFi.status()!=WL_CONNECTED)message="WLAN fehlt";
    }
    if(detach)unlinkDevice();
    else if(WiFi.status()==WL_CONNECTED) {
      if(urgent || millis()-last>=30000) {
        synchronize();
        last=millis();
      }
      if(control)pollRemote(host,device,key,revision);
    }
    vTaskDelay(pdMS_TO_TICKS(1500));
  }
}
}

InventoryLock::InventoryLock() { if(mutex)xSemaphoreTakeRecursive(mutex,portMAX_DELAY); }
InventoryLock::~InventoryLock() { if(mutex)xSemaphoreGiveRecursive(mutex); }
bool serverMode() { return remote; }
Startup::Link Startup::inventoryLink() {
  InventoryLock guard;
  return classify(remote,paired && workerStarted,blocked,versionConflict,
                  WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())!=0,
                  ready,serverConfirmed,requestFailed);
}
bool tagQueued(const String &id) {
  for(const auto &item:newTags)if(item.id==id)return true;
  return false;
}

bool queueNewTag(const String &id) {
  if(tagQueued(id))return true;
  if(!paired || !sdReady || !workerStarted || unlinking || restartAt ||
     !validName(device) || !id.length() || id.length()>144)return false;
  const String dir=queueDir();
  const String path=dir+"/"+String(esp_random(),HEX)+".id";
  if((!SD.exists(dir) && !SD.mkdir(dir)) || SD.exists(path)){
    queueError=true;return false;
  }
  File f=SD.open(dir+"/new.tmp",FILE_WRITE);
  bool ok=f && f.print(id)==id.length();
  f.close();
  if(!ok || !SD.rename(dir+"/new.tmp",path)){
    queueError=true;return false;
  }
  newTags.push_back({id,path});
  queueError=false;
  return true;
}
String currentRevision() { return revision; }
void requestRemoteRefresh() { if(inventoryWritable()){revision="";ready=false;} }
bool privateAddressAllowed(const String &address) { return privateAddress(address); }
int inventoryResult() { return blocked ? 507 : pending.length() ? 202 : 200; }
bool inventoryWritable() { return !blocked && !unlinking && (!remote || (ready && !pending.length())); }
void inventoryChanged() { if(remote && inventoryWritable())queueSnapshot(); }
void refreshInventoryDisplay() { if(repaint) { repaint=false; draw(); } }

void beginInventory() {
  mutex=xSemaphoreCreateRecursiveMutex();
  // Der Modus bleibt bei fehlender Karte erhalten, um getrennte Bestände zu schützen.
  remote=preferences.getBool("remote",false);
  if(sdReady && SD.exists(configFile)) {
    File file=SD.open(configFile);
    JsonDocument cfg;
    if(!file || file.size()>1024 || deserializeJson(cfg,file)) {
      remote=true; stopSync("server.json ungültig"); return;
    }
    if(cfg["mode"]=="local")remote=false;
    else if(cfg["mode"]=="server") {
      remote=true;
      host=cfg["ip"]|""; device=cfg["device"]|""; key=cfg["psk"]|"";
      paired=cfg["spulenwerk"]|false;
      if(!privateAddress(host) || !validName(device) || key.length()!=64 ||
         strspn(key.c_str(),"0123456789abcdefABCDEF")!=64) {
        stopSync("IP, Geräte-ID oder Schlüssel ungültig"); return;
      }
    } else { remote=true; stopSync("Unbekannter Speichermodus"); return; }
    if(preferences.getBool("remote",false)!=remote)preferences.putBool("remote",remote);
  }
  if(!remote)return;
  if(!paired){stopSync("Alte Serverkonfiguration entfernen");return;}
  if(localReadFailed){stopSync("Lokale filament.json nicht lesbar");return;}
  if(!mutex || !sdReady || !key.length()) { stopSync("SD-Karte mit server.json erforderlich"); return; }
  message="Verbinde …";
  if(SD.exists(staging)) { stopSync("Unvollständige SD-Transaktion. inventory.tmp prüfen."); return; }
  if(SD.exists(journal)) {
    File f=SD.open(journal);
    if(!f || f.size()>limit+128 || f.readStringUntil('\n')!=host || f.readStringUntil('\n')!=device) {
      stopSync("Ausstehende Transaktion prüfen"); return;
    }
    revision=f.readStringUntil('\n');
    pending=f.readString();
    if((revision.length() && !validName(revision)) || !install(pending)) {
      stopSync("Ungültige Transaktion"); return;
    }
  }
  loadNewTags();
  reconcileNewTags(false);
  if(xTaskCreatePinnedToCore(worker,"Inventory",12288,nullptr,1,nullptr,0)!=pdPASS)
    stopSync("Zu wenig Speicher für Serververbindung");
  else workerStarted=true;
}

void inventoryRoutes() {
  server.on("/api/inventory/pair",HTTP_POST,[](AsyncWebServerRequest *q){
    InventoryLock guard;
    if(!sdReady || WiFi.status()!=WL_CONNECTED || !q->hasHeader("X-Setup")) {
      q->send(400,"text/plain","SD-Karte und WLAN erforderlich."); return;
    }
    if(remote || restartAt){q->send(409);return;}
    if(localReadFailed) {q->send(409,"text/plain","filament.json auf SD pruefen.");return;}
    if(SD.exists(journal) || SD.exists(staging)) {
      q->send(409,"text/plain","Offene Synchronisierung zuerst abschliessen.");return;
    }
    if(!preferences.putBool("startPair",true)) { q->send(500); return; }
    blocked=true;
    restartAt=millis()+1500;
    q->send(200);
  });
  server.on("/api/inventory/unpair",HTTP_POST,[](AsyncWebServerRequest *q){
    InventoryLock guard;
    if(!q->hasHeader("X-Setup") || !sdReady || !remote || unlinking || restartAt){
      q->send(409,"text/plain","Kopplung und SD-Karte prüfen.");return;
    }
    if(pending.length() || !newTags.empty() || refreshDue || SD.exists(journal) || SD.exists(staging)){
      q->send(409,"text/plain","Erst die offene Synchronisierung abschließen.");return;
    }
    if(q->hasParam("local")){
      if(!localFallback && workerStarted){q->send(409);return;}
      if(!cleanupPairing()){q->send(500,"text/plain","SD-Karte prüfen.");return;}
      unlinking=true;
      q->send(200);return;
    }
    if(!workerStarted){q->send(409);return;}
    unlinking=true;
    message="Entkopplung läuft …";
    q->send(202);
  });
  server.on("/api/inventory/resolve",HTTP_POST,[](AsyncWebServerRequest *q){
    InventoryLock guard;
    if(!q->hasHeader("X-Setup") || !versionConflict || restoreRequested ||
       !workerStarted || !pending.length() || !SD.exists(journal) || restartAt) {
      q->send(409,"text/plain","Konflikt und SD-Karte prüfen.");return;
    }
    if(WiFi.status()!=WL_CONNECTED){q->send(503,"text/plain","WLAN fehlt.");return;}
    restoreRequested=true;
    message="Spulenwerk-Bestand wird geladen …";
    q->send(202);
  });
  server.on("/api/inventory/status",HTTP_GET,[](AsyncWebServerRequest *q){
    InventoryLock guard;
    JsonDocument d;
    d["mode"]=paired?"Spulenwerk":remote?"Verbindung prüfen":"Lokal";
    d["paired"]=remote;
    d["unlinking"]=unlinking;
    d["restarting"]=restartAt!=0;
    d["fallback"]=localFallback || (remote && !workerStarted);
    d["status"]=message;
    d["pending"]=pending.length()>0;
    d["writable"]=inventoryWritable();
    d["conflict"]=versionConflict;
    d["queued"]=newTags.size();
    d["queueError"]=queueError;
    d["restoring"]=restoreRequested;
    d["backup"]=conflictBackup;
    d["reader"]=nfcReady;
    d["tag"]=lastScannedId;
    String s; serializeJson(d,s);
    q->send(200,"application/json",s);
  });
}

extern bool startPortal(String &code,String &fingerprint);
static std::atomic<uint32_t> exitAt{0};
void finishSetup() { exitAt=millis()+2000; }

String savePairing(const String &ip,const String &id,const String &psk) {
  if(exitAt.load())return "Neustart läuft.";
  if(!privateAddress(ip) || !validName(id) || psk.length()!=64 ||
     strspn(psk.c_str(),"0123456789abcdefABCDEF")!=64)return "Kopplung ungültig";
  if(SD.exists(journal) || SD.exists(staging))return "Offene Synchronisierung";
  JsonDocument cfg;
  cfg["mode"]="server"; cfg["spulenwerk"]=true;
  cfg["ip"]=ip; cfg["device"]=id; cfg["psk"]=psk;
  const char *tmp="/server.new",*bak="/server.bak";
  File f=SD.open(tmp,FILE_WRITE);
  bool ok=f && serializeJson(cfg,f)==measureJson(cfg);
  f.close();
  if(!ok)return "Schreiben auf SD fehlgeschlagen.";
  if(SD.exists(bak) && !SD.remove(bak))return "SD-Sicherung prüfen.";
  if(SD.exists(configFile) && !SD.rename(configFile,bak))return "SD-Sicherung fehlgeschlagen.";
  if(!SD.rename(tmp,configFile)) {
    if(SD.exists(bak))SD.rename(bak,configFile);
    return "Speichern fehlgeschlagen.";
  }
  if(SD.exists(bak))SD.remove(bak);
  finishSetup();
  return "RESTART";
}

void runInventorySetup() {
  if(sdReady && !SD.exists(configFile) && SD.exists("/server.bak"))
    SD.rename("/server.bak",configFile);
  if(!preferences.getBool("startPair",false))return;
  preferences.remove("startPair");
  if(!sdReady || WiFi.status()!=WL_CONNECTED)return;
  String code,hash;
  screen.fillScreen(TFT_BLACK);
  screen.setTextDatum(TL_DATUM);
  screen.setTextFont(1);
  screen.setTextSize(2);
  screen.setTextColor(TFT_WHITE,TFT_BLACK);
  if(!startPortal(code,hash)) {
    screen.drawString("HTTPS Fehler",10,20);
    digitalWrite(PIN_TFT_BL,HIGH);
    delay(5000);
    ESP.restart();
  }
  screen.drawString("Spulenwerk Pairing",10,10);
  screen.drawString(WiFi.localIP().toString(),10,40);
  screen.drawString("PIN  "+code,10,75);
  screen.drawString("SHA-256",10,110);
  for(int i=0;i<4;i++)screen.drawString(hash.substring(i*16,i*16+16),10,140+i*24);
  screen.drawString("Timeout 5 min",10,250);
  digitalWrite(PIN_TFT_BL,HIGH);
  uint32_t start=millis();
  WiFiUDP udp;
  String hello="SPULENWERK/1 "+hash;
  udp.begin(42101);
  uint32_t last=start-3000;
  while(millis()-start<300000UL && (!exitAt.load() || millis()<exitAt.load())) {
    if(millis()-last>=2500) {
      last=millis();
      udp.beginPacket(WiFi.broadcastIP(),42100);
      udp.print(hello);
      udp.endPacket();
    }
    delay(100);
  }
  ESP.restart();
}
