#include "App.h"
#include <nvs.h>
#include <esp_err.h>

#include "web/WebPages.h"

const char INVENTORY_STATUS[] PROGMEM=R"HTML(
<script>
(()=>{
  const section=document.createElement('section');
  section.style.cssText='max-width:1000px;margin:12px auto;padding:12px;background:white;border-radius:10px;border:1px solid #cbd5e1';
  const status=document.createElement('strong');
  status.setAttribute('role','status');
  section.append(status);
  const reader=document.createElement('div'), resolve=document.createElement('button');
  let hasCard=false;
  resolve.hidden=true;
  resolve.style.display='none';
  resolve.textContent='Offene Änderung sichern und Spulenwerk-Stand laden';
  resolve.onclick=async()=>{
    if(!confirm(hasCard?'Serverbestand übernehmen? Die alte Änderung wird auf SD archiviert, nicht übertragen. Neue vorgemerkte NFC-IDs werden anschließend ergänzt. Vorher die Rolle abnehmen.':'Offene Änderung im Arbeitsspeicher verwerfen und den Serverbestand laden?'))return;
    resolve.disabled=true;
    try{
      const r=await fetch('/api/inventory/resolve',{method:'POST',headers:{'X-Setup':'1'}});
      if(!r.ok)throw Error(await r.text()||'Übernahme fehlgeschlagen');
    }catch(e){alert(e.message);resolve.disabled=false}
  };
  section.append(reader,resolve);
  const tools=document.querySelector('#tools');
  let showLink=()=>{};
  if(tools){
    tools.before(section);
    section.className='card';
    section.id='inventorySettings';
    const heading=document.createElement('h2');
    heading.textContent='Filamentverwaltung';
    section.prepend(heading);
    const note=document.createElement('p'), button=document.createElement('button');
    section.append(note,button);
    button.disabled=true;
    let busy=false, waiting=false, restart=false;
    showLink=state=>{
      if(waiting || busy)return;
      if(state.restarting && state.unlinking && !restart){
        restart=true;
        note.textContent='Entkoppelt. Die Waage startet im lokalen Betrieb neu.';
        setTimeout(()=>location.reload(),22000);
      }
      button.disabled=restart || state.unlinking || state.restarting;
      const unlink=state.paired, local=unlink && state.fallback;
      button.textContent=local?'Nur auf der Waage entkoppeln':unlink?'Von Spulenwerk entkoppeln':'Mit Spulenwerk koppeln';
      if(!restart)note.textContent=local?'Serverzugang in Spulenwerk unter Geräte separat prüfen und bei Bedarf entziehen.':
        unlink?(state.card?'Beim Entkoppeln bleibt der letzte synchronisierte Bestand auf der SD-Karte erhalten.':'Der Bestand bleibt in Spulenwerk. Ohne SD werden lokale Rollen nicht dauerhaft gespeichert.'):
        'Starte das Pairing auch in Spulenwerk unter Geräte. Beide Seiten haben fünf Minuten Zeit.';
      button.onclick=async()=>{
        if(unlink && !confirm(local?'Lokalen Schlüssel entfernen? Der Serverzugang kann weiterhin bestehen.':
          'Zugang für Waage und AMS entziehen? Der Serverbestand bleibt erhalten.'))return;
        busy=true;
        button.disabled=true;
        try{
          const path=unlink?'unpair'+(local?'?local=1':''):'pair';
          const r=await fetch('/api/inventory/'+path,{method:'POST',headers:{'X-Setup':'1'}});
          if(!r.ok)throw Error(await r.text()||'Vorgang fehlgeschlagen');
          waiting=!unlink;
          note.textContent=unlink?'Entkopplung läuft …':'Pairing gestartet. In Spulenwerk den Fingerabdruck mit dem LCD vergleichen und die PIN bestätigen. Nach dem Neustart Seite neu laden.';
        }catch(e){alert(e.message);button.disabled=false}
        finally{busy=false}
      };
    };
    const timer=document.createElement('div');timer.id='displayTimer';
    timer.innerHTML='<h3>Display</h3><label>Beleuchtung nach Minuten ausschalten<input type="number" min="0" max="1440" step="1" required disabled></label><p>0 = dauerhaft an. Die erste Berührung weckt nur das Display.</p><button disabled>Anzeigezeit speichern</button><output></output>';
    tools.append(timer);
    const input=timer.querySelector('input'), save=timer.querySelector('button'), result=timer.querySelector('output');
    fetch('/api/display').then(r=>r.json()).then(v=>{input.value=v.minutes;input.disabled=save.disabled=false});
    save.onclick=async()=>{
      if(!input.reportValidity())return;
      const r=await fetch('/api/display?minutes='+input.valueAsNumber,{method:'POST',headers:{'X-Setup':'1'}});
      result.textContent=r.ok?'Gespeichert':'Speichern fehlgeschlagen';
    };
    const rotation=document.createElement('div');rotation.id='displayRotation';
    rotation.innerHTML='<h3>Display-Ausrichtung</h3><label>Winkel <select disabled><option value="default">Config-Vorgabe</option><option value="0">0°</option><option value="90">90°</option><option value="180">180°</option><option value="270">270°</option></select></label><p>Die neue Ausrichtung wird beim nächsten Neustart übernommen.</p><button disabled>Ausrichtung speichern</button><output></output>';
    tools.append(rotation);
    const select=rotation.querySelector('select'),rotationSave=rotation.querySelector('button'),rotationResult=rotation.querySelector('output');
    const syncRotation=async()=>{
      try{
        const r=await fetch('/api/display/rotation',{cache:'no-store'});
        if(!r.ok)throw Error(await r.text()||('HTTP '+r.status));
        const v=await r.json();
        if(typeof v.override!=='boolean'||![0,90,180,270].includes(v.saved))throw Error('Ungueltige Antwort');
        select.value=v.override?String(v.saved):'default';
        rotationResult.textContent='Aktiv: '+v.active+'° | Config: '+v.default+'°';
        select.disabled=rotationSave.disabled=false;
      }catch(e){rotationResult.textContent='Display-Ausrichtung nicht verfügbar: '+e.message;}
    };
    rotationSave.onclick=async()=>{
      rotationSave.disabled=true;
      try{
        const r=await fetch('/api/display/rotation?degrees='+encodeURIComponent(select.value),{method:'POST',headers:{'X-Setup':'1'}});
        if(!r.ok)throw Error(await r.text()||('HTTP '+r.status));
        const v=await r.json();
        if(!v.ok||v.override!==(select.value!=='default')||v.saved!==(v.override?Number(select.value):v.default))throw Error('Speicherbestätigung ungültig');
        rotationResult.textContent='Im ESP gespeichert: '+v.saved+'° – bitte Waage neu starten.';
      }catch(e){rotationResult.textContent='Speichern fehlgeschlagen: '+e.message;}
      finally{rotationSave.disabled=false;}
    };
    syncRotation();
  }else (document.querySelector('header')||document.querySelector('h1')).after(section);
  async function update(){
    try {
      const state=await (await fetch('/api/inventory/status',{cache:'no-store'})).json();
      hasCard=state.card;
      resolve.textContent=hasCard?'Offene Änderung sichern und Spulenwerk-Stand laden':'Lokale Änderung verwerfen und Serverstand laden';
      showLink(state);
      reader.textContent=(state.reader?'PN532 bereit':'PN532 nicht bereit')+
        (state.tag?' · NFC: '+state.tag:'')+(state.queued?' · Neue Rollen ausstehend: '+state.queued:'')+
        (state.queueError?' · NFC-Sicherung fehlgeschlagen, SD prüfen':'')+
        (state.backup?' · SD-Sicherung: '+state.backup:'')+
        (state.nfcWrite==='pending'?' · NFC-Schreiben läuft':
         state.nfcWrite==='ok'?' · NFC-Schreiben abgeschlossen':
         state.nfcWrite==='failed'?' · NFC-Schreiben fehlgeschlagen, Tag prüfen':'');
      resolve.hidden=!state.conflict;
      resolve.style.display=state.conflict?'block':'none';
      resolve.disabled=!!state.restoring;
      if(state.paired && !tools){
        const form=document.querySelector('#spoolForm') || (location.pathname==='/spools' && document.querySelector('#f'));
        if(form){
          form.hidden=true;
          form.previousElementSibling.textContent='Spulentypen werden zentral in Spulenwerk verwaltet.';
          document.querySelectorAll('#spoolList button, #list button').forEach(b=>b.hidden=true);
        }
      }
      status.textContent='Filamentverwaltung · '+state.mode+(state.paired?(state.card?' + SD':' ohne SD'):'')+' · '+state.status+(state.paired && !state.card && state.pending?' · Nicht ausschalten':'')+(state.writable?'':' · Bearbeitung gesperrt');
      status.style.color=state.writable?'#075985':'#a34108';
    }catch{status.textContent='Speicherstatus nicht erreichbar';}
    setTimeout(update,3000);
  }
  update();
  const original=window.fetch;
  window.fetch=async (url,options)=>{
    const response=await original(url,options);
    if(typeof url==='string' && /^\/api\/(roll|spools|weigh)\b/.test(url) && ['POST','DELETE'].includes(options?.method)){
      if(!response.ok){alert('Speichern fehlgeschlagen. Bitte Speicherstatus prüfen.');throw Error('Speicherfehler');}
      if(response.status===202){
        const result=await response.clone().json().catch(()=>({}));
        status.textContent=result.nfc==='pending'?'Gewicht gespeichert · NFC-Schreiben ausstehend':'Server · Übertragung ausstehend';
      }
    }
    return response;
  };
})();
</script>)HTML";

