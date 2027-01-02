#pragma once
#include <TFT_eSPI.h>
#include "DisplayRotation.h"
#include <stdarg.h>

// The ESP32 Dev lacks PSRAM for a full additional canvas. Hardware rotation
// plus a scaled portrait layout; small temporary text sprites only.
class ScaleDisplay {
  TFT_eSPI driver;
  unsigned orient=0;
  uint8_t datum=TL_DATUM,font=1,size=1;
  int cx=0,cy=0;
  uint16_t fg=TFT_WHITE,bg=TFT_BLACK;
  bool opaque=false;
  bool wide() const{return DisplayOrientation::landscape(orient);}
  int sx(int x) const{return wide()?DisplayOrientation::FitX+DisplayOrientation::scale(x):x;}
  int sy(int y) const{return wide()?DisplayOrientation::scale(y):y;}
  int sw(int x,int w) const{return sx(x+w)-sx(x);}
  int sh(int y,int h) const{return sy(y+h)-sy(y);}
  int sr(int v) const{return wide()?max(1,DisplayOrientation::scale(v)):v;}
  int render(const String& text,int x,int y,uint8_t f,uint8_t d){
    if(!wide())return driver.drawString(text,x,y,f);
    int w=driver.textWidth(text,f),h=driver.fontHeight(f);
    if(w<=0||h<=0)return 0;
    w=min(w,320);h=min(h,100);
    if(d==MC_DATUM){x-=w/2;y-=h/2;}
    TFT_eSprite scratch(&driver);
    if(!scratch.createSprite(w,h))return w;
    uint16_t key=(fg!=0xF81F && bg!=0xF81F)?0xF81F:0x001F;
    scratch.fillSprite(opaque?bg:key);
    scratch.setTextDatum(TL_DATUM);scratch.setTextFont(f);scratch.setTextSize(size);
    scratch.setTextColor(fg);scratch.drawString(text,0,0,f);
    const int dw=max(1,sw(x,w)),dh=max(1,sh(y,h));
    driver.startWrite();
    for(int j=0;j<dh;++j){
      const int iy=min(h-1,j*h/dh);
      int k=0;
      while(k<dw){
        const uint16_t color=scratch.readPixel(min(w-1,k*w/dw),iy);
        int e=k+1;
        while(e<dw && scratch.readPixel(min(w-1,e*w/dw),iy)==color)++e;
        if(opaque||color!=key)driver.drawFastHLine(sx(x)+k,sy(y)+j,e-k,color);
        k=e;
      }
    }
    driver.endWrite();
    scratch.deleteSprite();
    return w;
  }
public:
  void init(){driver.init();}
  void writecommand(uint8_t command){driver.writecommand(command);}
  int16_t textWidth(const String& s,uint8_t f){return driver.textWidth(s,f);}
  void applyRotation(unsigned r){orient=r&3;driver.setRotation(orient);}
  int16_t width(){return 320;}
  int16_t height(){return 480;}
  void fillScreen(uint32_t color){if(!wide()){driver.fillScreen(color);return;}driver.fillScreen(TFT_BLACK);driver.fillRect(DisplayOrientation::FitX,0,DisplayOrientation::FitW,320,color);}
  void fillRect(int32_t x,int32_t y,int32_t w,int32_t h,uint32_t col){driver.fillRect(sx(x),sy(y),sw(x,w),sh(y,h),col);}
  void drawRect(int32_t x,int32_t y,int32_t w,int32_t h,uint32_t col){driver.drawRect(sx(x),sy(y),sw(x,w),sh(y,h),col);}
  void fillRoundRect(int32_t x,int32_t y,int32_t w,int32_t h,int32_t r,uint32_t col){driver.fillRoundRect(sx(x),sy(y),sw(x,w),sh(y,h),sr(r),col);}
  void drawRoundRect(int32_t x,int32_t y,int32_t w,int32_t h,int32_t r,uint32_t col){driver.drawRoundRect(sx(x),sy(y),sw(x,w),sh(y,h),sr(r),col);}
  void fillCircle(int32_t x,int32_t y,int32_t r,uint32_t col){driver.fillCircle(sx(x),sy(y),sr(r),col);}
  void drawCircle(int32_t x,int32_t y,int32_t r,uint32_t col){driver.drawCircle(sx(x),sy(y),sr(r),col);}
  void drawFastHLine(int32_t x,int32_t y,int32_t w,uint32_t col){driver.drawFastHLine(sx(x),sy(y),sw(x,w),col);}
  void drawFastVLine(int32_t x,int32_t y,int32_t h,uint32_t col){driver.drawFastVLine(sx(x),sy(y),sh(y,h),col);}
  void fillTriangle(int32_t x1,int32_t y1,int32_t x2,int32_t y2,int32_t x3,int32_t y3,uint32_t col){driver.fillTriangle(sx(x1),sy(y1),sx(x2),sy(y2),sx(x3),sy(y3),col);}
  void setTextSize(uint8_t n){size=n;driver.setTextSize(n);}
  void setTextFont(uint8_t n){font=n;driver.setTextFont(n);}
  void setTextDatum(uint8_t n){datum=n;driver.setTextDatum(n);}
  void setTextColor(uint16_t f){fg=f;opaque=false;driver.setTextColor(f);}
  void setTextColor(uint16_t f,uint16_t b,bool fill=false){fg=f;bg=b;opaque=true;driver.setTextColor(f,b,fill);}
  void setCursor(int16_t x,int16_t y){cx=x;cy=y;driver.setCursor(x,y);}
  int16_t drawString(const String& s,int32_t x,int32_t y,uint8_t f){return render(s,x,y,f,datum);}
  int16_t drawString(const String& s,int32_t x,int32_t y){return render(s,x,y,font,datum);}
  size_t print(const String& s){
    if(!wide())return driver.print(s);
    cx+=render(s,cx,cy,font,TL_DATUM);return s.length();
  }
  size_t printf(const char *fmt,...){
    char buffer[128];va_list ap;va_start(ap,fmt);int n=vsnprintf(buffer,sizeof buffer,fmt,ap);va_end(ap);
    if(n<0)return 0;return print(String(buffer));
  }
};
