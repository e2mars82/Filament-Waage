// Hosyond: Darstellung und Navigation des eigenstaendigen S3-Terminals.
namespace {
constexpr uint16_t bg=0x08E4,card=0x19EB,mint=0x56D7,white=0xFFFF,gray=0xB658,amber=0xFD88;
int total(){return stock["printers"].size();}
bool readOnlyBay(){return readOnly || device()["printing"].as<int>();}
bool canRemove(){return !readOnlyBay() && assigned(selected) && device()["can_clear"].as<bool>();}
String ascii(String s){
  s.replace("ä","ae");s.replace("ö","oe");s.replace("ü","ue");s.replace("ß","ss");
  s.replace("Ä","Ae");s.replace("Ö","Oe");s.replace("Ü","Ue");
  for(unsigned i=0;i<s.length();i++)if((uint8_t)s[i]>126)s[i]='?';
  return s;
}
void label(String s,int y,int font=4,int color=white,int x=160,int width=296){
  s=ascii(s);
  if(screen.textWidth(s,font)>width)font=2;
  if(screen.textWidth(s,font)>width){
    while(s.length()&&screen.textWidth(s+"...",font)>width)s.remove(s.length()-1);
    s+="...";
  }
  screen.setTextColor(color);
  screen.drawString(s,x,y,font);
}
void button(int x,int y,int w,String s,bool primary=false){
  screen.fillRoundRect(x,y,w,54,10,primary?mint:card);
  label(s,y+27,4,primary?bg:white,x+w/2,w-12);
}
void header(String title){
  screen.fillSprite(bg);
  label("SPULENWERK    /    AMS",22,2,mint);
  label(title,60);
  screen.drawFastHLine(16,87,288,card);
}
void spoolInfo(){
  auto r=stock["roll"].as<JsonObject>();
  header("Spule #"+String(expected));
  const char* hex=r["color"]|"";
  uint16_t color=mint;
  if(strlen(hex)==7 && hex[0]=='#'){
    uint32_t v=strtoul(hex+1,nullptr,16);
    color=((v>>8)&0xf800)|((v>>5)&0x07e0)|((v>>3)&0x1f);
  }
  screen.drawCircle(160,131,32,gray);
  screen.fillCircle(160,131,28,color);
  screen.fillCircle(160,131,10,bg);
  screen.drawCircle(160,131,10,gray);
  label(r["material"]|"Material unbekannt",191,4,mint);
  label(r["maker"]|"",220,2,white);
  label(r["shade"]|"",247,4,white);
  String details;
  if(!r["diameter"].isNull())details=String(r["diameter"].as<float>(),2)+" mm";
  if(!r["net"].isNull()){
    if(details.length())details+="  /  ";
    details+="Rest: "+String(r["net"].as<double>()/1000.0,1)+" g";
  }
  label(details,283,2,mint);
  label("NFC  "+tag,315,2,gray);
  label(total()?("Drucker: "+device()["name"].as<String>()):String("Kein Drucker eingerichtet"),365,2,white);
  if(total()){
    button(12,412,135,"Neuer Scan");button(155,412,153,"Zum AMS",true);
  }else button(12,412,296,"Neuer Scan",true);
}

void printers(){
  header("Drucker waehlen");
  if(useScan)label("Spule #"+String(expected),112,4,mint);
  else label("Seite "+String(first/4+1)+" / "+String((total()+3)/4),112,2,mint);
  for(int i=0;i<4&&first+i<total();i++){
    auto p=stock["printers"][first+i];
    button(12,138+63*i,296,p["name"].as<String>()+"  #"+p["id"].as<String>(),printer==first+i);
  }
  if(first>0)button(12,412,58,"<");
  button(78,412,164,"Zurueck");
  if(first+4<total())button(250,412,58,">");
}

#include "AmsCards.inc"

void refreshIcon(){
  screen.fillRoundRect(164,397,146,55,10,card);
  screen.fillCircle(237,424,12,mint);
  screen.fillCircle(237,424,9,card);
  screen.fillTriangle(237,424,253,415,253,432,card);
  screen.fillTriangle(240,420,250,410,250,421,mint);
}

void drawGroup(int index){
  if(!grid.count)label("Kein AMS gemeldet",230,4,gray);
  else{
    auto &row=grid.rows[index];
    bool external=row.base==externalUnit;
    String title=external?"Extern":row.ht()?"AMS HT "+String(row.base-127)+" - "+String(row.base-124):"AMS "+String(row.base+1);
    label(title,112,4,white,grid.count>1?123:160,220);
    if(grid.count>1)label(String(index+1)+" / "+String(grid.count),112,2,mint,270,82);
    for(int col=0;col<row.columns();++col){
      const Bay bay=grid.bay(index,col);
      if(row.ht() && !bay.valid())continue;
      tile(8+col*row.pitch(),bay,row.pitch()-4,useScan);
    }
  }
}
void drawSlots(){
  screen.fillSprite(bg);
  constexpr int left=8;
  screen.fillRoundRect(left,6,312-left,54,10,card);
  label(total()>1?"DRUCKER   "+String(printer+1)+" / "+String(total()):String("DRUCKER"),17,2,mint,(left+278)/2,266-left);
  label(device()["name"].as<String>(),41,4,white,(left+278)/2,266-left);
  screen.fillTriangle(280,30,298,30,289,39,mint);
  bool locked=device()["printing"].as<int>();
  if(useScan)label(locked?"Druck aktiv - gesperrt":String("Spule #")+String(expected),78,2,locked?amber:mint);
  else{
    bool warning=device()["offline"].as<bool>();
    label(device()["offline"].as<bool>()?"Drucker offline":locked?"Druck aktiv":"Spulenwerk",
          78,2,warning?amber:mint,79,142);
    label("IP "+WiFi.localIP().toString(),78,2,gray,232,154);
  }
  drawGroup(page);
  if(grid.count>1){
    if(page+1<grid.count)screen.fillTriangle(30,384,40,373,50,384,mint);
    label("AMS vertikal wischen",379,2,gray);
    if(page>0)screen.fillTriangle(270,373,280,384,290,373,mint);
  }
  button(10,397,146,"Zur Waage");
  if(useScan)button(164,397,146,"Abbrechen");
  else refreshIcon();
  label(!nfcReady?"PN532 pruefen":useScan?"Fach auswaehlen":waitRemoval?"Tag entfernen":locked?"Fachinfo per Touch":"Fach antippen oder Tag auflegen",466,2,nfcReady?mint:amber);
}
void drawBay(){
  bool locked=readOnlyBay();
  int64_t id=assigned(selected);
  header(title(selected));
  label(device()["name"].as<String>(),105,2,gray);
  String k=key(selected);
  JsonObject info=device()["details"][k].as<JsonObject>();
  JsonObject mass=device()["amounts"][k].as<JsonObject>();
  if(id){
    screen.fillCircle(160,150,29,spoolColor(selected,info["color"].as<const char*>()));
    screen.drawCircle(160,150,30,gray);
    screen.fillCircle(160,150,10,bg);
    label("#"+String(id)+"  "+(info["material"]|""),203,4,white);
    label(info["maker"]|"Hersteller unbekannt",231,2,mint);
    String shade=info["shade"]|"";
    shade+="  ";shade+=info["color"]|(device()["colors"][k]|"");
    label(shade,254,2,white);
    if(!info["diameter"].isNull())label(String(info["diameter"].as<float>(),2)+" mm",276,2,gray);
    label("Rest "+grams(mass["remaining"]),307,4,mint);
    label("Verbrauch "+grams(mass["used"]),334,2,gray);
  }else{
    for(int r:{36,25,14})screen.drawCircle(160,203,r,gray);
    label("Fach ist frei",281,4,white);
  }
  label(locked?(device()["printing"].as<int>()?"Druck aktiv - nur Ansicht":"Nur Ansicht - zurueck zum AMS"):!nfcReady?"PN532 pruefen":waitRemoval?"Tag entfernen":
        id?"Tag auflegen zum Ersetzen":"Tag auflegen zum Zuordnen",375,2,locked||!nfcReady?amber:mint);
  if(canRemove()){
    button(12,412,138,"Zurueck");button(160,412,148,"Loesen");
  }else button(12,412,296,"Zurueck");
}

// Keine Netzwerkzugriffe beim Vorzeichnen der Nachbarseite.
void noticeLines(String message){
  // The server's detail can be much longer than the old one-line label.
  message=ascii(message);
  int y=150;
  for(int i=0;i<6 && message.length();i++){
    int cut=message.length();
    while(cut>1 && screen.textWidth(message.substring(0,cut),2)>289)--cut;
    if(cut<int(message.length())){
      int space=message.lastIndexOf(' ',cut);
      if(space>0)cut=space;
    }
    String line=message.substring(0,cut);
    message.remove(0,cut);message.trim();
    if(i==5 && message.length())line+="...";
    label(line,y,2,amber);
    y+=27;
  }
}
void render(View v){
  screen.setTextSize(1);
  screen.setTextDatum(MC_DATUM);
  if(v==View::Overview)drawSlots();
  else if(v==View::Slot)drawBay();
  else if(v==View::Info)spoolInfo();
  else if(v==View::Printers)printers();
  else if(v==View::Confirm){
    header(clearing?"Fach freigeben?":"Rolle zuweisen?");
    label(device()["name"].as<String>(),120,2,gray);
    label(target,167,4,mint);
    label(clearing?"Spule #"+String(prior):"Spule #"+String(expected),219);
    if(!clearing && prior)label("Ersetzt Spule #"+String(prior),265,2,amber);
    if(!clearing && previousSlot.length())label("Bisher: "+previousSlot,305,2,gray);
    if(!clearing){
      auto r=stock["roll"].as<JsonObject>();
      label(String(r["material"]|"")+"   "+(r["maker"]|""),343,2,mint);
      label(String(r["shade"]|"")+"   "+(r["color"]|""),371,2,white);
    }
    button(12,412,138,"Abbrechen");
    button(160,412,148,clearing?"Loesen":"Zuweisen",true);
  }else{
    header(v==View::Busy?"Spulenwerk":v==View::Result?"Gespeichert":"Hinweis");
    if(v==View::Error || notice.length()>41)noticeLines(notice);
    else label(notice,215,4,mint);
    if(!writing)button(12,412,138,"Waage");
    if(v!=View::Busy)button(160,412,148,"Zum AMS",true);
  }
  screen.setTextDatum(TL_DATUM);
  screen.setTextFont(1);
}
void setPrinter(int index){
  printer=index;
  page=0;
  buildGrid();
  int64_t id=device()["id"].as<int64_t>();
  if(id>0 && id!=printerId)preferences.putLong64("amsPrinter",id);
  printerId=id;
  show(View::Overview);
}
void choose(Bay b,bool locked){
  selected=b;
  readOnly=locked;
  printerId=device()["id"].as<int64_t>();
  revision=device()["map_version"]|int64_t(-1);
  prior=assigned(b);
  slot=address(b);
  target=title(b);
  clearing=false;
  show(View::Slot);
  if(readOnlyBay())return;
  if(printerId<=0 || revision<0){show(View::Error,"Druckerdaten ungueltig");return;}
  if(useScan){
    if(present() && lastScannedId==tag)queue(Job::Lookup);
    else show(View::Error,"Tag fehlt oder gewechselt");
  }
}
View started;
bool gestureArmed=false;
constexpr size_t pixels=320*480;
uint16_t *frames=nullptr;
int neighbor=0,lastShift=0;
// First printer snapshot is only a visual preview; no server data is reused.
bool cachedAms=false,cachePreview=false;
void leave(){
  cachedAms=frames && view==View::Overview && printer==0 && !dirty;
  if(cachedAms && !neighbor)memcpy(frames,screen.getPointer(),pixels*2);
  dirty=false;neighbor=lastShift=0;
  debugPrintln("[AMS] Zur Waage (Touch)");
  ++generation;
  queued=Job::None;
  view=View::Scale;
  stock.clear();
  draw();
}
Bay origin(int &startPage){
  if(view==View::Slot)return selected;
  for(int row=0;row<grid.count;++row){
    for(int col=0;col<grid.rows[row].columns();++col){
      Bay b=grid.bay(row,col);
      if(b.valid() && assigned(b)==expected){startPage=row;return b;}
    }
  }
  return {};
}
bool navigate(int direction,bool preview){
  int step=direction>0?1:-1;
  if(view==View::Overview){
    if(abs(direction)==2){
      int index=printer+step;
      if(index<0 || index>=total())return false;
      if(!preview)setPrinter(index);
      else{
        int old=printer,oldPage=page;
        printer=index;page=0;buildGrid();
        render(view);
        printer=old;page=oldPage;buildGrid();
      }
    }else{
      int next=page+step;
      if(next<0 || next>=grid.count)return false;
      page=next;
      if(preview){render(view);page-=step;}
      else dirty=true;
    }
    return true;
  }
  if((view!=View::Info && view!=View::Slot) || abs(direction)!=2)return false;
  int row=page;
  Bay from=origin(row);
  Bay b=grid.adjacent(row,from,step,3);
  if(!b.valid())return false;
  bool locked=view==View::Info || readOnly;
  if(preview){
    Bay old=selected;
    bool saved=readOnly;
    selected=b;readOnly=locked;
    render(View::Slot);
    selected=old;readOnly=saved;
  }else{
    page=row;
    useScan=false;
    waitRemoval=present();
    choose(b,locked);
  }
  return true;
}

}
void paint(){
  if(tracking)return;
  dirty=false;
  render(view);
  flushPanel();
}
void tick(){
  if(!active() || tracking)return;
  if(waitRemoval && scanCompleted && lastScannedId.isEmpty()){
    waitRemoval=false;
    dirty=true;
  }
  if(!dirty && !waitRemoval && !useScan && present() &&
     (view==View::Overview || (view==View::Slot && !readOnlyBay()))){
    tag=lastScannedId;
    waitRemoval=true;
    queue(view==View::Overview?Job::Inspect:Job::Lookup);
  }
  if(dirty)paint();
}
void beginGesture(int x,int y){
  (void)x;
  started=view;
  // Do not accept the previous screen's controls while the new rows are
  // still being transferred. Confirm still requires all relevant content.
  gestureArmed=!dirty && !panelRowsPending(y-8,y+9) &&
      (view!=View::Confirm || (!panelRowsPending(105,390) && !panelRowsPending(412,466)));
  tracking=true;cachePreview=false;
  neighbor=lastShift=0;
}
bool scaleGestureActive(){return tracking && started==View::Scale && neighbor!=0;}
void beginScaleGesture(){
  started=View::Scale;tracking=true;gestureArmed=!panelPending()&&!restartAt;
  neighbor=lastShift=0;cachePreview=false;
}
void finishScaleGesture(bool commit){
  if(!tracking||started!=View::Scale)return;
  const bool restore=neighbor!=0;
  tracking=gestureArmed=false;neighbor=lastShift=0;
  if(cachePreview && frames){memcpy(frames,frames+pixels,pixels*2);cachedAms=true;}
  cachePreview=false;
  if(restore&&!commit&&!active())draw();
}
void cancelGesture(){
  if(!tracking)return;
  if(started==View::Scale){finishScaleGesture(false);return;}
  tracking=false;
  gestureArmed=false;
  if(neighbor)dirty=true; // redraw the original view, not a partial slide
  neighbor=lastShift=0;
}
void drag(int axis,int dx,int dy){
  if(!tracking || !gestureArmed || dirty || started!=view || !axis || writing)return;
  if(view==View::Scale && axis!=2)return;
  if(view!=View::Scale && view!=View::Overview && view!=View::Slot && view!=View::Info)return;
  int shift=axis==2?dx:dy;
  // Zwischenschritte zusammenfassen, solange das LCD noch uebertraegt.
  if(abs(shift-lastShift)<4 || (neighbor && panelPending()))return;
  auto dst=static_cast<uint16_t*>(screen.getPointer());
  if(!frames)frames=static_cast<uint16_t*>(ps_malloc(2*pixels*sizeof(uint16_t)));
  if(!frames)return; // Navigation bleibt auch ohne Vorschaupuffer moeglich.
  auto next=frames+pixels;
  int dir=shift<0?axis:-axis;
  if(!neighbor){
    if(view==View::Scale && cachedAms){memcpy(next,frames,pixels*2);cachePreview=true;}
    cachedAms=false;
    memcpy(frames,dst,pixels*2);
  }
  if(neighbor!=dir){
    bool valid=false;
    if(view==View::Scale){
      valid=dir==2 && !restartAt && serverMode();
      if(valid){
        if(cachePreview)memcpy(dst,next,pixels*2);
        else{screen.setTextSize(1);screen.setTextDatum(MC_DATUM);header("AMS-Terminal");label("Lade Spulenwerk ...",215,4,mint);screen.setTextDatum(TL_DATUM);screen.setTextFont(1);}
      }
    }else if(view==View::Overview && TouchNavigation::overviewSwipe(dir,printer,total())==TouchNavigation::OverviewAction::Scale){
      // A render-only scale preview; no stock, NFC or mode state is changed.
      renderScalePreview();valid=true;
    }else valid=navigate(dir,true);
    if(!valid){
      if(neighbor){memcpy(dst,frames,pixels*2);flushPanel();}
      neighbor=lastShift=0;
      return;
    }
    memcpy(next,dst,pixels*2);
    if(axis==1){
      memcpy(dst,frames,92*640);
      memcpy(dst+364*320,frames+364*320,116*640);
    }
    neighbor=dir;
  }
  lastShift=shift;
  auto left=shift<0?frames:next;
  auto right=shift<0?next:frames;
  if(axis==2){
    int n=shift<0?-shift:320-shift;
    for(int y=0;y<480;y++){
      int i=y*320;
      memcpy(dst+i,left+i+n,(320-n)*2);
      memcpy(dst+i+320-n,right+i,n*2);
    }
  }else{
    constexpr int top=92,height=272;
    int n=shift<0?min(-shift,height):height-min(shift,height);
    memcpy(dst+top*320,left+(top+n)*320,(height-n)*640);
    memcpy(dst+(top+height-n)*320,right+top*320,n*640);
  }
  if(axis==1)updateRows(92,364);
  else flushPanel();
}
void release(int direction,bool moved,int x,int y){
  if(!tracking)return;
  tracking=false;
  if(!gestureArmed || dirty || view!=started || writing || restartAt){
    if(neighbor)dirty=true;
    neighbor=lastShift=0;
    return;
  }
  if(moved && view==View::Overview && TouchNavigation::overviewSwipe(direction,printer,total())==TouchNavigation::OverviewAction::Scale){
    // The first printer has the scale to its left. Preserve its visual preview.
    gestureArmed=false;leave();return;
  }
  if(moved){
    if(!direction || !navigate(direction,false))dirty=neighbor!=0;
    return;
  }
  sound(Cue::Tap);
  touch(x,y);
}
void touch(int x,int y){
  if(writing || dirty || restartAt || x<8 || x>=312)return;
  bool bottom=y>=412 && y<466;
  if(view==View::Overview){
    if(y>=397 && y<452){
      if(x>=10 && x<156)leave();
      else if(x>=164 && x<310){
        if(useScan){useScan=false;dirty=true;}
        else queue(Job::Overview);
      }
      return;
    }
    if(y>=6 && y<60){first=printer/4*4;show(View::Printers);return;}
    Bay b=grid.hit(page,x,y);
    if(b.valid())choose(b,false);
  }else if(view==View::Printers){
    if(bottom){
      if(x<70 && first>0)first-=4;
      else if(x>=250 && first+4<total())first+=4;
      else if(x>=78 && x<242)show(View::Overview);
      dirty=true;
    }else if(y>=138 && y<390 && (y-138)%63<54){
      int index=first+(y-138)/63;
      if(index<total())setPrinter(index);
    }
  }else if(bottom){
    if(view==View::Slot){
      if(canRemove() && x>=160){clearing=true;show(View::Confirm);}
      else show(View::Overview);
    }else if(view==View::Info){
      useScan=x>=155;
      waitRemoval=present();
      show(View::Overview);
    }else if(view==View::Confirm){
      if(x<150){useScan=false;show(View::Overview);}
      else if(x>=160){
        if(clearing)queue(Job::Clear);
        else queue(Job::Assign); // bind to the spool displayed in the dialog
      }
    }else if(x<150)leave();
    else if(x>=160 && view!=View::Busy)queue(Job::Overview);
  }
}
