#include "App.h"
#include "TagReader.h"

namespace {
void applyScan(const String &id) {
  if(Ams::active())return;
    bool redraw=false;
    if(id.length())emptyNfcReads=0;
    else if(nfcReady && activeId.length() && ++emptyNfcReads>=3) {
      activeId="";
      waitForRemoval=false;
      emptyNfcReads=0;
      debugPrintln("[NFC] Drei Leseversuche ohne Daten – aktive Rolle zurückgesetzt");
      redraw=true;
    }
    // Eine Schreibsperre betrifft nur Änderungen, nie die NFC-Auswahl.
    if(id.length()) {
      const bool changed=id!=activeId;
      if(changed)waitForRemoval=false;
      const bool known=findRoll(id)!=nullptr;
      const auto action=TagReader::select(known,inventoryWritable(),tagIdReliable && !waitForRemoval);
      if(changed) {
        activeId=id;
        entryStep=0;
        spoolMenu=false;
        wakeDisplay=true;
        redraw=true;
      }
      if(action==TagReader::Selection::Create || action==TagReader::Selection::Queue) {
        if(!serverMode() || queueNewTag(id)) {
          addUnknownRoll(id);
          redraw=true;
        }
      }
      if(redraw)debugPrintf("[NFC] Tag erkannt: %s (%s)\n",id.c_str(),
          known?"bekannt":findRoll(id)?"neu angelegt":"nur Anzeige");
    }
    if(redraw)draw();
}
#ifdef HOSYOND
bool scanPending=false; // protected by InventoryLock
struct TagJob { Roll roll; String link; bool remote=false; };
enum class JobState { Idle, Queued, Running, Success, Failed };
TagJob tagJob;
JobState jobState=JobState::Idle;
bool resultPending=false;
TaskHandle_t worker=nullptr;

void serviceTagJob(){
  TagJob job;
  {
    InventoryLock guard;
    if(jobState!=JobState::Queued)return;
    job=tagJob;
    jobState=JobState::Running;
  }
  const bool ok=writeTag(job.roll,job.link);
  {
    InventoryLock guard;
    jobState=ok?JobState::Success:JobState::Failed;
    resultPending=true;
  }
}
void workerLoop(void*){
  for(;;){
    serviceTagJob();
    serviceSensors();
    vTaskDelay(pdMS_TO_TICKS(2) ? pdMS_TO_TICKS(2) : 1);
  }
}
#endif
}
#ifdef HOSYOND
bool sensorWorkerRunning(){return worker!=nullptr;}
void startSensorWorker(){
  if(!sensorMutex || xTaskCreatePinnedToCore(workerLoop,"NFC-HX711",8192,nullptr,1,&worker,0)!=pdPASS){
    worker=nullptr;
    debugPrintln("[CPU] Sensor-Worker nicht bereit; serieller Rueckfall");
  }else debugPrintln("[CPU] Sensor-Worker Core 0 bereit");
}
// Call with InventoryLock (recursive on the UI and web paths).
bool tagWriteBusy(){return jobState==JobState::Queued||jobState==JobState::Running||resultPending;}
const char *tagWriteStatus(){
  if(jobState==JobState::Queued||jobState==JobState::Running)return "pending";
  if(jobState==JobState::Success)return "ok";
  if(jobState==JobState::Failed)return "failed";
  return "idle";
}
bool requestTagWrite(const Roll &roll,const String &link,bool remote){
  InventoryLock guard;
  if(restartAt || !ENABLE_PN532 || !sensorWorkerRunning() || tagWriteBusy())return false;
  tagJob={roll,link,remote};
  jobState=JobState::Queued;
  return true;
}
void consumeSensorScan(){
  if(scanPending){scanPending=false;applyScan(lastScannedId);}
  if(resultPending){
    resultPending=false;
    const bool ok=jobState==JobState::Success;
    if(tagJob.remote)remoteWriteFinished(ok);
    else if(!ok)sound(Cue::Error);
    debugPrintf("[NFC] Hintergrund-Schreiben %s: %s\n",tagJob.roll.id.c_str(),ok?"OK":"FEHLER");
    if(!Ams::active())draw();
  }
}
#endif

