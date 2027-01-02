#include "App.h"
#ifdef HOSYOND
static auto &cardFS=SD_MMC;
#else
static auto &cardFS=SD;
#endif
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
bool versionConflict=false, restoreRequested=false,syncInProgress=false;
bool serverConfirmed=false, requestFailed=false;
String conflictBackup;
String host, device, key, revision, pending, message="Lokal";
struct QueuedTag { String id,path; };
std::vector<QueuedTag> newTags;
bool queueError=false;
constexpr char loginKey[]="swLogin";
bool withCard=false, initialCard=false;

bool storeLogin(JsonDocument &cfg){
  String record;
  if(cfg.overflowed() || !serializeJson(cfg,record) || record.length()!=measureJson(cfg))return false;
  return preferences.putString(loginKey,record)==record.length();
}

// Je ID eine separate Datei. Niemals einen gesperrten Snapshot verändern.
// Kopplungs-ID statt Tagtext als Verzeichnisname verwenden.
String queueDir() { return "/neu-"+device; }
void loadNewTags() {
  if(!cardFS.exists(queueDir()))return;
  File dir=cardFS.open(queueDir());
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
        if(it->path.isEmpty() || cardFS.remove(it->path)){it=newTags.erase(it);continue;}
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
  if(!withCard){
    message="Übertragung ausstehend – bis zur Bestätigung nicht ausschalten";
    return true;
  }
  String header=host+"\n"+device+"\n"+revision+"\n";
  File f=cardFS.open(staging,FILE_WRITE);
  bool ok=f && f.print(header)==header.length() && f.print(pending)==pending.length();
  f.close();
  if(!ok || !cardFS.rename(staging,journal)) {
    stopSync("SD-Schreibfehler. Änderung nur im RAM.");
    return false;
  }
  message="Übertragung ausstehend";
  return true;
}

