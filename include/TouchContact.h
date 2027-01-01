#pragma once
#include <stdint.h>

// State is derived only from valid controller samples. A short gap must not
// split one physical touch into two separate actions.
enum class TouchReading : uint8_t { Idle, Single, Invalid, BusError };
enum class TouchContact : uint8_t { Idle, Pending, Down, Cancelled };
class TouchFilter {
  bool down=false, blocked=false, releasing=false, pressing=false;
  uint8_t errors=0, releaseSamples=0;
  uint32_t pressAt=0, releaseAt=0;
public:
  TouchContact update(TouchReading sample,uint32_t now){
    if(sample==TouchReading::BusError){
      releasing=pressing=false;
      releaseSamples=0;
      if(errors<4)++errors;
      if(errors>=4){down=false;blocked=true;}
      return blocked?TouchContact::Cancelled:down?TouchContact::Down:TouchContact::Pending;
    }
    errors=0;
    if(sample==TouchReading::Invalid){
      down=false;blocked=true;pressing=releasing=false;releaseSamples=0;
      return TouchContact::Cancelled;
    }
    if(sample==TouchReading::Single){
      releasing=false;releaseSamples=0;
      if(blocked)return TouchContact::Cancelled;
      if(!down){
        if(!pressing){pressing=true;pressAt=now;}
        if(uint32_t(now-pressAt)>=9)down=true;
      }
      return down?TouchContact::Down:TouchContact::Pending;
    }
    pressing=false;
    if(!down && !blocked)return TouchContact::Idle;
    if(!releasing){releasing=true;releaseAt=now;releaseSamples=0;}
    if(releaseSamples<3)++releaseSamples;
    if(releaseSamples>=3 && uint32_t(now-releaseAt)>=40){
      blocked=down=releasing=false;releaseSamples=0;
      return TouchContact::Idle;
    }
    return blocked?TouchContact::Cancelled:TouchContact::Down;
  }
};

// The same position has opposite navigation actions in the two modes.
// Always consume the transition input and require a fresh touch after a
// clean idle interval. Time arithmetic also handles millis() rollover.
class TouchModeGate {
  bool mode=false, locked=false, idle=false;
  uint32_t changedAt=0,idleAt=0;
public:
  bool observe(bool next,uint32_t now){
    if(next==mode)return false;
    mode=next;locked=true;idle=false;changedAt=now;return true;
  }
  bool allows(TouchContact contact,uint32_t now){
    if(!locked)return true;
    if(contact!=TouchContact::Idle){idle=false;return false;}
    if(!idle){idle=true;idleAt=now;}
    if(uint32_t(now-changedAt)>=180 && uint32_t(now-idleAt)>=70)locked=false;
    return false;
  }
};