// Aktueller Zustand für die AJAX-Statusanzeige im WebUI.
String statusJson()  {
  Roll*r=findRoll(activeId);
  float shownWeight=fabsf(liveWeight)<(weightDecimals?0.05F:0.5F)?0.0F:liveWeight;
  String weight=hxHasSample?String(shownWeight,static_cast<unsigned int>(weightDecimals)):String(0.0F,static_cast<unsigned int>(weightDecimals));
  weight.replace(".",",");
  String s="{\"weight\":\""+weight+"\",\"id\":\""+esc(activeId)+"\",\"material\":\""+esc(r?r->material:"")+"\",\"maker\":\""+esc(r?r->maker:"")+"\",\"time\":\""+clockText()+"\",\"internet\":"+(internetAvailable?"true":"false")+",\"battery\":"+String(batteryPercent())+",\"voltage\":"+String(batteryVoltage(),2)+",\"ip\":\""+(WiFi.status()==WL_CONNECTED?WiFi.localIP().toString():WiFi.softAPIP().toString())+"\"}";
  return s;
}
// Only the internal NVS partition, never the SD inventory.
static constexpr char rotationKey[]="lcdRotation";
static esp_err_t readRotation(nvs_handle_t handle,uint16_t &value,bool &saved) {
  value=DISPLAY_ROTATION_DEGREES;
  saved=false;
  uint16_t stored=0;
  esp_err_t err=nvs_get_u16(handle,rotationKey,&stored);
  if(err==ESP_ERR_NVS_NOT_FOUND)return ESP_OK;
  if(err!=ESP_OK)return err;
  if(!DisplayOrientation::valid(stored))return ESP_ERR_INVALID_STATE;
  value=stored;
  saved=true;
  return ESP_OK;
}
static void rotationError(AsyncWebServerRequest *q,const char *action,esp_err_t err){
  debugPrintf("[LCD] %s: %s (%d)\n",action,esp_err_to_name(err),int(err));
  q->send(500,"text/plain; charset=utf-8",String("Interner Flash: ")+esp_err_to_name(err));
}
// Guard OTA sessions as well as Update.isRunning(): the upload owns the updater
// until its final HTTP response is sent, including the interval after Update.end.
static AsyncWebServerRequest *otaOwner=nullptr;
static bool otaComplete=false;
static constexpr unsigned long restartDelayMs=2500;
static void rejectRestart(AsyncWebServerRequest *q,const char *reason){
  JsonDocument d;d["ok"]=false;d["error"]=reason;String body;serializeJson(d,body);q->send(409,"application/json",body);
}
void web()  {
  server.on(AsyncURIMatcher::exact("/api/system/restart"),HTTP_POST,[](AsyncWebServerRequest *q){
    if(!q->hasHeader("X-Setup")){q->send(400,"application/json","{\"ok\":false,\"error\":\"X-Setup fehlt\"}");return;}
    InventoryLock guard;
    if(restartAt){rejectRestart(q,"Ein Neustart ist bereits geplant.");return;}
    if(otaOwner||Update.isRunning()){rejectRestart(q,"Firmware-Update laeuft. Bitte abwarten.");return;}
    if(Ams::restartBusy()){rejectRestart(q,"AMS-Auftrag laeuft. Bitte abwarten.");return;}
#ifdef HOSYOND
    if(tagWriteBusy()){rejectRestart(q,"NFC-Schreibauftrag laeuft. Bitte abwarten.");return;}
#endif
    if(inventoryRestartBusy()){rejectRestart(q,"Bestandsabgleich oder Kopplung noch offen. Bitte abwarten.");return;}
    if(remoteRestartBusy()||tareRequested.load()||touchCalStep<4){rejectRestart(q,"Waagenauftrag oder Touch-Kalibrierung laeuft. Bitte abwarten.");return;}
    // All write guards use this same lock. Reserve the restart before replying;
    // loop() restarts only after the browser has time to receive the success.
    unsigned long deadline=millis()+restartDelayMs;if(!deadline)deadline=1;
    restartAt=deadline;
    debugPrintln("[SYSTEM] Web-Neustart geplant, keine Daten werden geloescht");
    q->send(200,"application/json","{\"ok\":true,\"restarting\":true,\"delayMs\":2500}");
  });
  server.on(AsyncURIMatcher::exact("/api/display"),HTTP_GET,[](AsyncWebServerRequest*q){
    q->send(200,"application/json",String("{\"minutes\":")+String(displayMinutes.load())+"}");
  });
  server.on(AsyncURIMatcher::exact("/api/display"),HTTP_POST,[](AsyncWebServerRequest*q){
    String v=q->arg("minutes");
    if(!q->hasHeader("X-Setup") || !v.length() || v.length()>4 ||
       strspn(v.c_str(),"0123456789")!=v.length() || v.toInt()>1440){q->send(400);return;}
    if(!preferences.putUInt("lcdMinutes",v.toInt())){q->send(500);return;}
    displayMinutes=v.toInt();
    q->send(200);
  });
  server.on(AsyncURIMatcher::exact("/api/display/rotation"),HTTP_GET,[](AsyncWebServerRequest*q){
    nvs_handle_t h;
    esp_err_t err=nvs_open("filament",NVS_READONLY,&h);
    uint16_t value=DISPLAY_ROTATION_DEGREES;bool saved=false;
    if(err==ESP_OK){err=readRotation(h,value,saved);nvs_close(h);}
    if(err!=ESP_OK){rotationError(q,"Rotation lesen",err);return;}
    JsonDocument doc;doc["active"]=displayOrientation*90;doc["saved"]=value;
    doc["default"]=DISPLAY_ROTATION_DEGREES;doc["override"]=saved;
    String result;serializeJson(doc,result);q->send(200,"application/json",result);
  });
  server.on(AsyncURIMatcher::exact("/api/display/rotation"),HTTP_POST,[](AsyncWebServerRequest*q){
    if(!q->hasHeader("X-Setup")){q->send(400,"text/plain","X-Setup fehlt");return;}
    InventoryLock guard;
    if(restartAt){rejectRestart(q,"Neustart laeuft.");return;}
    const String v=q->arg("degrees");
    const bool reset=v=="default";
    if(!reset&&v!="0"&&v!="90"&&v!="180"&&v!="270"){q->send(400,"text/plain","Ungueltiger Winkel");return;}
    const uint16_t desired=reset?DISPLAY_ROTATION_DEGREES:uint16_t(v.toInt());
    nvs_handle_t h;
    esp_err_t err=nvs_open("filament",NVS_READWRITE,&h);
    if(err!=ESP_OK){rotationError(q,"Rotation NVS oeffnen",err);return;}
    if(reset){
      err=nvs_erase_key(h,rotationKey);if(err==ESP_ERR_NVS_NOT_FOUND)err=ESP_OK;
    }else{
      err=nvs_set_u16(h,rotationKey,desired);
    }
    if(err==ESP_OK)err=nvs_commit(h);
    uint16_t actual=DISPLAY_ROTATION_DEGREES;bool saved=false;
    if(err==ESP_OK)err=readRotation(h,actual,saved);
    if(err==ESP_OK&&(actual!=desired||saved==reset))err=ESP_ERR_INVALID_STATE;
    nvs_close(h);
    if(err!=ESP_OK){rotationError(q,"Rotation speichern/pruefen",err);return;}
    debugPrintf("[LCD] NVS Rotation gespeichert: %u Grad (%s)\n",unsigned(actual),saved?"override":"default");
    JsonDocument doc;doc["ok"]=true;doc["saved"]=actual;doc["override"]=saved;
    doc["active"]=displayOrientation*90;doc["default"]=DISPLAY_ROTATION_DEGREES;
    String result;serializeJson(doc,result);q->send(200,"application/json",result);
  });
  inventoryRoutes();
  server.on("/",HTTP_GET,[](AsyncWebServerRequest*q) {
    if(wifiSetupMode) {
      q->send(200,"text/html; charset=utf-8",WIFI_SETUP);
      return;
    }
    AsyncResponseStream*r=q->beginResponseStream("text/html; charset=utf-8");
    r->print(DASHBOARD3);
    r->print(COLOR_STYLE);
    r->print(WEB_ACTIONS);
    r->print(WEB_CUSTOM_OPTIONS);
    r->print(WEB_EDIT_PRESERVE);
    r->print(WEB_LOCK_EDIT_DROPDOWNS);
    r->print(WEB_ACTIVE_HIGHLIGHT);
    r->print(WEB_SPOOL_WEIGHT);
    r->print(WEB_SPOOL_TYPES);
    r->print(WEB_SPOOL_NAV);
    r->print(WEB_WEIGHT_FORMAT);
    r->print(INVENTORY_STATUS);
    q->send(r);
  });
  server.on("/spools",HTTP_GET,[](AsyncWebServerRequest*q) {
    auto *r=q->beginResponseStream("text/html; charset=utf-8");
    r->print(SPOOLS_PAGE);
    r->print(INVENTORY_STATUS);
    q->send(r);
  });
  server.on("/setup",HTTP_GET,[](AsyncWebServerRequest*q) {
    q->send(200,"text/html; charset=utf-8",WIFI_SETUP);
  });
  server.on("/settings",HTTP_GET,[](AsyncWebServerRequest*q) {
    AsyncResponseStream*r=q->beginResponseStream("text/html; charset=utf-8");
    r->print(SETTINGS);
    r->print(SETTINGS_EXT);
    r->print(SETTINGS_SYNC);
    r->print(SETTINGS_NET);
    r->print(SETTINGS_NTP_VALUE);
    r->print(SETTINGS_TOUCH);
    r->print(SETTINGS_WEIGHT_FORMAT);
    r->print("<script type=\"application/json\" id=\"rgbLedTexts\">");
    r->print(LangDE::LED_UI_JSON);
    r->print("</script>");
    r->print(SETTINGS_LED);
    r->print(SETTINGS_HX711);
    r->print(INVENTORY_STATUS);
    r->print(SETTINGS_TABS);
    r->printf("<p id=\"settingsFirmware\">Firmware-Version: %s</p></body></html>",FIRMWARE_VERSION);
    q->send(r);
  });
  server.on("/api/status",HTTP_GET,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    q->send(200,"application/json",statusJson());
  });
  server.on("/api/wifi/networks",HTTP_GET,[](AsyncWebServerRequest*q) {
    q->send(200,"application/json",scannedNetworks());
  });
  server.on("/api/wifi/connect",HTTP_POST,[](AsyncWebServerRequest*q, JsonVariant &body) {
    InventoryLock guard;
    if(restartAt){rejectRestart(q,"Neustart laeuft.");return;}
    JsonObject j=body.as<JsonObject>();
    String ssid=j["ssid"]|"",pass=j["password"]|"";
    if(!ssid.length()||!pass.length()) {
      q->send(400);
      return;
    }
    preferences.putString("ssid",ssid);
    preferences.putString("pass",pass);
    debugPrintf("[WLAN] Zugang fuer %s gespeichert; Neustart\n",ssid.c_str());
    restartAt=millis()+1500;
    q->send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/settings/network",HTTP_POST,[](AsyncWebServerRequest*q, JsonVariant &body) {
    InventoryLock guard;
    if(restartAt){rejectRestart(q,"Neustart laeuft.");return;}
    JsonObject j=body.as<JsonObject>();
    String ssid=j["ssid"]|"",pass=j["password"]|"";
    if(!ssid.length()) {
      q->send(400);
      return;
    }
    preferences.putString("ssid",ssid);
    if(pass.length())preferences.putString("pass",pass);
    bool dhcp=j["dhcp"]|true;
    preferences.putBool("dhcp",dhcp);
    preferences.putString("ip",j["ip"]|"");
    preferences.putString("gw",j["gw"]|"");
    preferences.putString("mask",j["mask"]|"");
    debugPrintf("[WLAN] Einstellungen fuer %s gespeichert; DHCP: %s\n",ssid.c_str(),dhcp?"an":"aus");
    restartAt=millis()+1500;
    q->send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/rolls",HTTP_GET,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    q->send(200,"application/json",rollsJson());
  });
  server.on("/api/options",HTTP_GET,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    q->send(200,"application/json",String("{\"makers\":")+jsonValues(customMakers)+",\"materials\":"+jsonValues(customMaterials)+"}");
  });
  server.on("/api/spools",HTTP_GET,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
     q->send(200,"application/json",spoolsJson()); });
  server.on("/api/spools",HTTP_POST,[](AsyncWebServerRequest*q,JsonVariant &body) {
    InventoryLock inventory;
    if(serverMode()){q->send(409,"text/plain","Spulentypen in Spulenwerk bearbeiten.");return;}
    if(!inventoryWritable()) { q->send(503,"application/json","{\"error\":\"Bestand gesperrt\"}"); return; }
    JsonObject data=body.as<JsonObject>();String name=data["name"]|"";name.trim();float weight=max(0.0F,data["weight"]|0.0F);
    if(!name.length()){q->send(400);return;}bool found=false;
    for(SpoolType &type:spoolTypes)if(type.name.equalsIgnoreCase(name)){type.name=name;type.weight=weight;found=true;break;}
    if(!found)spoolTypes.push_back({name,weight});saveSpoolTypes();q->send(inventoryResult(),"application/json","{\"ok\":true}");
  });
  server.on("/api/spools",HTTP_DELETE,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    if(serverMode()){q->send(409,"text/plain","Spulentypen in Spulenwerk bearbeiten.");return;}
    if(!inventoryWritable()) { q->send(503,"application/json","{\"error\":\"Bestand gesperrt\"}"); return; }
     String name=q->arg("name");for(auto it=spoolTypes.begin();it!=spoolTypes.end();++it)if(it->name==name){spoolTypes.erase(it);break;}if(spoolTypes.empty())spoolTypes.push_back({"Standard",0});saveSpoolTypes();q->send(inventoryResult()); });
  server.on("/api/roll",HTTP_POST,[](AsyncWebServerRequest*q, JsonVariant &body) {
    InventoryLock inventory;
    if(!inventoryWritable()) { q->send(503,"application/json","{\"error\":\"Bestand gesperrt\"}"); return; }
    JsonObject j=body.as<JsonObject>();
    String id=j["id"]|"";
    // Rollen entstehen ausschließlich durch eine erkannte NFC-ID.
    // Das WebUI darf anschließend nur bestehende Rollen bearbeiten.
    if(!id.length()) {
      q->send(400,"application/json","{\"error\":\"NFC-ID erforderlich\"}");
      return;
    }
    Roll*r=findRoll(id);
    if(!r) {
      rolls.push_back( {
        id
      });
      r=&rolls.back();
    }
    r->material=j["material"]|"";
    r->maker=j["maker"]|"";
    r->color=j["color"]|"#3b82f6";
    if(j["spoolWeight"].is<float>())r->spoolWeight=max(0.0F,j["spoolWeight"].as<float>());
    if(j["spoolType"].is<const char*>())r->spoolType=j["spoolType"].as<String>();
    rememberCustomValue("makers",customMakers,r->maker);
    rememberCustomValue("materials",customMaterials,r->material);
    saveDb();
    q->send(inventoryResult(),"application/json",String("{\"id\":\"")+id+"\"}");
  });
  server.on("/api/roll",HTTP_DELETE,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    if(!inventoryWritable()) { q->send(503,"application/json","{\"error\":\"Bestand gesperrt\"}"); return; }
    String id=q->arg("id");
    for(auto it=rolls.begin();
    it!=rolls.end();
    ++it)if(it->id==id) {
      rolls.erase(it);
      saveDb();
      break;
    }
    q->send(inventoryResult());
  });
  server.on("/api/weigh",HTTP_POST,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    if(Ams::active()){q->send(409);return;}
    if(!inventoryWritable()) { q->send(503,"application/json","{\"error\":\"Bestand gesperrt\"}"); return; }
    String id=q->arg("id");
#ifdef HOSYOND
    if(ENABLE_PN532 && (tagWriteBusy() || !sensorWorkerRunning())){
      q->send(503,"application/json","{\"error\":\"NFC-Schreibauftrag belegt oder nicht bereit\"}");return;
    }
#endif
    if(Roll*r=findRoll(id)) {
      r->previous=r->weight;
      r->weight=max(0.0F,q->hasArg("weight")?q->arg("weight").toFloat():liveWeight-r->spoolWeight);
      saveDb();
#ifdef HOSYOND
      if(inventoryResult()!=507 && ENABLE_PN532){
        const bool queued=requestTagWrite(*r);
        q->send(queued?202:503,"application/json",queued?"{\"nfc\":\"pending\"}":"{\"nfc\":\"failed\"}");
        return;
      }
#else
      bool written=inventoryResult()!=507 && writeTag(*r);
      debugPrintf("[NFC] Daten nach Web-Wiegen schreiben: %s\n",written?"OK":"FEHLER");
#endif
    }
    q->send(inventoryResult());
  });
  server.on("/api/nfc/read",HTTP_POST,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    // Keine zusätzliche NFC-Abfrage aus dem Web-Task: Sie würde die 500-ms-
    // Ruhephase unterbrechen. Die zyklische Erkennung aktualisiert die Auswahl.
    String id;
    {
#ifndef HOSYOND
      SensorLock lock(pdMS_TO_TICKS(1000));
      if(!lock) {
        q->send(503,"application/json","{\"id\":\"\",\"error\":\"Sensoren belegt, bitte erneut versuchen\"}");
        return;
      }
#endif
      if(scanCompleted && uint32_t(millis()-lastScanFinishedAt)<=3*NFC_READ_INTERVAL_MS)
        id=lastScannedId;
    }
    q->send(200,"application/json",String("{\"id\":\"")+esc(id)+"\",\"exists\":"+(findRoll(id)?"true":"false")+"}");
  });