// Aufrufer hält sensorMutex. Auch bei einer verzögerten loop() darf der
// erste nach NFC festgehaltene ADC-Wert nicht in den Mittelwert gelangen.
void startWeightMeasurements(uint32_t now) {
  sensorTiming.startMeasurements(now);
  hxDiscardPending=true;
}
// Zeitgesteuerter Sensorablauf statt delay(500)/delay(100). Während der
// Beruhigung und zwischen Messungen bleiben Touch und Anzeige bedienbar.
void serviceSensors() {
  SensorLock lock;
  if(!lock)return;

  uint32_t now=millis();
  if(rgbReadActive && uint32_t(now-rgbReadStartedAt)>=180)rgbOff();
  const float requestedFactor=requestedHxCalibration.load();
  if(ENABLE_HX711 && scale.get_scale()!=requestedFactor) {
    scale.set_scale(requestedFactor);
    startWeightMeasurements(now);
    debugPrintln("[HX711] Kalibrierung übernommen, neue Messreihe gestartet");
  }

  if(sensorTiming.pollDue(now)) {
    sensorTiming.pollStarted(now);
    debugPrintf("[NFC] Lesezyklus gestartet bei %lu ms\n",(unsigned long)now);
    String id=scanNfc();
    const uint32_t finishedAt=millis();
    // Ein anliegender Tag soll nicht jede Sekunde erneut piepen.
    static String heard;
    static uint8_t misses=0;
    // Never hold InventoryLock while waiting for an NFC command.
    InventoryLock inventory;
    tagIdReliable=hardwareTagReliability();
    if(lastScannedId!=id)hxHasSample=false;
    lastScannedId=id;
    lastScanFinishedAt=finishedAt;
    scanCompleted=true;
    if(id.length() && tagIdReliable){
      if(heard!=id)sound(Cue::Tag);
      heard=id;
      misses=0;
    }else if(misses<3 && ++misses==3)heard="";
    // Bei aktivem NFC startet endFieldSession() die Pause erst nach Feld AUS.
    if(ENABLE_HX711 && !ENABLE_PN532)startWeightMeasurements(finishedAt);
    debugPrintf("[NFC] Lesen beendet bei %lu ms; Gewicht in %lu ms\n",
                (unsigned long)finishedAt,(unsigned long)HX711_AFTER_NFC_DELAY_MS);

#ifdef HOSYOND
    // UI consumes the newly published scan on its own core.
    scanPending=true;
#else
    applyScan(id);
#endif
    // Erst im nächsten Schleifendurchlauf den ADC bedienen, nie während NFC.
    return;
  }

  if(!ENABLE_HX711 || !sensorTiming.measuring())return;
  InventoryLock inventory;
  if(!nfcFieldIsOff()) {
    sensorTiming.cancelMeasurements();
    return;
  }
  hxReady=scale.is_ready();
  if(hxDiscardPending && hxReady) {
    (void)scale.read();
    hxDiscardPending=false;
    return;
  }
  if(sensorTiming.settling(now)) {
    // Der HX711 hält einen fertigen Wert bis zum Auslesen fest. Deshalb
    // während der Pause alte/gestörte Wandlungen verwerfen, nicht mitteln.
    // is_ready() verhindert blockierendes Warten auf einen fehlenden Sensor.
    if(hxReady)(void)scale.read();
    return;
  }
  if(!sensorTiming.sampleDue(now))return;
  static bool timeoutReported=false;
  if(sensorTiming.timedOut(now)) {
    if(!timeoutReported)sound(Cue::Error);
    timeoutReported=true;
    sensorTiming.cancelMeasurements();
    hxReady=false;
    debugPrintln("[HX711] Messreihe abgebrochen: Bereitschaft/Zeitfenster überschritten; letzter Wert bleibt");
    return;
  }
  if(!hxReady)return;

  timeoutReported=false;
  const long raw=scale.read();
  if(tareRequested.exchange(false) || remoteTareDue(raw)) {
    // Tara aus genau einem frischen Messwert, erst im störungsarmen Fenster.
    scale.set_offset(raw);
    sound(Cue::Tare);
    liveWeight=0;
    hxHasSample=true;
    startWeightMeasurements(millis());
    debugPrintln("[HX711] Tara aus einem Messwert gesetzt; Messreihe neu gestartet");
    return;
  }
  const float sample=min(float((double(raw)-scale.get_offset())/scale.get_scale()),
                         SCALE_MAX_WEIGHT_G);
  if(!isfinite(sample)) {
    sensorTiming.cancelMeasurements();
    debugPrintln("[HX711] Ungültiger Messwert verworfen");
    return;
  }
  sensorTiming.recordSample(millis(),sample);
  debugPrintf("[HX711] Messung %u/%u bei %lu ms: %.1f g\n",
              sensorTiming.count(),HX711_AVERAGE_SAMPLES,(unsigned long)millis(),sample);
  if(!sensorTiming.measuring()) {
    // Nur die drei Werte dieses Zyklus veröffentlichen, keine Mischung mit
    // alten Werten oder kurzzeitige Nullwerte zwischen den Messungen.
    liveWeight=sensorTiming.mean();
    hxHasSample=true;
    remoteSampleReady();
    debugPrintf("[HX711] Neuer Mittelwert: %.1f g\n",liveWeight);
  }
}
