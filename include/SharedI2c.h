#pragma once
#include <Arduino.h>

// Wire has a shared receive buffer. Hold the bus until all bytes are consumed,
// never while waiting for the PN532 to finish a command.
#ifdef HOSYOND
class SharedI2c {
  static SemaphoreHandle_t mutex(){
    static StaticSemaphore_t storage;
    static SemaphoreHandle_t handle=xSemaphoreCreateMutexStatic(&storage);
    return handle;
  }
public:
  SharedI2c(){xSemaphoreTake(mutex(),portMAX_DELAY);}
  ~SharedI2c(){xSemaphoreGive(mutex());}
  SharedI2c(const SharedI2c&)=delete;
};
#else
struct SharedI2c {};
#endif
