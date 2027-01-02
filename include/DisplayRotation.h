#pragma once
#include <stdint.h>

// Virtual 320x480 canvas. Landscape fits proportionally into 480x320.
namespace DisplayOrientation {
constexpr int W=320,H=480,FitW=214,FitX=(480-FitW)/2;
constexpr bool valid(int n){return n==0||n==90||n==180||n==270;}
constexpr bool landscape(unsigned r){return (r&1)!=0;}
struct Point{int x,y;};
constexpr int scale(int v){return v*2/3;}
constexpr Point fitted(int x,int y,unsigned r){
  return landscape(r)?Point{FitX+scale(x),scale(y)}:Point{x,y};
}
constexpr Point orientedToPhysical(int x,int y,unsigned r){
  switch(r&3){case 1:return {W-1-y,x};case 2:return {W-1-x,H-1-y};case 3:return {y,H-1-x};default:return {x,y};}
}
constexpr Point physicalToOriented(int x,int y,unsigned r){
  switch(r&3){case 1:return {y,W-1-x};case 2:return {W-1-x,H-1-y};case 3:return {H-1-y,x};default:return {x,y};}
}
constexpr Point toPhysical(int x,int y,unsigned r){auto a=fitted(x,y,r);return orientedToPhysical(a.x,a.y,r);}
constexpr Point fromPhysical(int x,int y,unsigned r){
  auto a=physicalToOriented(x,y,r);
  if(!landscape(r))return a;
  if(a.x<FitX||a.x>=FitX+FitW||a.y<0||a.y>=W)return {-1,-1};
  const int lx=(a.x-FitX)*3/2,ly=a.y*3/2;
  return {lx>=W?W-1:lx,ly>=H?H-1:ly};
}
}
