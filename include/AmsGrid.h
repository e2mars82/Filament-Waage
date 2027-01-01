#pragma once
#include <stdint.h>
#include <initializer_list>

// Unit numbers use Spulenwerk's 0..127 and 128..143 ranges.
constexpr int externalUnit=144; // UI-only sentinel for ext0 and ext1
struct Bay {
  constexpr bool external()const{return unit==externalUnit;}
  int unit=-1, tray=-1;
  constexpr bool valid()const{return unit>=0 && tray>=0;}
};
struct AmsRow {
  int base=-1;
  constexpr bool ht()const{return base>=128 && base<externalUnit;}
  constexpr int columns()const{return base==externalUnit?2:4;}
  constexpr int pitch()const{return 304/columns();}
};
constexpr int tileTop=138,tileHeight=224;
struct Grid {
  uint8_t masks[145]={};
  AmsRow rows[133]={};
  int count=0;

  constexpr void add(int unit,int tray){
    if(unit<0 || unit>externalUnit || tray<0)return;
    const int limit=unit==externalUnit?2:(unit<128?4:1);
    if(tray<limit)masks[unit]|=uint8_t(1u<<tray);
  }
  constexpr void build(){
    count=0;
    for(int u=0;u<128;u++)if(masks[u])rows[count++]={u};
    for(int u=128;u<externalUnit;u+=4){
      if(masks[u]|masks[u+1]|masks[u+2]|masks[u+3])rows[count++]={u};
    }
    if(masks[externalUnit])rows[count++]={externalUnit};
  }

  // Rendering and touch always resolve the same physical address. Each HT
  // column represents a separate unit with tray zero, never AMS 1 / tray zero.
  constexpr Bay bay(int page,int col)const{
    if(page<0 || page>=count || col<0 || col>=rows[page].columns())return {-1,-1};
    const auto &row=rows[page];
    const int unit=row.ht()?row.base+col:row.base;
    const int tray=row.ht()?0:col;
    if(unit<0 || unit>externalUnit || !(masks[unit] & (1u<<tray)))return {-1,-1};
    return {unit,tray};
  }
  // Walk physical positions, including unoccupied bays but skipping gaps.
  // An invalid starting bay means start at the first/last position.
  constexpr Bay adjacent(int &page,Bay from,int step,uint8_t externalMask)const{
    if(step!=1 && step!=-1)return {};
    int pos=step>0?-1:count*4;
    if(from.valid()){
      if(page<0 || page>=count)return {};
      int col=rows[page].ht()?from.unit-rows[page].base:from.tray;
      Bay current=bay(page,col);
      if(current.unit!=from.unit || current.tray!=from.tray)return {};
      pos=page*4+col;
    }
    for(pos+=step;pos>=0 && pos<count*4;pos+=step){
      Bay b=bay(pos/4,pos%4);
      if(!b.valid() || (b.external() && !(externalMask&(1<<b.tray))))continue;
      page=pos/4;
      return b;
    }
    return {};
  }
  constexpr Bay hit(int offset,int x,int y)const{
    if(offset<0 || offset>=count || x<8 || x>=312 || y<tileTop || y>=tileTop+tileHeight)return {-1,-1};
    int pitch=rows[offset].pitch();
    if((x-8)%pitch>=pitch-4)return {-1,-1};
    return bay(offset,(x-8)/pitch);
  }
};

constexpr bool gridTest(){
  Grid g{};
  for(int id:{132,129,130,128,131,143})g.add(id,0);
  for(int i=0;i<4;i++){g.add(1,i);g.add(0,i);}
  g.add(145,0);g.add(externalUnit,0);g.add(externalUnit,1);g.add(129,2);
  g.build();
  return g.count==6 && g.hit(0,40,138).unit==0 && g.hit(0,260,361).tray==3
    && g.hit(1,260,235).unit==1 && g.hit(2,260,343).unit==131
    && g.hit(2,260,343).tray==0 && g.hit(3,30,190).unit==132
    && !g.hit(3,120,190).valid() && g.hit(4,260,230).unit==143
    && !g.hit(0,80,150).valid() && !g.hit(0,25,137).valid()
    && !g.hit(0,25,362).valid() && g.hit(5,20,333).external()
    && g.hit(5,155,205).tray==0 && !g.hit(5,157,205).valid()
    && g.hit(5,160,205).tray==1 && !g.hit(6,250,205).valid();
}