#ifdef HOSYOND
  server.on("/api/nfc/write-status",HTTP_GET,[](AsyncWebServerRequest*q){
    InventoryLock guard;
    q->send(200,"application/json",String("{\"nfc\":\"")+tagWriteStatus()+"\"}");
  });
#endif
  server.on("/api/touch/calibrate",HTTP_POST,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    if(Ams::active()){q->send(409);return;}
    touchCalStep=0;
    debugPrintln("[TOUCH] Kalibrierung gestartet");
    draw();
    q->send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/settings/ntp",HTTP_POST,[](AsyncWebServerRequest*q,JsonVariant &body) {
    String ntp=body.as<JsonObject>()["server"]|"de.pool.ntp.org";
    ntp.trim();
    if(!ntp.length())ntp="de.pool.ntp.org";
    preferences.putString("ntp",ntp);
    ntpConfigured=false;
    configureNtp(true);
    q->send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/settings/ntp",HTTP_GET,[](AsyncWebServerRequest*q) {
    String ntp=preferences.isKey("ntp")?preferences.getString("ntp","de.pool.ntp.org"):String("de.pool.ntp.org");
    q->send(200,"application/json",String("{\"server\":\"")+esc(ntp)+"\",\"time\":\""+clockText()+"\"}");
  });
  server.on("/api/settings/ntp/sync",HTTP_POST,[](AsyncWebServerRequest*q) {
    if(serverMode()){
      requestServerTime();
      q->send(202,"application/json","{\"pending\":true}");
      return;
    }
    ntpConfigured=false;
    bool ok=syncNtpAtStart(true);
    q->send(200,"application/json",String("{\"ok\":")+(ok?"true":"false")+",\"time\":\""+clockText()+"\"}");
  });
  server.on("/api/settings/hx711",HTTP_GET,[](AsyncWebServerRequest*q) {
    q->send(200,"application/json",String("{\"factor\":")+String(hxCalibration,2)+"}");
  });
  server.on("/api/settings/hx711",HTTP_POST,[](AsyncWebServerRequest*q,JsonVariant &body) {
    float factor=body.as<JsonObject>()["factor"]|0.0F;
    if(fabsf(factor)<1.0F || fabsf(factor)>1000000.0F) {
      q->send(400,"application/json","{\"ok\":false}");
      return;
    }
    hxCalibration=factor;
    preferences.putFloat("hxcal",hxCalibration);
    requestedHxCalibration.store(hxCalibration);
    debugPrintf("[HX711] Kalibrierwert via WebUI gesetzt: %.2f\n",hxCalibration);
    q->send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/settings/weight-format",HTTP_GET,[](AsyncWebServerRequest*q) {
    q->send(200,"application/json",String("{\"decimals\":")+String(weightDecimals)+"}");
  });
  server.on("/api/settings/weight-format",HTTP_POST,[](AsyncWebServerRequest*q,JsonVariant &body) {
    int decimals=body.as<JsonObject>()["decimals"]|1;
    if(decimals!=0 && decimals!=1) {
      q->send(400,"application/json","{\"ok\":false}");
      return;
    }
    weightDecimals=decimals;
    preferences.putUChar("wdec",weightDecimals);
    q->send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/settings/led",HTTP_GET,[](AsyncWebServerRequest*q) {
    SensorLock lock(pdMS_TO_TICKS(1000));
    if(!lock) { q->send(503,"application/json","{\"error\":\"sensor busy\"}");return; }
    q->send(200,"application/json",ledSettingsJson());
  });
  server.on("/api/settings/led",HTTP_POST,[](AsyncWebServerRequest*q,JsonVariant &body) {
    handleLedSettings(q,body);
  });
  server.on("/api/ota",HTTP_POST,[](AsyncWebServerRequest*q) {
    InventoryLock guard;
    if(otaOwner!=q){rejectRestart(q,"Update nicht angenommen. Neustart oder anderer Upload aktiv.");return;}
    const bool ok=otaComplete&&!Update.hasError();
    if(Update.isRunning())Update.abort();
    otaComplete=false;otaOwner=nullptr;
    if(ok){unsigned long deadline=millis()+10000;if(!deadline)deadline=1;restartAt=deadline;}
    q->send(ok?200:500,"application/json",ok?"{\"ok\":true}":"{\"ok\":false}");
  },[](AsyncWebServerRequest*q,String,size_t index,uint8_t *data,size_t len,bool final) {
    InventoryLock guard;
    if(!index) {
      if(restartAt||otaOwner||Update.isRunning())return;
      otaOwner=q;otaComplete=false;
      q->onDisconnect([q](){InventoryLock cleanup;if(otaOwner==q){if(Update.isRunning())Update.abort();otaOwner=nullptr;otaComplete=false;}});
      debugPrintln("[OTA] Update gestartet");
      Update.begin(UPDATE_SIZE_UNKNOWN);
    }
    if(otaOwner!=q)return;
    if(!Update.hasError())Update.write(data,len);
    if(final) {
      otaComplete=Update.end(true);
      if(otaComplete)debugPrintln("[OTA] Update OK");
      else debugPrintf("[OTA] Fehler: %u\n",Update.getError());
    }
  });
  server.onNotFound([](AsyncWebServerRequest*q) {
    if(wifiSetupMode)q->redirect("/setup");
    else q->send(404,"text/plain","Nicht gefunden");
  });
  server.begin();
}
