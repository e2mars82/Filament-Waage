#pragma once

namespace TouchNavigation {
// Signed steps follow the visible, rotation-corrected display coordinates.
enum Axis { Undecided=0, Vertical=1, Horizontal=2 };
struct Gesture {
  int sx=0,sy=0,dx=0,dy=0;
  bool moved=false;
  Axis axis=Undecided;
  constexpr void update(int x,int y){
    dx=x-sx;dy=y-sy;
    if(dx*dx+dy*dy>16*16)moved=true;
    if(moved && axis==Undecided){
      int ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
      if(ax*4>ay*5)axis=Horizontal;
      else if(ay*4>ax*5)axis=Vertical;
    }
  }
  constexpr int direction()const{
    const int distance=axis==Horizontal?dx:dy;
    if(axis==Undecided || distance*distance<48*48)return 0;
    return distance<0?axis:-int(axis);
  }
};
enum class OverviewAction { Ignore, PreviousPrinter, NextPrinter, Scale };
constexpr OverviewAction overviewSwipe(int direction,int printer,int total){
  if(total<=0||printer<0||printer>=total)return OverviewAction::Ignore;
  if(direction==-Horizontal)return printer==0?OverviewAction::Scale:OverviewAction::PreviousPrinter;
  if(direction==Horizontal&&printer+1<total)return OverviewAction::NextPrinter;
  return OverviewAction::Ignore;
}
constexpr bool enterAms(int direction,bool server,bool spoolMenu,bool pairing,bool restart){
 return direction==Horizontal&&server&&!spoolMenu&&!pairing&&!restart;
}
}