constexpr bool h2cPages(){
  Grid g{};
  for(int tray=0;tray<4;tray++){g.add(0,tray);g.add(1,tray);}
  g.add(0,0);g.add(externalUnit,0);g.add(externalUnit,1);g.add(externalUnit,0);
  g.build();
  return g.count==3 && g.rows[0].base==0 && g.rows[1].base==1
    && g.rows[2].base==externalUnit && g.hit(2,80,240).external()
    && g.hit(2,80,240).tray==0 && g.hit(2,240,240).external()
    && g.hit(2,240,240).tray==1 && !g.bay(2,2).valid() && !g.bay(2,3).valid();
}

// Reuse one grid as the server adds and removes HTs. Exercise all nonempty
// combinations on page three, with a populated 0:0 and both external feeds.
constexpr bool htPageTest(){
  Grid g{};
  for(int tray=0;tray<4;++tray){g.add(0,tray);g.add(1,tray);}
  g.add(externalUnit,0);g.add(externalUnit,1);
  for(int bits=15;bits>0;--bits){
    for(int col=0;col<4;++col)g.masks[128+col]=(bits>>col)&1;
    g.build();
    if(g.count!=4 || g.rows[2].base!=128 || g.rows[3].base!=externalUnit)return false;
    for(int col=0;col<4;++col){
      const Bay drawn=g.bay(2,col), tapped=g.hit(2,44+76*col,230);
      if(drawn.unit!=tapped.unit || drawn.tray!=tapped.tray)return false;
      if(bits&(1<<col)){
        if(drawn.unit!=128+col || drawn.tray!=0)return false;
      }else if(drawn.valid())return false;
    }
  }
  return !g.hit(2,307,361).valid() && g.hit(0,44,230).unit==0;
}

constexpr bool navigationTest(){
  Grid g{};
  for(int t=0;t<4;t++){g.add(0,t);g.add(1,t);}
  g.add(128,0);g.add(131,0);g.add(externalUnit,0);g.add(externalUnit,1);
  g.build();
  int page=0;
  if(g.adjacent(page,{0,0},-1,3).valid() || page!=0)return false;
  Bay b=g.adjacent(page,{0,3},1,3);
  if(page!=1 || b.unit!=1 || b.tray!=0)return false;
  b=g.adjacent(page,{1,3},1,3);
  if(page!=2 || b.unit!=128)return false;
  b=g.adjacent(page,b,1,3);
  if(b.unit!=131)return false;
  if(g.adjacent(page,b,1,0).valid() || page!=2)return false;
  b=g.adjacent(page,b,1,2);
  if(page!=3 || !b.external() || b.tray!=1)return false;
  if(g.adjacent(page,b,1,3).valid())return false;
  b=g.adjacent(page,b,-1,3);
  if(!b.external() || b.tray!=0)return false;
  return g.adjacent(page,b,-1,3).unit==131 && page==2;
}

// MinGW GCC 5 evaluates the array updates incorrectly in constexpr.
// The host test also runs all four checks at runtime.
#if !defined(__MINGW32__) || __GNUC__ >= 6
static_assert(gridTest(),"Invalid AMS touch mapping");
static_assert(h2cPages(),"H2C: external page must only contain EX1 and EX2");
static_assert(htPageTest(),"HT gaps must never resolve to AMS 1");
static_assert(navigationTest(),"Horizontal bay order");
#endif
