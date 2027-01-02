#include "App.h"
#include "Startup.h"

// Hardwarestart: Display/Touch, Status-LED, Waage, SD, NFC und Netzwerk.
void setup()  {
  // GPIO27 ist aktiv HIGH: als allererste Aktion dunkel halten, noch vor
  // Serial-Start, Wartezeiten und Initialisierung der übrigen Hardware.
  pinMode(PIN_TFT_BL,OUTPUT);
  digitalWrite(PIN_TFT_BL,LOW);
  Serial.begin(115200);
  delay(300);
  sensorMutex=xSemaphoreCreateMutex();
  if(!sensorMutex) {
    debugPrintln("[SENSOREN] FEHLER: Mutex konnte nicht angelegt werden");
  }
  debugPrintf("\n=== Filament-Rollenwaage v%s startet ===\n",FIRMWARE_VERSION);
  // Touch teilt sich den LCD-Bus und darf während der LCD-Initialisierung
  // nicht selektiert sein.
#ifdef HOSYOND
  pinMode(AUDIO_ENABLE,OUTPUT);
  digitalWrite(AUDIO_ENABLE,HIGH);
  Wire.begin(PIN_I2C_SDA,PIN_I2C_SCL,100000);
#else
  pinMode(PIN_TOUCH_CS,OUTPUT);
  digitalWrite(PIN_TOUCH_CS,HIGH);
  pinMode(PIN_TOUCH_IRQ,INPUT);
  SPI.begin(PIN_SPI_SCK,PIN_SPI_MISO,PIN_SPI_MOSI);
#endif
  initStatusLed();
  preferences.begin("filament",false);
  displayMinutes=preferences.getUInt("lcdMinutes",5);
  const uint16_t configuredRotation=preferences.getUShort("lcdRotation",DISPLAY_ROTATION_DEGREES);
  displayOrientation=DisplayOrientation::valid(configuredRotation)?configuredRotation/90:DISPLAY_ROTATION;
  loadLedSettings();
  hxCalibration=preferences.isKey("hxcal")?preferences.getFloat("hxcal",HX711_CALIBRATION):HX711_CALIBRATION;
  requestedHxCalibration.store(hxCalibration);
  weightDecimals=preferences.getUChar("wdec",1);
  if(weightDecimals>1)weightDecimals=1;
  analogReadResolution(12);
  (void)analogRead(PIN_BATTERY_ADC); // Erst den ADC-Kanal registrieren.
  analogSetPinAttenuation(PIN_BATTERY_ADC,ADC_11db);
  debugPrintln("[START] Batterie-ADC eingerichtet");
#ifdef HOSYOND
#ifdef PANEL35
  debugPrintln("[LCD] ES3C35P ST77922 QSPI");
#else
  debugPrintln("[LCD] ES3C40P ST7796S SPI DMA");
#endif
  if(!makeFrame()){
    for(;;){delay(5000);debugPrintln("[LCD] Kein Bildspeicher. Board und PSRAM pruefen.");}
  }
  startPanel();
#else
  screen.init();
  screen.applyRotation(displayOrientation);
#endif
  // Nach Reset undefinierter Bildspeicher: unsichtbar vollständig löschen.
  debugPrintln("[LCD] Initialisierung abgeschlossen");
  screen.fillScreen(TFT_BLACK);
  Startup::begin();
  debugPrintln("[LCD] Startbild gezeichnet");
#ifdef HOSYOND
  panelReady=startTouch();
  debugPrintln("[START] Audio");
  startSound();
  sound(panelReady?Cue::Panel:Cue::Error);
#else
  debugPrintf("[SPI] LCD/Touch: SCK=%d MISO=%d MOSI=%d | Touch CS=%d IRQ=%d\n",PIN_SPI_SCK,PIN_SPI_MISO,PIN_SPI_MOSI,PIN_TOUCH_CS,PIN_TOUCH_IRQ);
#endif
  if(ENABLE_HX711) {
    scale.begin(PIN_HX711_DOUT,PIN_HX711_SCK);
    scale.set_scale(hxCalibration);
    // Auch beim ESP-Neustart könnte der separat versorgte PN532 noch ein
    // aktives Feld haben. Start-Tara daher erst im bestätigten Ruhefenster.
    tareRequested.store(true);
    debugPrintf("[HX711] Aktiv, Start-Tara vorgemerkt, Kalibrierwert: %.2f\n",hxCalibration);
  }
  else debugPrintln("[HX711] Deaktiviert via Config");
#ifdef HOSYOND
  if(ENABLE_SD_CARD) {
    sdReady=SD_MMC.setPins(SD_CLK_PIN,SD_CMD_PIN,SD_D0_PIN) && SD_MMC.begin("/sdcard",true,false);
#else
  sdSpi.begin(PIN_SD_SCK,PIN_SD_MISO,PIN_SD_MOSI,PIN_SD_CS);
  if(ENABLE_SD_CARD) {
    sdReady=SD.begin(PIN_SD_CS,sdSpi);
#endif
    debugPrintf("[SD] %s\n",sdReady?"Karte bereit":"Keine Karte - Spulenwerk funktioniert ohne SD");
  }
  else debugPrintln("[SD] Deaktiviert via Config");
  loadDb();
  if(ENABLE_PN532 && PN532_I2C_ONLY) {
#ifndef HOSYOND
    Wire.begin(PIN_I2C_SDA,PIN_I2C_SCL);
#endif
    initNfc();
  }
  else debugPrintln("[PN532] Deaktiviert via Config");
  loadCustomValues("makers",customMakers);
  loadCustomValues("materials",customMaterials);
  loadSpoolTypes();
  touchCal.valid=preferences.getBool("tcal",false);
  if(touchCal.valid) {
    touchCal.ax=preferences.getFloat("tax");
    touchCal.bx=preferences.getFloat("tbx");
    touchCal.cx=preferences.getFloat("tcx");
    touchCal.ay=preferences.getFloat("tay");
    touchCal.by=preferences.getFloat("tby");
    touchCal.cy=preferences.getFloat("tcy");
    debugPrintln("[TOUCH] Gespeicherte Kalibrierung geladen");
  }
  String ssid=preferences.isKey("ssid")?preferences.getString("ssid"):String();
  String pass=preferences.isKey("pass")?preferences.getString("pass"):String();
  WiFi.mode(WIFI_STA);
  if(ssid.length()) {
    bool dhcp=preferences.getBool("dhcp",true);
    if(!dhcp) {
      IPAddress ip,gw,mask;
      if(ip.fromString(preferences.getString("ip"))&&gw.fromString(preferences.getString("gw"))&&mask.fromString(preferences.getString("mask"))) {
        WiFi.config(ip,gw,mask);
        debugPrintf("[WLAN] Statische IP: %s\n",ip.toString().c_str());
      }
      else debugPrintln("[WLAN] Ungueltige statische IP, verwende DHCP");
    }
    debugPrintf("[WLAN] Verbinde mit gespeichertem Netzwerk %s\n",ssid.c_str());
    WiFi.begin(ssid.c_str(),pass.c_str());
  }
  Startup::checkHardwareAndWifi(ssid.length()>0);
  if(WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())!=0)debugPrintf("[WLAN] Verbunden: http://%s\n",WiFi.localIP().toString().c_str());
  else startWifiSetup();
  runInventorySetup();
  initClockZone();
  beginInventory();
  syncNtpAtStart(false);
  Startup::finish();
  web();
  xTaskCreatePinnedToCore(networkMonitorTask,"Netzwerk",4096,nullptr,1,&networkTaskHandle,0);
#ifdef HOSYOND
  debugPrintln("[CPU] Core 0: WLAN/WebUI/NFC/HX711 | Core 1: LCD/Touch");
#else
  debugPrintln("[CPU] Core 0: WLAN/WebUI/Internet | Core 1: LCD/Touch/NFC/HX711");
#endif
  debugPrintln("[WEB] Server gestartet");
  InventoryLock inventory;
#ifdef HOSYOND
  startPanelUpdates();
#endif
  draw();
#ifdef HOSYOND
  startSensorWorker();
  // UI vor den Anwendungstasks, aber unterhalb der Systemdienste.
  vTaskPrioritySet(nullptr,2);
#endif
  debugPrintln("[LCD] Startprüfung beendet – Waagenansicht aktiv");
}
void loop()  {
  if(!timeIsValid() && WiFi.status()==WL_CONNECTED && millis()-lastNtpAttempt>15000) syncNtpAtStart(false);
  const unsigned long deadline=restartAt.load();
  if(deadline && int32_t(millis()-deadline)>=0){InventoryLock guard;
    const unsigned long confirmed=restartAt.load();
    if(confirmed && int32_t(millis()-confirmed)>=0)ESP.restart();
  }
  if(wifiSetupMode)dns.processNextRequest();
  // Touch hat Vorrang vor Wiegen, NFC und LCD-Refresh. Dadurch reagieren die
  // Buttons sofort, auch wenn gerade eine Messung oder NFC-Suche ansteht.
#ifdef HOSYOND
  bool pendingPanel=false;
#endif
  {
    InventoryLock inventory;
    refreshInventoryDisplay();
#ifdef HOSYOND
    consumeSensorScan(); // apply fresh selection before handling an input
#endif
    handleTouch();
#ifdef HOSYOND
    if(!sensorWorkerRunning()){serviceSensors();consumeSensorScan();}
#else
    serviceSensors();
#endif
    Ams::tick();
    serviceRemote();
    if(millis()-lastLcdWeightUpdate>=250) {
      lastLcdWeightUpdate=millis();
      drawLiveWeight();
    }
    if(millis()-lastSerialReport>1000) {
      lastSerialReport=millis();
      debugPrintf("[HX711] Gewicht: %.1f g | aktive ID: %s\n",liveWeight,activeId.length()?activeId.c_str():"--");
    }
#ifdef HOSYOND
    servicePanel();
    pendingPanel=panelPending();
#endif
  }
  // Kurzer Scheduler-Yield; kein 30-ms-Raster mehr für 100-ms-Messabstände.
#ifdef HOSYOND
  // Zwischen Bildpaketen direkt zum Touch zurueckkehren. Regelmaessig
  // Zeit fuer den Idle-Task lassen, auch bei dauerhafter Wischbewegung.
  static uint32_t lastPause=0;
  if(pendingPanel && millis()-lastPause<20)return;
  lastPause=millis();
#endif
  delay(1);
}