// Nur bestätigte Bestände vom Server trennen. Die Rollen bleiben auf der SD.
bool unlinking=false, localFallback=false, workerStarted=false, refreshDue=false;
bool cleanupPairing() {
  if(withCard && cardFS.exists("/sw-"+device+".id"))cardFS.remove("/sw-"+device+".id");
  if(withCard)for(const char *path:{"/server.new","/server.bak",configFile}) {
    if(cardFS.exists(path) && !cardFS.remove(path))return false;
  }
  if(preferences.getBool("remote",false) && !preferences.putBool("remote",false))return false;
  if(preferences.isKey(loginKey) && !preferences.remove(loginKey))return false;
  if(!preferences.putBool("swDetached",true))return false;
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

// Lifetime extends through the TLS request and application of its response.
// A restart cannot race a GET that installs a new snapshot or a pending PUT.
struct SyncRestartGuard {
  bool active=false;
  ~SyncRestartGuard(){if(active){InventoryLock guard;syncInProgress=false;}}
};
void synchronize() {
  SyncRestartGuard sync;
  String outgoing,base;
  bool restoring=false;
  {
    InventoryLock guard;
    if(restartAt||syncInProgress)return;
    syncInProgress=true;sync.active=true;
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
    if(status!=200 || (withCard && !cardFS.exists(journal))) {
      message="Serverbestand nicht geladen. Konflikt bleibt bestehen.";
      return;
    }
  }
  // Ein zwischenzeitlich lokal geänderter Stand hat Vorrang vor einem alten GET.
  if(!restoring && !writing && pending.length())return;
  if(status==412 && writing) {
    versionConflict=true;
    stopSync(withCard?"Versionskonflikt. Offene Änderung auf SD.":"Versionskonflikt. Offene Änderung nur im RAM.");
    return;
  }
  if(!writing && status==304 && ready) { localFallback=false;message="Synchronisiert"; return; }
  if(!writing && status==204 && !ready && !base.length()) {
    if(initialCard && !withCard){
      stopSync("Erstabgleich offen. Ursprüngliche SD einsetzen und neu starten.");return;
    }
    if(!withCard){
      // Spulenwerk 1.27 erwartet beim ersten Kontakt einen Initialimport.
      // Keine lokalen Vorlagen oder alten Rollen in den Server übernehmen.
      pending=R"({"schema":1,"rolls":[],"makers":[],"materials":[],"spools":[{"name":"Standard","weight":0}]})";
      message="Serverbestand wird angefordert";
      return;
    }
    const String backup="/vor-"+device+".json";
    if(!cardFS.exists(backup) && cardFS.exists(DB_FILE)) {
      // Das Original unverändert sichern, nicht nur den letzten SD-Schreibstand.
      File src=cardFS.open(DB_FILE);
      File dst=cardFS.open("/vor-pairing.tmp",FILE_WRITE);
      size_t remaining=src?src.size():0;
      bool ok=src && dst && remaining>0;
      uint8_t bytes[256];
      while(ok && remaining) {
        size_t n=src.read(bytes,min(remaining,sizeof(bytes)));
        ok=n && n<=remaining && dst.write(bytes,n)==n;
        if(ok)remaining-=n;
      }
      src.close();dst.close();
      if(!ok || !cardFS.rename("/vor-pairing.tmp",backup)){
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
    if(withCard && !cardFS.remove(journal)) { stopSync("SD-Bestätigung fehlgeschlagen"); return; }
    pending="";
    // Nach dem Import kann der Server zusätzliche Rollen enthalten.
    revision="";ready=false;refreshDue=true;message="Bestand wird abgeglichen";return;
  } else if(size<=0 || size>int(limit) || body.length()!=size || !install(body)) {
    requestFailed=true;
    message="Serverbestand ungültig oder zu groß";
    return;
  }
  if(withCard){
    if(!mirrorRolls()){stopSync("SD-Abgleich fehlgeschlagen");return;}
    for(auto k:{"makers","materials","spoolTypes"}) {
      String value;
      if(String(k)=="spoolTypes")value=spoolsJson();
      else for(const auto &item:(String(k)=="makers"?customMakers:customMaterials)){
        if(value.length())value+='\n';
        value+=item;
      }
      if(value!=(preferences.isKey(k)?preferences.getString(k,""):String()) && preferences.putString(k,value)!=value.length()){
        stopSync("Auswahllisten konnten nicht gespeichert werden");return;
      }
    }
  }
  if(restoring) {
    if(withCard){
    String backup="/konflikt-"+String(esp_random(),HEX)+".pending";
    if(cardFS.exists(backup) || !cardFS.rename(journal,backup)) {
      stopSync("SD-Sicherung fehlgeschlagen. Konflikt bleibt bestehen.");
      return;
    }
    conflictBackup=backup;
    }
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
    // Serve confirmed AMS jobs before starting another potentially long
    // inventory or remote-control request.
    Ams::background();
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
    for(int i=0;i<15;i++){
      vTaskDelay(pdMS_TO_TICKS(100));
      Ams::background();
    }
  }
}
}

InventoryLock::InventoryLock() { if(mutex)xSemaphoreTakeRecursive(mutex,portMAX_DELAY); }
bool inventoryWorkerRunning(){return workerStarted;}
InventoryLock::~InventoryLock() { if(mutex)xSemaphoreGiveRecursive(mutex); }
bool serverMode() { return remote; }
bool usesCard(){return remote?withCard:sdReady;}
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
  if(!paired || !workerStarted || unlinking || restartAt ||
     !validName(device) || !id.length() || id.length()>144)return false;
  if(!withCard){
    if(!inventoryWritable())return false;
    newTags.push_back({id,""});
    return true;
  }
  const String dir=queueDir();
  const String path=dir+"/"+String(esp_random(),HEX)+".id";
  if((!cardFS.exists(dir) && !cardFS.mkdir(dir)) || cardFS.exists(path)){
    queueError=true;return false;
  }
  File f=cardFS.open(dir+"/new.tmp",FILE_WRITE);
  bool ok=f && f.print(id)==id.length();
  f.close();
  if(!ok || !cardFS.rename(dir+"/new.tmp",path)){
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
bool scaleServerOnline(){
  return remote && WiFi.isConnected() && serverConfirmed && !requestFailed;
}
bool inventoryRestartBusy(){return syncInProgress||unlinking||restoreRequested||pending.length()||!newTags.empty();}
bool inventoryWritable() {
  return !restartAt && !blocked && !unlinking && (!remote || (ready && !pending.length() &&
    (withCard || (WiFi.isConnected() && serverConfirmed && !requestFailed))));
}
void inventoryChanged() { if(remote && inventoryWritable())queueSnapshot(); }
void refreshInventoryDisplay() { if(repaint) { repaint=false; draw(); } }

void beginInventory() {
  mutex=xSemaphoreCreateRecursiveMutex();
  // Serverzugang im ESP32. Ältere Kopplungen einmalig von der SD übernehmen.
  remote=preferences.getBool("remote",false);
  const bool internal=preferences.isKey(loginKey);
  const bool legacy=!internal && sdReady && !preferences.getBool("swDetached",false) &&
                    cardFS.exists(configFile);
  if(internal || legacy){
    JsonDocument cfg;
    bool valid=false;
    if(internal){
      valid=!deserializeJson(cfg,preferences.getString(loginKey));
    }else{
      File file=cardFS.open(configFile);
      valid=file && file.size()<=1024 && !deserializeJson(cfg,file);
    }
    if(!valid){remote=true;stopSync("Kopplungsdaten ungültig");return;}
    if(!internal && cfg["mode"]=="local")remote=false;
    else if(cfg["mode"]=="server"){
      remote=true;
      host=cfg["ip"]|""; device=cfg["device"]|""; key=cfg["psk"]|"";
      if(!(cfg["spulenwerk"]|false) || !privateAddress(host) || !validName(device) ||
         key.length()!=64 || strspn(key.c_str(),"0123456789abcdefABCDEF")!=64){
        stopSync("Kopplung prüfen");return;
      }
      initialCard=legacy || (cfg["card"]|false);
      withCard=initialCard && sdReady;
      // Eine fremde Karte niemals mit dem Serverbestand überschreiben.
      if(withCard && !legacy)withCard=cardFS.exists("/sw-"+device+".id");
      if(legacy){
        File marker=cardFS.open("/sw-"+device+".id",FILE_WRITE);
        if(!marker || marker.print(device)!=device.length()){
          stopSync("SD-Karte nicht beschreibbar");return;
        }
        marker.close();
        cfg["card"]=true;
        if(!storeLogin(cfg)){stopSync("Interner Speicher voll");return;}
        cardFS.remove(configFile);
      }
      paired=true;
    }else{remote=true;stopSync("Unbekannter Speichermodus");return;}
    if(preferences.getBool("remote",false)!=remote)preferences.putBool("remote",remote);
  }
  if(!remote)return;
  if(!paired){stopSync("Bisherige SD für Übernahme einsetzen oder lokal entkoppeln");return;}
  if(!withCard){
    rolls.clear();customMakers.clear();customMaterials.clear();spoolTypes.clear();
  }
  if(withCard && localReadFailed){stopSync("Lokale filament.json nicht lesbar");return;}
  if(!mutex || !key.length()) { stopSync("Serverzugang nicht bereit"); return; }
  message="Verbinde …";
  if(withCard && cardFS.exists(staging)) { stopSync("Unvollständige SD-Transaktion. inventory.tmp prüfen."); return; }
  if(withCard && cardFS.exists(journal)) {
    File f=cardFS.open(journal);
    if(!f || f.size()>limit+128 || f.readStringUntil('\n')!=host || f.readStringUntil('\n')!=device) {
      stopSync("Ausstehende Transaktion prüfen"); return;
    }
    revision=f.readStringUntil('\n');
    pending=f.readString();
    if((revision.length() && !validName(revision)) || !install(pending)) {
      stopSync("Ungültige Transaktion"); return;
    }
  }
  if(withCard)loadNewTags();
  reconcileNewTags(false);
  if(xTaskCreatePinnedToCore(worker,"Inventory",12288,nullptr,1,nullptr,0)!=pdPASS)
    stopSync("Zu wenig Speicher für Serververbindung");
  else workerStarted=true;
}

// One pairing path for the LCD and the web interface. Caller holds InventoryLock.
String startScalePairing(){
  if(remote || restartAt)return "Bereits verbunden oder Neustart";
  if(sdReady && localReadFailed)return "SD-Karte und Bestand pruefen";
  if(WiFi.status()!=WL_CONNECTED)return "WLAN fehlt";
  if(!newTags.empty() || pending.length() || (sdReady && (cardFS.exists(journal) || cardFS.exists(staging))))
    return "Synchronisierung noch offen";
  if(!preferences.putBool("pairCard",sdReady))return "Speichern fehlgeschlagen";
  if(!preferences.putBool("startPair",true))return "Speichern fehlgeschlagen";
  blocked=true;
  restartAt=millis()+1500;
  return "";
}

bool terminalLogin(String &ip,String &identity,String &secret){
  InventoryLock guard;
  if(!remote || !paired || !workerStarted || unlinking || restartAt)return false;
  ip=host;
  identity=device;
  secret=key;
  return ip.length() && identity.length() && secret.length()==64;
}

void inventoryRoutes() {
  server.on("/api/inventory/pair",HTTP_POST,[](AsyncWebServerRequest *q){
    InventoryLock guard;
    if(!q->hasHeader("X-Setup") || Ams::active()){q->send(409);return;}
    String error=startScalePairing();
    if(error.length()){q->send(409,"text/plain; charset=utf-8",error);return;}
    q->send(200);
  });
  server.on("/api/inventory/unpair",HTTP_POST,[](AsyncWebServerRequest *q){
    InventoryLock guard;
    if(!q->hasHeader("X-Setup") || !remote || unlinking || restartAt || Ams::active()){
      q->send(409,"text/plain","Kopplung prüfen.");return;
    }
    if(pending.length() || !newTags.empty() || refreshDue || (withCard && (cardFS.exists(journal) || cardFS.exists(staging)))){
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
       !workerStarted || !pending.length() || (withCard && !cardFS.exists(journal)) || restartAt) {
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
    d["card"]=usesCard();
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
    d["reader"]=nfcReady.load();
    d["tag"]=lastScannedId;
#ifdef HOSYOND
    d["nfcWrite"]=tagWriteStatus();
#endif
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
  if(id.startsWith("ams-"))return "INVALID";
  if(sdReady && (localReadFailed || cardFS.exists(journal) || cardFS.exists(staging)))
    return "SD-Bestand prüfen";
  JsonDocument cfg;
  cfg["mode"]="server"; cfg["spulenwerk"]=true;
  cfg["ip"]=ip; cfg["device"]=id; cfg["psk"]=psk;
  cfg["card"]=sdReady;
  if(sdReady){
    File marker=cardFS.open("/sw-"+id+".id",FILE_WRITE);
    if(!marker)return "SD nicht beschreibbar";
    bool complete=marker.print(id)==id.length();
    marker.close();
    if(!complete)return "SD nicht beschreibbar";
  }
  if(!storeLogin(cfg))return "Interner Speicher voll";
  finishSetup();
  return "RESTART";
}

void runInventorySetup() {
  if(sdReady && !preferences.isKey(loginKey) && !cardFS.exists(configFile) && cardFS.exists("/server.bak"))
    cardFS.rename("/server.bak",configFile);
  if(!preferences.getBool("startPair",false))return;
  preferences.remove("startPair");
  if(preferences.getBool("pairCard",false) && !sdReady){
    debugPrintln("[Pairing] Abbruch: SD-Karte für Erstimport fehlt");
    return;
  }
  if(WiFi.status()!=WL_CONNECTED || preferences.isKey(loginKey) || preferences.getBool("remote",false) ||
     (sdReady && (localReadFailed || cardFS.exists(journal) || cardFS.exists(staging))))return;
  String code,hash;
  screen.fillScreen(TFT_BLACK);
  screen.setTextDatum(TL_DATUM);
  screen.setTextFont(1);
  screen.setTextSize(2);
  screen.setTextColor(TFT_WHITE,TFT_BLACK);
  if(!startPortal(code,hash)) {
    screen.drawString("HTTPS Fehler",10,20);
    flushPanel(); digitalWrite(PIN_TFT_BL,HIGH);
    delay(5000);
    ESP.restart();
  }
  screen.drawString("Waage + AMS koppeln",10,10);
  screen.drawString(WiFi.localIP().toString(),10,40);
  screen.drawString("PIN  "+code,10,75);
  screen.drawString("SHA-256",10,110);
  for(int i=0;i<4;i++)screen.drawString(hash.substring(i*16,i*16+16),10,140+i*24);
  screen.drawString("Zeitfenster: 5 min",10,250);
  screen.drawString("Spulenwerk ab 1.27",10,300);
  screen.drawString("Geraete > Filamentwaagen",10,335);
  screen.drawString("Pairing starten",10,370);
  flushPanel(); digitalWrite(PIN_TFT_BL,HIGH);
  uint32_t start=millis();
  WiFiUDP udp;
  String hello="SPULENWERK/1 "+hash+" SCALE_AMS";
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
