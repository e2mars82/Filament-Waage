#pragma once
#include <stdint.h>

namespace Startup {
enum class Link { Local, Invalid, Offline, Checking, Syncing, Connected, Conflict, Blocked, Failed };
Link inventoryLink();
void begin();
void checkHardwareAndWifi(bool configured);
void finish();

// Drei getrennte Wandlungen, keine dauerhaft niedrige Datenleitung,
// kein übersteuerter ADC. Das ersetzt keine Prüfung mit Referenzgewicht.
struct Samples {
  unsigned count=0;
  bool saturated=false;
  bool allZero=true;
  bool allOnes=true;
  long latest=0;
  void add(long raw) {
    latest=raw;
    saturated|=raw<=-8388608L || raw>=8388607L;
    allZero&=raw==0;
    allOnes&=raw==-1;
    ++count;
  }
  bool valid() const { return count==3 && !saturated && !allZero && !allOnes; }
};

constexpr Link classify(bool remote,bool configured,bool blocked,bool conflict,
                        bool online,bool ready,bool confirmed,bool failed) {
  return !remote ? Link::Local :
         !configured ? Link::Invalid :
         conflict ? Link::Conflict :
         blocked ? Link::Blocked :
         !online ? Link::Offline :
         failed ? Link::Failed :
         ready && confirmed ? Link::Connected :
         confirmed ? Link::Syncing : Link::Checking;
}
}
