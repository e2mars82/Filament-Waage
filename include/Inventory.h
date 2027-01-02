#pragma once
#include <Arduino.h>
#include <atomic>
extern std::atomic<unsigned> displayMinutes;

// Sperrt nur den Zugriff auf die Bestandsdaten. TLS läuft außerhalb der Sperre.
class InventoryLock {
 public:
  InventoryLock();
  ~InventoryLock();
  InventoryLock(const InventoryLock&)=delete;
};
void beginInventory();
void runInventorySetup();
bool serverMode();
bool usesCard();
String startScalePairing();
bool terminalLogin(String &ip,String &identity,String &secret);
bool inventoryWritable();
bool inventoryRestartBusy();bool remoteRestartBusy();
extern bool waitForRemoval;
bool queueNewTag(const String &id);
bool tagQueued(const String &id);
void inventoryChanged();
int inventoryResult();
bool privateAddressAllowed(const String &address);
void inventoryRoutes();
void refreshInventoryDisplay();
void remoteSampleReady();
bool remoteTareDue(long raw);
void serviceRemote();
void pollRemote(const String &host,const String &device,const String &key,const String &revision);
String currentRevision();
void requestRemoteRefresh();
extern bool wakeDisplay;
void requestServerTime();
void initClockZone();
