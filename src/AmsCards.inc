// Gemeinsame AMS-Fachkarten. Spulenwerk liefert beide Mengen in Milligramm.
uint16_t spoolColor(Bay b,const char *color=nullptr){
  const char *rgb=color?color:(device()["colors"][key(b)]|"");
  if(strlen(rgb)!=7 || rgb[0]!='#')return amber;
  uint32_t v=strtoul(rgb+1,nullptr,16);
  return ((v>>8)&0xf800)|((v>>5)&0x07e0)|((v>>3)&0x1f);
}

String grams(JsonVariantConst mg){
  if(!mg.is<double>())return "--";
  double g=mg.as<double>()/1000.0;
  if(g>0 && g<0.05)return "<0,1 g";
  String value(g,g>=1000?0:1);
  value.replace('.',',');
  return value+" g";
}

void tile(int x,Bay b,int width,bool highlight){
  const int y=tileTop,cx=x+width/2,cy=y+57;
  if(!b.valid()){
    screen.drawRoundRect(x,y,width,tileHeight,10,card);
    label("-",y+110,2,gray,cx,66);
    return;
  }
  int64_t id=assigned(b);
  bool current=highlight && id && id==expected;
  screen.fillRoundRect(x,y,width,tileHeight,10,card);
  if(current)screen.drawRoundRect(x,y,width,tileHeight,10,mint);
  label(b.external()?"EX"+String(b.tray+1):b.unit<128?"Fach "+String(b.tray+1):"HT "+String(b.unit-127),y+16,2,white,cx,66);
  screen.fillCircle(cx,cy,26,bg);
  screen.drawCircle(cx,cy,26,current?mint:gray);
  screen.fillCircle(cx,cy,22,id?spoolColor(b):card);
  screen.drawCircle(cx,cy,16,bg);
  screen.fillCircle(cx,cy,8,bg);
  screen.drawCircle(cx,cy,8,gray);
  if(!id){label("frei",y+105,2,gray,cx,66);return;}
  label("#"+String(id),y+104,4,current?mint:white,cx,68);
  screen.drawFastHLine(x+9,y+122,width-18,bg);
  JsonVariantConst printerData=device();
  JsonVariantConst mass=printerData["amounts"][key(b)];
  label("Verbrauch",y+139,2,gray,cx,70);
  label(grams(mass["used"]),y+159,2,mint,cx,68);
  label("Rest",y+186,2,gray,cx,66);
  label(grams(mass["remaining"]),y+206,2,white,cx,68);
}

