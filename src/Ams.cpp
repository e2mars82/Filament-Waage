#include "App.h"
#include "AmsGrid.h"
#include "TouchGesture.h"
#include "ResponseBody.h"
#include <WiFiClientSecure.h>

namespace Ams {
namespace {
enum class View { Scale, Busy, Overview, Slot, Confirm, Result, Error, Info, Printers };
enum class Job { None, Overview, Inspect, Lookup, Assign, Clear };
View view=View::Scale;
Job queued=Job::None;
bool writing=false, dirty=false, hasTag=false, clearing=false;
uint32_t generation=0;
String notice, tag, slot, target, previousSlot;
int printer=0, page=0;
int64_t printerId=0, revision=0, prior=0, expected=0;
Grid grid;
#ifdef HOSYOND
Bay selected;
bool waitRemoval=false,readOnly=false,useScan=false,tracking=false;
int first=0;
#endif
JsonDocument stock;
JsonVariant device(){return stock["printers"][printer];}
String address(Bay b){
  return b.external()?"ext"+String(b.tray):String(b.unit)+":"+String(b.tray);
}
String key(Bay b){return address(b);}
int64_t assigned(Bay b){return device()["mapping"]["slots"][key(b)].as<int64_t>();}
String title(Bay b){
  if(b.external())return "Extern "+String(b.tray+1);
  if(b.unit>=128)return "AMS HT "+String(b.unit-127);
  return "AMS "+String(b.unit+1)+" / Fach "+String(b.tray+1);
}
bool present(){
  return nfcReady && scanCompleted && tagIdReliable && lastScannedId.length() &&
         uint32_t(millis()-lastScanFinishedAt)<2400;
}
// An explicit confirmation assigns the spool shown on screen, not whatever
// happens to be on the NFC reader later. A different currently read tag
// still invalidates the confirmation. Removing the displayed tag is allowed.
bool confirmedTag(){
  return tag.length() && expected>0 && (!present() || lastScannedId==tag);
}
void show(View next,String text=""){
  if(next==View::Error)sound(Cue::Error);
  view=next;
  notice=text;
  dirty=true;
}
void buildGrid(){
  grid=Grid{};
  for(const char *s:device()["keys"].as<JsonArray>()){
    if(!s)continue;
    int u,t;
    char extra;
    if(sscanf(s,"%d:%d%c",&u,&t,&extra)==2 && u<externalUnit)grid.add(u,t);
    else if(sscanf(s,"ext%d%c",&t,&extra)==1)grid.add(externalUnit,t);
  }
  grid.build();
  if(page>=grid.count)page=0;
}
void queue(Job job){
  if(!WiFi.isConnected()){show(View::Error,"Kein WLAN");return;}
  if(job==Job::Assign && !confirmedTag()){
    show(View::Error,"Anderer Tag erkannt. Fach neu waehlen.");return;
  }
  if((job==Job::Assign || job==Job::Clear) && (printerId<=0 || revision<0 || !slot.length() ||
    (job==Job::Assign?expected<=0:prior<=0))){
    show(View::Error,"Zuordnung nicht mehr gueltig.");return;
  }
  writing=job==Job::Assign || job==Job::Clear;
  queued=job;
  show(View::Busy,writing?"Speichere Fach ...":"Lade Spulenwerk ...");

}

struct Input {
  WiFiClientSecure &client;
  uint32_t now(){return millis();}
  void pause(){delay(2);}
  bool connected(){return client.connected();}
  int available(){return client.available();}
  int read(uint8_t *dst,size_t n){return client.read(dst,n);}
};
int exchange(bool write,String payload,JsonDocument &out){
  String ip,identity,secret;
  if(!terminalLogin(ip,identity,secret))return 403;
  WiFiClientSecure tls;
  tls.setPreSharedKey(identity.c_str(),secret.c_str());
  tls.setHandshakeTimeout(5);
  HTTPClient http;
  http.setReuse(false);
  http.setConnectTimeout(3500);
  http.setTimeout(8000);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  String url="https://"+ip+":8443/v1/ams/"+(write?"slot":"lookup");
  if(!http.begin(tls,url))return -1;
  http.addHeader("Content-Type","application/json");
  int code=http.PUT(payload);
  if(code>0 && (code==200 || (http.getSize()>0 && http.getSize()<=2048))){

    Input input{tls};
    ResponseBody<Input> body(input,http.getSize());
    JsonDocument filter;
    filter["detail"]=true;
    filter["roll"]=true;
    if(write){
      filter["cleared"]=true;
      filter["slot"]=true;
    }else{
      for(auto k:{"id","name","printing","offline","keys","map_version","mapping","colors","can_clear"})
        filter["printers"][0][k]=true;
      filter["printers"][0]["amounts"]=true;
#ifdef HOSYOND
      filter["printers"][0]["details"]=true;
#endif
    }
    if(deserializeJson(out,body,DeserializationOption::Filter(filter)) ||
       out.overflowed() || !body.complete()){
      out.clear();
      if(code==200)code=-1;
    }
  }
  http.end();
  tls.stop();
  return code;
}
String failureText(int code,const JsonDocument &reply,bool write){
  String detail=reply["detail"]|"";
  if(code>0 && detail.length())return "HTTP "+String(code)+": "+detail;
  if(code==409)return "Konflikt oder Druck aktiv (409)";
  if(code==404)return "Keine aktive Rolle / kein Fach (404)";
  if(code==403)return "AMS-Freigabe pruefen (403)";
  if(code==422)return "Zuordnungsdaten ungueltig (422)";
  return String(write?"Belegung nicht bestaetigt":"Server oder Kopplung pruefen")+
         " ("+String(code)+")";
}
// A positive acknowledgement and an independent fresh overview use the
// current server data, not a local optimistic mapping.
bool verifyMapping(const JsonDocument &data,int64_t pid,const String &key,
                   int64_t requestedRevision,int64_t wanted){
  for(JsonVariantConst p:data["printers"].as<JsonArrayConst>()){
    if(p["id"].as<int64_t>()!=pid || p["map_version"].as<int64_t>()<=requestedRevision)continue;
    bool exists=false;
    for(JsonVariantConst k:p["keys"].as<JsonArrayConst>())if(k==key)exists=true;
    if(exists)return p["mapping"]["slots"][key].as<int64_t>()==wanted;
  }
  return false;
}
void receive(Job job,JsonDocument &reply){
  stock=std::move(reply);
  int count=stock["printers"].as<JsonArray>().size();
  if(!count){show(View::Error,"Keine Drucker gefunden");return;}
  printer=0;
  while(printer<count && device()["id"].as<int64_t>()!=printerId)++printer;
  if(printer==count)printer=0;
  buildGrid();
#ifdef HOSYOND
  useScan=false;
  if(job==Job::Inspect){
    expected=stock["roll"]["id"].as<int64_t>();
    if(expected<=0)show(View::Error,"Rolle unbekannt");
    else show(View::Info);
    return;
  }
#endif
  if(job==Job::Overview){show(View::Overview);return;}
  auto d=device();
  bool exists=false;
  for(JsonVariant k:d["keys"].as<JsonArray>())if(k==slot)exists=true;
  if(!exists || d["id"].as<int64_t>()!=printerId || d["printing"].as<int>() ||
     (d["map_version"]|int64_t(-1))!=revision ||
     d["mapping"]["slots"][slot].as<int64_t>()!=prior){
    show(View::Error,"Fach geaendert oder gesperrt");return;
  }
  expected=stock["roll"]["id"].as<int64_t>();
  if(expected<=0){show(View::Error,"Rolle unbekannt");return;}
  if(expected==prior){show(View::Result,"Bereits zugewiesen");return;}
  previousSlot="";
  for(int row=0;row<grid.count;row++){
    for(int col=0;col<grid.rows[row].columns();col++){
      Bay b=grid.bay(row,col);
      if(b.valid() && d["mapping"]["slots"][address(b)].as<int64_t>()==expected)
        previousSlot=title(b);
    }
  }
  show(View::Confirm);
}
}

// Nur der Netzwerkaufruf selbst laeuft ausserhalb der Sperre.
// Nach dem Verlassen werden verspaetete Leseantworten verworfen.
bool background(){
  Job job;
  uint32_t token;
  String payload;
  bool write;
  int64_t jobPrinter=0,jobRevision=0,jobExpected=0,jobPrior=0;
  String jobSlot;
  {
    InventoryLock lock;
    if(restartAt||queued==Job::None)return false;
    job=queued;
    queued=Job::None;
    token=generation;
    write=writing;
    JsonDocument req;
    if(job==Job::Overview)req["overview"]=true;
    else if(job==Job::Clear)req["clear"]=true;
    else {
      // Lookup/assign uses the NFC identity captured when the spool was read.
      // No new scan is needed while the TLS queue waits. The backend verifies
      // the identity against the expected numeric spool and map revision.
      if(!tag.length()){
        writing=false;
        show(View::Error,"Tag fehlt");return true;
      }
      req["nfc"]=tag;
    }
    if(write){
      jobPrinter=printerId;jobSlot=slot;jobRevision=revision;
      jobExpected=expected;jobPrior=prior;
      req["printer"]=jobPrinter;
      req["slot"]=jobSlot;
      req["revision"]=jobRevision;
      req["expected"]=job==Job::Clear?jobPrior:jobExpected;
      debugPrintf("[AMS] %s: Drucker %lld Fach %s Revision %lld Spule %lld\n",
                  job==Job::Clear?"Loesen":"Zuweisen",(long long)jobPrinter,jobSlot.c_str(),
                  (long long)jobRevision,(long long)(job==Job::Clear?jobPrior:jobExpected));
    }
    if(req.overflowed() || serializeJson(req,payload)!=measureJson(req)){
      writing=false;
      show(View::Error,"Speicher knapp");return true;
    }
    stock.clear();
  }
  JsonDocument reply;
  int code=exchange(write,payload,reply);
  debugPrintf("[AMS] %s HTTP %d\n",write?"Schreiben":"Lesen",code);
  bool ack=false,verified=false;
  int readbackCode=0;
  if(write){
    ack=code==200 && (job==Job::Assign?
          reply["roll"].as<int64_t>()==jobExpected:
          reply["cleared"].as<int64_t>()==jobPrior && reply["slot"]==jobSlot);
    if(code==200 || code<0){
      // A lost response can occur after the database commit. Never retry
      // blindly: verify by a new read-only request first.
      JsonDocument readback;
      readbackCode=exchange(false,"{\"overview\":true}",readback);
      verified=readbackCode==200 && verifyMapping(readback,jobPrinter,jobSlot,jobRevision,
                                                 job==Job::Clear?0:jobExpected);
      debugPrintf("[AMS] Ruecklesen HTTP %d: %s\n",readbackCode,verified?"Zuordnung bestaetigt":"nicht bestaetigt");
    }
  }
  InventoryLock lock;
  if(token!=generation)return true;
  writing=false;
  if(write){
    if(verified)show(View::Result,job==Job::Clear?"Fach freigegeben":"Rolle zugewiesen");
    else if(ack && readbackCode!=200)
      show(View::Result,"Server bestaetigt. Bitte Uebersicht laden.");
    else if(code==200 || code<0)
      show(View::Error,"Zuordnung nicht verifiziert. Uebersicht pruefen.");
    else {
      String error=failureText(code,reply,true);
      debugPrintf("[AMS] %s\n",error.c_str());
      show(View::Error,error);
    }
  }else if(code==200)receive(job,reply);
  else {
    String error=failureText(code,reply,false);
    debugPrintf("[AMS] %s\n",error.c_str());
    show(View::Error,error);
  }
  return true;
}
bool active(){return view!=View::Scale;}
bool restartBusy(){return writing||queued!=Job::None||view==View::Busy;}
void enter(bool firstPrinter){
  if(restartAt || !serverMode())return;
  printerId=0;
#ifdef HOSYOND
  if(!firstPrinter && preferences.isKey("amsPrinter"))printerId=preferences.getLong64("amsPrinter");
  tracking=waitRemoval=useScan=false;
#endif
  page=0;
  activeId="";
  emptyNfcReads=0;
  if(!inventoryWorkerRunning())show(View::Error,"Spulenwerk nicht bereit");
  else queue(Job::Overview);
}

#ifdef HOSYOND
#include "HosyondAms.inc"
#else
namespace {
constexpr uint16_t bg=0x08E4, card=0x19EB, mint=0x56D7;
bool classicTracking=false,classicArmed=false;
View classicStarted=View::Scale;
void leaveClassic(){
  ++generation;
  queued=Job::None;
  view=View::Scale;
  stock.clear();
  draw();
}
void line(String s,int y,int x=160,int width=300,int font=2,uint16_t ink=C_TEXT){
  while(s.length() && screen.textWidth(s,font)>width)s.remove(s.length()-1);
  screen.setTextColor(ink);
  screen.drawString(s,x,y,font);
}
void btn(int x,int y,int w,String s,uint16_t c=card){
  int height=y>=280?48:40;
  screen.fillRoundRect(x,y,w,height,10,c);
  line(s,y+height/2,x+w/2,w-6,2,c==mint?bg:C_TEXT);
}
// Darstellung und Trefferbereich verwenden dieselben Grenzen.
constexpr int navWidth=68,navHeight=60,navLeft=8,navRight=320-navLeft-navWidth;
constexpr int printerTop=6,amsTop=72;
int navStep(int x,int y,int top){
  if(y<top || y>=top+navHeight)return 0;
  if(x>=navLeft && x<navLeft+navWidth)return -1;
  if(x>=navRight && x<navRight+navWidth)return 1;
  return 0;
}
void nav(int top,const String &kind,const String &name,bool arrows){
  if(arrows){
    for(int dir:{-1,1}){
      int left=dir<0?navLeft:navRight;
      int cx=left+navWidth/2,cy=top+navHeight/2;
      screen.fillRoundRect(left,top,navWidth,navHeight,12,card);
      screen.fillTriangle(cx+dir*9,cy,cx-dir*7,cy-13,cx-dir*7,cy+13,mint);
    }
  }
  int width=arrows?navRight-navLeft-navWidth-8:300;
  line(kind,top+13,160,width,2,mint);
  line(name,top+39,160,width,screen.textWidth(name,4)<=width?4:2);
}
constexpr uint16_t white=C_TEXT,gray=C_MUTED,amber=C_ORANGE;
void label(String text,int y,int font,uint16_t ink,int x,int width){
  // Lange IDs und Gewichte kleiner setzen, damit die Einheit sichtbar bleibt.
  if(screen.textWidth(text,font)>width)font=2;
  if(screen.textWidth(text,font)>width)font=1;
  line(text,y,x,width,font,ink);
}
#include "AmsCards.inc"

void overview(){
  auto d=device();
  nav(printerTop,"Drucker",d["name"]|"Drucker",stock["printers"].size()>1);
  if(!grid.count){line("Keine Faecher eingerichtet",220);return;}
  auto row=grid.rows[page];
  nav(amsTop,"Filamentzufuhr",row.ht()?String("AMS HT"):row.base==externalUnit?String("Extern"):
      "AMS "+String(row.base+1),grid.count>1);
  for(int i=0;i<row.columns();i++){
    Bay b=grid.bay(page,i);
    if(row.ht() && !b.valid())continue;
    tile(8+i*row.pitch(),b,row.pitch()-4,false);
  }
  line(d["printing"].as<int>()?"Druck aktiv - gesperrt":d["offline"].as<bool>()?
    "Drucker offline":"Fach antippen",379);
  line(!nfcReady?"NFC nicht bereit":present()?"NFC-Tag erkannt":"Rolle auflegen",466,160,300,2,mint);
}
}
void paint(){
  DisplayUpdate update;
  dirty=false;
  hasTag=present();
  screen.fillScreen(bg);
  screen.setTextDatum(MC_DATUM);
  screen.setTextSize(1);
  if(!writing)button(10,397,146,55,"Zur Waage",card);
  screen.setTextDatum(MC_DATUM);
  if(view!=View::Overview)line("AMS-Terminal",26,160,290,4,mint);
  if(view==View::Overview || view==View::Error || view==View::Result){
    screen.fillRoundRect(164,397,146,55,10,card);
    screen.fillCircle(237,424,12,mint);
    screen.fillCircle(237,424,9,card);
    screen.fillTriangle(237,424,253,415,253,432,card);
    screen.fillTriangle(240,420,250,410,250,421,mint);
  }
  if(view==View::Overview)overview();
  else if(view==View::Slot || view==View::Confirm){
    line(device()["name"]|"Drucker",82);
    line(target,128,160,300,4);
    line(prior?"Belegt mit Rolle #"+String(prior):String("Fach frei"),172);
    if(view==View::Slot){
      line(!nfcReady?"NFC nicht bereit":present()?"Tag erkannt":"Tag auflegen und liegen lassen",229);
      if(prior && device()["can_clear"].as<bool>())btn(12,282,296,"Fach freigeben",C_RED);
      if(present())btn(12,344,296,"Rolle pruefen",mint);
    }else{
      if(!clearing){
        auto r=stock["roll"];
        line("#"+String(expected)+"  "+r["material"].as<String>()+"  "+r["maker"].as<String>(),218);
        screen.fillRoundRect(60,244,200,16,6,color565(r["color"]|"#808080"));
        if(previousSlot.length())line("Wechsel von "+previousSlot,278);
        line(prior?"Vorhandene Belegung ersetzen?":"Rolle diesem Fach zuweisen?",309);
      }else line("Zuordnung entfernen?",246);
      btn(12,344,296,clearing?"Freigeben":"Zuweisen",mint);
    }
    button(164,397,146,55,"Abbrechen",card);
  }else{
    line(notice,210);
    if(view==View::Error && notice=="AMS-Freigabe pruefen"){
      line("Spulenwerk > Filamentwaagen",270);
      line("AMS aktivieren",298);
    }

  }
  screen.setTextDatum(TL_DATUM);
  screen.setTextFont(1);
}
void tick(){
  if(!active() || classicTracking)return;
  if(dirty || ((view==View::Slot || view==View::Overview) && present()!=hasTag))paint();
}
// The classic ESP32 has no PSRAM slide preview, but accepts the same completed
// gestures, only from the original fully drawn screen and never during writes.
void beginGesture(int x,int y){
  (void)x;(void)y;
  classicStarted=view;
  classicArmed=!dirty&&!writing&&!restartAt;
  classicTracking=true;
}
void cancelGesture(){classicTracking=classicArmed=false;}
void drag(int axis,int dx,int dy){(void)axis;(void)dx;(void)dy;}
void release(int direction,bool moved,int x,int y){
  if(!classicTracking)return;
  classicTracking=false;
  if(!classicArmed||dirty||writing||restartAt||view!=classicStarted){classicArmed=false;return;}
  classicArmed=false;
  if(!moved){sound(Cue::Tap);touch(x,y);return;}
  if(view!=View::Overview)return;
  const auto action=TouchNavigation::overviewSwipe(direction,printer,stock["printers"].size());
  using TouchNavigation::OverviewAction;
  if(action==OverviewAction::Scale){leaveClassic();return;}
  if(action==OverviewAction::PreviousPrinter||action==OverviewAction::NextPrinter){
    printer+=action==OverviewAction::NextPrinter?1:-1;
    page=0;buildGrid();printerId=device()["id"].as<int64_t>();dirty=true;
  }else if(direction==TouchNavigation::Vertical||direction==-TouchNavigation::Vertical){
    const int next=page+(direction>0?1:-1);
    if(next>=0&&next<grid.count){page=next;dirty=true;}
  }
}
void touch(int x,int y){
  if(writing || dirty || restartAt || x<8 || x>=312)return;
  auto at=[y](int top){return y>=top && y<top+(top>=280?48:40);};
  const bool footer=y>=397 && y<452;
  if(footer && x>=10 && x<156){leaveClassic();return;}
  if(footer && x>=164 && x<310 && (view==View::Overview || view==View::Result || view==View::Error)){
    queue(Job::Overview);return;
  }
  if(view==View::Overview){
    int printerStep=navStep(x,y,printerTop);
    int amsStep=navStep(x,y,amsTop);
    int count=stock["printers"].size();
    if(printerStep && count>1){
      printer=(printer+count+printerStep)%count;
      page=0;
      buildGrid();
      printerId=device()["id"].as<int64_t>();
      dirty=true;
    }else if(amsStep && grid.count>1){
      page=(page+grid.count+amsStep)%grid.count;
      dirty=true;
    }else{
      Bay b=grid.hit(page,x,y);
      auto d=device();
      if(!b.valid() || d["printing"].as<int>())return;
      printerId=d["id"].as<int64_t>();
      revision=d["map_version"]|int64_t(-1);
      if(printerId<=0 || revision<0){show(View::Error,"Druckerdaten ungueltig");return;}
      target=title(b);
      slot=address(b);
      prior=d["mapping"]["slots"][slot].as<int64_t>();
      clearing=false;
      show(View::Slot);
    }
  }else if(view==View::Slot || view==View::Confirm){
    if(footer && x>=164 && x<310){show(View::Overview);return;}
    if(x<12 || x>=308)return;
    if(view==View::Slot){
      if(at(282) && prior && device()["can_clear"].as<bool>()){
        clearing=true;
        show(View::Confirm);
      }else if(at(344) && hasTag && present()){
        tag=lastScannedId;
        queue(Job::Lookup);
      }
    }else if(at(344)){
      if(clearing)queue(Job::Clear);
      else queue(Job::Assign); // validate the displayed spool in queue()
    }
  }
}
#endif
}
