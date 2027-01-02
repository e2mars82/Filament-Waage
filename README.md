# Filament-Rollenwaage für ESP32 · Firmware 8.5

Die Waage erkennt Filamentrollen per NFC und zeigt Gesamtgewicht, Materialgewicht und die Änderung seit der letzten Wiegung an. Sie arbeitet lokal mit einer microSD-Karte oder synchronisiert die Rollen mit **Spulenwerk** im eigenen Netzwerk. Touchscreen und WebUI bleiben auch ohne Server nutzbar.

## WebUI-Einstellungen ab 8.5
Alle Einstellungsfunktionen sind in die Bereiche **Anzeige**, **Waage**, **Verbindung**, **Filament** und **System** aufgeteilt. Die Tabs passen sich kleinen Bildschirmen an. Unter Anzeige befindet sich neben der Display-Ausrichtung der Neustart der Waage (kein Werksreset). Die Einstellungen bleiben im internen Flash erhalten; die aktive Ausrichtung wird nach dem Neustart übernommen.

Bei Hosyond-Displays folgen die Übergänge zwischen Waage und AMS beim Wischen dem vorhandenen horizontalen Seitenwechsel. Beim ersten Öffnen wird eine Ladeansicht eingeblendet, bis die aktuellen Spulenwerk-Daten bereit sind. Auf dem klassischen ESP32 bleibt der direkte Übergang ohne zusätzlichen Bildspeicher bestehen.

## Fehlerkorrektur 8.4
Die Web-API unterscheidet die Anzeigezeit und Display-Ausrichtung jetzt exakt. In 8.3 konnte die Anzeigezeit-Route die Rotationsanfrage abfangen. Der Winkel wird im internen NVS-Flash geschrieben, direkt zurueckgelesen und bestaetigt. Eine SD-Karte ist fuer Systemdaten nicht erforderlich. Bei einem echten Flashfehler zeigt die WebUI den NVS-Fehlercode an. Ein Neustart uebernimmt den Winkel. Bestehende WLAN- und Kalibrierungsdaten werden nicht zurueckgesetzt.

## AMS-Wischgesten ab 8.4

Auf dem Waagenmonitor von rechts nach links wischen, um das AMS-Terminal beim ersten Drucker zu öffnen. Im ersten AMS-Drucker von links nach rechts wischen, um zur Waage zurückzukehren. Die weiteren Drucker bleiben horizontal erreichbar. Bestehende Schaltflächen bleiben aktiv. Nur bei verbundenem Spulenwerk, nicht in Dialogen oder beim Schreiben. Gilt für alle drei Display-Profile.

## Display-Ausrichtung ab 8.3

In der WebUI unter **Einstellungen → Display-Ausrichtung** 0°, 90°, 180° oder 270° auswählen und speichern. Die Einstellung wird dauerhaft im ESP32 gespeichert und beim nächsten Neustart angewendet. Die Auswahl **Config-Vorgabe** löscht nur die gespeicherte Winkeleinstellung; `DISPLAY_ROTATION_DEGREES` in `include/Config.h` bestimmt dann den Standard (Werkseinstellung 0°).

Die Touch-Kalibrierung bleibt auf die physischen Panelkoordinaten bezogen. Bei 90° und 270° wird die vorhandene Hochformat-Oberfläche proportional in die Querformatfläche eingepasst (seitliche schwarze Ränder); sämtliche Bedienelemente bleiben im sichtbaren Bereich. Kein zusätzlicher Vollbildspeicher beim ESP32 Dev. Keine Änderungen an der Verdrahtung.

Nach OTA-Update als Erstes 0°, 90°, 180° sowie 270° auf dem echten Gerät überprüfen, inklusive Touch-Kalibrierung, Tara, Wiegen und AMS-Navigation. Ein Zurücksetzen nur der Display-Ausrichtung ist über die WebUI möglich. Das Update wurde nicht auf Hardware geflasht.

## AMS-Fachkarten ab 8.2

Der ESP32 Dev zeigt wie die Hosyond-Displays pro belegtem Fach die Rollenfarbe, die ID, den Verbrauch und das Restgewicht in Gramm aus Spulenwerk. Freie Fächer sind mit **frei** markiert. Fehlende Gewichtsangaben erscheinen als **--**. Der Kreispfeil aktualisiert die Werte.

Die oberen Pfeile wechseln den Drucker, die unteren die Filamentzufuhr. Bei mehreren Auswahlmöglichkeiten sind die Pfeiltasten und ihre Touchbereiche jeweils 68 × 60 Pixel groß.

## Bedienung ab 8.1

Auch der ESP32 Dev hat rechts eine durchgehende Wiegetaste. Links liegen **Tara** und **AMS-Terminal**. Das Kettensymbol in der Statusleiste zeigt die Kopplung an und öffnet die Verbindungsseite. Die Spulenart lässt sich direkt in der Rollenkarte antippen.

Im klassischen AMS-Terminal bleiben die Pfeiltasten erhalten. **Zur Waage** liegt unten links. Der Kreispfeil unten rechts lädt die Übersicht neu. Im Fachdialog steht dort **Abbrechen**. Während eines laufenden Schreibvorgangs ist der Wechsel gesperrt.

Bei Hosyond hat die Bedienung Vorrang vor den Sensoraufgaben. Die serielle LCD-Diagnose gibt zusätzlich den maximalen Abstand zwischen dem Verarbeiten einer losgelassenen Geste und dem nächsten übertragenen Bildstreifen aus. Das ist keine Messung der gesamten Bedienlatenz.

## HX711 am 3,5-Zoll-Hosyond ab 8.0

Praxisprüfung am 2. Januar 2027: Auf dem ES3C35P mit GPIO45/46 wurden der Gerätestart, die Gewichtsmessung und Tara erfolgreich bestätigt. Der Strapping-Hinweis gilt weiterhin für andere Hardwarekonfigurationen.

- ES3C35P am Erweiterungsstecker P3: DOUT/DT = GPIO45, SCK/CLK = GPIO46. Beide Signale mit 3,3-V-Logikpegeln betreiben; gemeinsame Masse verwenden.
- ES3C40P (14/21) und ESP32 Dev (39/21) bleiben unveraendert. UART0 des 3,5-Zoll-Displays ist nicht mehr mit HX711 belegt.
- Wichtig: GPIO45 und GPIO46 sind Strapping-Pins. Die VDD_SPI-Spannung kann ohne fest gesetzte VDD_SPI_FORCE-eFuse beim Reset von GPIO45 abhaengen. Beim HX711 kann DOUT vor der ersten Messung HIGH sein. Kaltstart mit angeschlossenem Sensor vor dauerhaftem Verbinden pruefen. Bei Startproblemen ausschalten, HX711 bzw. DOUT trennen und die vorherige 7.9-Firmware (GPIO44/43) verwenden. Keine eFuse-Aenderung durch diese Firmware.
- Quellen: [LCDWIKI ES3C35P](https://www.lcdwiki.com/3.5inch_ESP32-S3_Display), [Espressif Hardware Design Guidelines](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/schematic-checklist.html).

## Stabiler Wechsel zwischen Waage und AMS ab 7.9

Der Touch-Einstieg und Ruecksprung liegen auf dem gleichen Displayfeld. Kurze Kontaktunterbrechungen gelten nicht mehr als Loslassen: mindestens 40 ms und drei gueltige Leermessungen sind erforderlich. I2C-Ausfaelle und ungueltige/mehrfache Kontakte brechen ein laufendes Ereignis sicher ab. Nach einem Moduswechsel werden mindestens 180 ms und eine neue druckfreie Phase abgewartet; erst danach kann ein neuer Kontakt die andere Ansicht bedienen. Schaltflaechen werden nicht vor ihrer Darstellung ausgewertet. Das behebt unbeabsichtigtes Zurueckspringen, ohne den regulaeren Wechsel zu entfernen.

## AMS-Zuweisung ab 7.8

Die nach dem NFC-Scan angezeigte Spule wird mit **Zuweisen** verbindlich fuer den ausgewaehlten Druckerplatz bestaetigt. Der Tag muss danach nicht auf dem Leser bleiben. Ein anderer gerade erkannter Tag fuehrt weiterhin zum Abbruch. Die Serverpruefung von Spulennummer, NFC-Kennung und Zuordnungsrevision bleibt erhalten, ebenso Druck- und Konfliktsperren.
Nach dem Schreibaufruf fragt die Waage die Zuordnung erneut vom Server ab. Bei Verbindungsfehlern wird nicht blind erneut geschrieben. HTTP-Fehler und die Meldung von Spulenwerk erscheinen im Dialog (und unter [AMS] im seriellen Monitor).

## Hosyond ab 7.7

- NFC-Suche und NFC-Schreibauftraege laufen mit der Gewichtsmessung in einer eigenen FreeRTOS-Aufgabe auf CPU 0. Die Bedienoberflaeche auf CPU 1 wartet nicht auf PN532-Antworten.
- Touch und PN532 koordinieren die einzelnen I2C-Transaktionen; die NFC-Wartezeiten halten den Bus nicht fest. Feld-AUS-Bestaetigung, 500-ms-Ruhezeit und frische HX711-Messwerte bleiben erhalten.
- Display: gezielt markierte 12-Zeilen-Streifen statt eines zweiten Vergleichsbilds. DMA mit 40 MHz bleibt unveraendert. Touch wird zwischen den Bildpaketen abgefragt.
- Wiegen speichert den Bestand wie bisher und stellt den NFC-Schreibauftrag in die Warteschlange. Die WebUI bzw. Spulenwerk erhalten bei NFC-Schreiben erst nach dessen Abschluss den Status. HTTP 202 mit nfc=pending; GET /api/nfc/write-status liefert pending, ok, failed oder idle.
- Im seriellen Monitor (115200 Baud) meldet [LCD] alle fuenf Sekunden Update-Rate, uebertragene Vollbildaequivalente und maximalen Touch-Abfrageabstand.
- Das klassische ESP32-Profil bleibt bei seinem bisherigen Sensortakt. Falls die neue Sensor-Aufgabe nicht gestartet werden kann, meldet die serielle Ausgabe den Rueckfall; NFC-Schreibauftraege werden dann nicht angenommen.


Der ESP32 sendet nur explizit zur Aktualisierung markierte Bildstreifen. Beide Displays verwenden DMA bei 40 MHz, das ES3C35P mit vier Datenleitungen und das ES3C40P mit einer. Die Bildwiederholrate des Panels bleibt unverändert.

Das Kettensymbol neben der Uhr öffnet die Spulenwerk-Kopplung oder zeigt den Status. Grau und getrennt bedeutet lokal, Mint bedeutet verbunden und Orange kennzeichnet eine gekoppelte Waage ohne bestätigte Serververbindung.

Links stehen **Tara** und **AMS-Terminal** untereinander. Rechts belegt **Wiegen** beide Zeilen. Die Spulenart wird direkt in der Rollenkarte eingestellt. Im AMS liegt **Zur Waage** an derselben Stelle wie der Einstieg. Rechts daneben aktualisiert der Kreispfeil die Druckerdaten. Bei ausgewählter Spule steht dort **Abbrechen**.

Die Bildausgabe erfolgt in kurzen Abschnitten mit Touch-Abfragen dazwischen. Die Wartezeiten nach Abschalten des NFC-Felds bleiben erhalten.

**Seit 7.4** erhalten beide Hosyond-Displays (ES3C35P und ES3C40P) die Fachkarten und Wischsteuerung des AMS-Terminals. Der klassische ESP32 behält die Pfeiltasten.

| Ansicht | Bedienung |
| --- | --- |
| Gekoppelte Waage | Nach links wischen oder **AMS-Terminal** antippen. |
| AMS-Übersicht | Links/rechts zum nächsten/vorherigen Drucker, hoch/runter zur nächsten/vorherigen AMS-Seite. Den Druckernamen für die Liste antippen. **Waage** beendet den Modus. |
| Fach oder Spuleninfo | Links/rechts durch die vorhandenen Fächer blättern. Aus der Spuleninfo heraus bleibt die Ansicht schreibgeschützt. |
| Spulenarten | Hoch/runter durch die Liste blättern. |

Auf Hosyond ein Fach antippen und die Rolle auflegen oder zuerst den Tag auflegen und **Zum AMS** antippen. Die Waage liest den Tag automatisch. Bis zur Bestätigung aufliegen lassen. Nur **Zuweisen** oder **Loesen** im Bestätigungsdialog ändert die Belegung.

**Seit 7.3** ist der Serverbetrieb ohne SD-Karte mit Spulenwerk ab 1.27.0.

## Speicher und Umstieg

- **Bestehende Kopplung bis 7.2** – Beim ersten Start von 7.3 die bisherige SD-Karte einlegen. Die Waage übernimmt die Verbindung aus `/server.json` in den ESP32 und entfernt die alte Datei nach der Übernahme. Den Abgleich vollständig abschließen, bevor die Karte bei ausgeschalteter Waage entnommen wird.
- **Neue Kopplung ohne SD** – Der Server liefert Rollen und Auswahllisten bei jedem Start. Zum ersten Abgleich sendet die Waage einen leeren Rollenbestand mit dem Spulentyp Standard (0 g). Spulenwerk behält bestehende Rollen. Zugangsdaten und Geräteparameter bleiben im ESP32. Bei Verbindungsverlust pausiert die Bearbeitung. Eine noch unbestätigte Änderung existiert nur im Arbeitsspeicher. Vor dem Abschalten in der WebUI „Synchronisiert“ abwarten.
- **Neue Kopplung mit SD** – Eine beschreibbare Karte vor dem Einschalten einlegen. Die Waage sichert die vorhandene Rollenliste, importiert sie mit dem gewählten Vorrang und spiegelt anschließend den bestätigten Serverbestand. Die Datei `/sw-<Geräte-ID>.id` kennzeichnet die zugehörige Karte. Eine nachträglich eingesetzte andere Karte wird nicht automatisch importiert oder überschrieben.
- **Lokaler Betrieb** – Ohne SD bleiben Rollen nur bis zum Neustart im Speicher. Vor einem Wechsel zum Serverbetrieb lokale Daten auf SD sichern. Für den lokalen Betrieb mit dauerhaftem Rollenbestand bleibt eine Karte erforderlich.

**Seit 7.2** ist das gemeinsame Pairing von Waage und AMS-Terminal über den Touchscreen ab Spulenwerk 1.27.0.

**Seit 7.1** ist die eigene [IPS-Initialisierung des ES3C40P](https://www.lcdwiki.com/res/ES3C40P/ST7796_Init.txt). Sie aktiviert die Panel-Invertierung und setzt die beiden Gammakurven des 4-Zoll-Modells. Die Farbpalette und die gespeicherten Rollenfarben bleiben erhalten.

**Seit 7.0** ist die korrigierte Startsequenz für das ES3C40P. Der ST7796S wird direkt über Arduino SPI initialisiert. TFT_eSPI zeichnet auf beiden S3-Modellen nur im PSRAM. Die serielle Ausgabe bei 115200 Baud zeigt die Schritte bis zum ersten Bild.

**Seit 6.9** sind zwei [Hosyond-Profile](#hosyond-esp32-s3) mit kapazitivem Touch und akustischen Rückmeldungen.

**Seit 6.8** ist das [AMS-Terminal](#ams-terminal) direkt auf dem Touchscreen. Die Plattform für die automatische Tara beim Einschalten leer lassen.

[Installation und Update](#installation-und-update) · [Hardware](#hardware-und-pinbelegung) · [Bedienung](#rollen-wiegen) · [Pairing](#spulenwerk-koppeln) · [Versionskonflikt](#versionskonflikt-beheben) · [Änderungen](#änderungen-seit-58)

## AMS-Terminal

Ab Spulenwerk 1.27.0 und Waagenfirmware 7.2 genügt ein gemeinsamer Zugang. Vor dem Serverupdate das Datenverzeichnis einschließlich bestand.sqlite und printer.key sichern. Das bisherige Datenvolume weiterverwenden. Der Geräteservice muss eingeschaltet sein (SCALES=1).

1. Bei Bedarf die bisherige microSD-Karte vor dem Start einsetzen, die Plattform leeren und auf dem Waagendisplay **Kettensymbol → Koppeln** wählen. Alternativ das Pairing in der WebUI der Waage starten.
2. Im selben lokalen Netz in Spulenwerk **Geräte → Filamentwaagen → Pairing starten** wählen. Innerhalb von fünf Minuten den Fingerabdruck bei **Waage + AMS** mit dem Display vergleichen. Nur bei Übereinstimmung die achtstellige PIN eingeben und den Vorrang für den Erstabgleich festlegen.
3. **Waage + AMS koppeln und synchronisieren** bestätigen. Nach dem Neustart den Erstimport abwarten. Die Waage erscheint mit derselben Geräte-ID auch unter **AMS-Terminals**. Auf dem Touchscreen **AMS-Terminal** öffnen und das Fach wählen.

Bereits gekoppelte Waagen behalten ihren Schlüssel. Nach dem Firmwareupdate unter **Geräte → Filamentwaagen** einmal **AMS aktivieren** wählen. Das erneute Pairing entfällt. Alte separate AMS-Zugänge lassen sich anschließend unter AMS-Terminals entfernen. **AMS deaktivieren** sperrt nur die Fachverwaltung. **Zugriff entziehen** bei der Waage sperrt beide Funktionen des gemeinsamen Zugangs. Eigenständige Terminals werden weiterhin separat gekoppelt.

4. Auf dem klassischen ESP32 mit den oberen Pfeilen den Drucker und mit den unteren Pfeilen das AMS auswählen. AMS HT und externe Zuführungen erscheinen, wenn Spulenwerk sie meldet.
5. Fach antippen, eine in Spulenwerk registrierte Rolle auflegen und auf dem klassischen ESP32 **Rolle prüfen** wählen. Den Tag bis zur Bestätigung liegen lassen. Ziel, bisherige Belegung, Rollennummer, Material, Hersteller und Farbe prüfen und **Zuweisen** antippen. Eine Rolle kann dabei innerhalb des Druckers umziehen.
6. Für ein belegtes Fach entfernt **Fach freigeben** nach Bestätigung nur die Zuordnung. **Neu laden** aktualisiert die Belegung. **Waage** führt zurück zur Gewichtsanzeige.

Das integrierte AMS-Terminal verwendet ausschließlich den gemeinsamen Waagenzugang. Alte Terminalzugänge können in Spulenwerk entfernt werden.

Der AMS-Modus benötigt eine Verbindung zu Spulenwerk und schreibt über TLS-PSK direkt in dessen Fachverwaltung. Scans in diesem Modus legen keine Rollen an. Unbekannte Tags zuerst in Spulenwerk registrieren oder über die gekoppelte Waage anlegen und synchronisieren. Bei laufendem Druck, geänderter Belegung oder gesperrtem Slicer-Plan kann die Zuordnung blockiert sein. Nach einer unterbrochenen Übertragung die Belegung vor einem weiteren Versuch neu laden.

## Startprüfung

![Beispiel für einen erfolgreichen Start mit Spulenwerk](Startup-6.7.png)

Mint zeigt eine erfolgreiche Prüfung, Grau einen laufenden Test, lokalen Betrieb oder eine deaktivierte Funktion. Orange weist auf ein Problem oder eine notwendige Einrichtung hin. Die Ergebnisse erscheinen auch im seriellen Monitor unter `[START]`.

| Anzeige | Was die Firmware prüft |
| --- | --- |
| WLAN | Verbindung und zugewiesene IP-Adresse. Ohne Zugang startet nach höchstens 15 Sekunden der Einrichtungs-Hotspot. |
| NFC | PN532-Firmware, SAM-Konfiguration und bestätigtes Abschalten des Funkfelds. Kein Tag erforderlich. |
| Wiegezelle | Nach bestätigter Funkpause drei frische HX711-Rohwerte. Die Prüfung erkennt ausbleibende Messungen, ein dauerhaftes Null- oder Einsbitmuster und ADC-Grenzwerte. Sie ersetzt keine Kalibrierung mit einem Prüfgewicht. |
| SD-Karte | Erkennung der microSD und Laden der Rollendaten. Die Zahl der lokal geladenen Rollen erscheint vor dem Serverabgleich. |
| Spulenwerk | Ohne Kopplung erscheint „Lokal“. „Verbunden“ setzt eine bestätigte TLS-Verbindung und einen geladenen Bestand voraus. Die Anzeige unterscheidet Kopplungsprobleme, laufenden Abgleich und Versionskonflikte. |

Die Waage wartet bis zu neun Sekunden auf den ersten Serverabgleich. Bei verzögerter Antwort läuft er im Hintergrund weiter. Eine fehlende Bestätigung des abgeschalteten NFC-Felds sperrt die Gewichtsmessung wie bisher. Die Einrichtung und Fehlerbehebung bleiben über die WebUI möglich.

## Installation und Update

Dieser Abschnitt gilt für den klassischen ESP32. Für S3-Boards siehe [Hosyond ESP32-S3](#hosyond-esp32-s3).

**Vor dem Update die SD-Karte sichern und die Plattform für die Start-Tara leer lassen.** Bei bestehender Kopplung zuerst Spulenwerk aktualisieren. Für Handy-Links wird Spulenwerk ab 1.4.0 benötigt. Die NFC-Korrektur in 6.6 erfordert gegenüber 6.5 kein weiteres Serverupdate.

| Ausgangslage | Installation |
| --- | --- |
| Erstinstallation, Firmware bis 5.8 oder anderes Partitionslayout | Einmalig per USB mit PlatformIO hochladen. Damit wird die Partitionstabelle für 4 MB Flash und zwei größere OTA-Partitionen eingerichtet. |
| Ab 5.9 mit `min_spiffs.csv` | In der WebUI unter **Einstellungen → OTA** die neu gebaute `firmware.bin` hochladen. Nach 20 Sekunden führt die WebUI zur Startseite zurück. |

Den Repository-Ordner mit [platformio.ini](platformio.ini) in PlatformIO öffnen. Die Umgebung `esp32dev` verwendet Arduino-ESP32 über pioarduino 55.03.311. PlatformIO installiert die Bibliotheken beim ersten Build.

```sh
pio run -e esp32dev
```

Die OTA-Datei liegt anschließend unter `.pio/build/esp32dev/firmware.bin`. Für den USB-Upload und die serielle Diagnose:

```sh
pio run -e esp32dev -t upload
pio device monitor -b 115200
```

Beim ersten Start mit dem WLAN **FilamentScale-…** verbinden. Das voreingestellte Passwort ist `filament123`. Unter [192.168.4.1](http://192.168.4.1) das eigene WLAN auswählen und das Passwort eingeben. Nach dem Verbinden steht die lokale IP unten rechts auf dem LCD. In der WebUI lassen sich WLAN, DHCP und statische IP ändern.

## Hosyond ESP32-S3

Vor der Installation Platinenaufdruck, Flash und PSRAM prüfen. Die Profile setzen N16R8 und 320 × 480 Pixel im Hochformat voraus. Die Angabe 240 × 320 in manchen Produkttiteln gilt für diese Konfiguration nicht. Ein abweichendes Board benötigt seinen eigenen Treiber.

| Funktion | [ES3C35P 3,5 Zoll](https://www.lcdwiki.com/3.5inch_ESP32-S3_Display) | [ES3C40P 4 Zoll](https://www.lcdwiki.com/4.0inch_ESP32-S3_Display) |
| --- | --- | --- |
| PlatformIO | es3c35p | es3c40p |
| Display | ST77922, QSPI, PSRAM-Bildspeicher | ST7796S, SPI |
| Touch | Sitronix 0x55, alternativ 0x38 | FT6336U 0x38 |
| PN532 SDA / SCL am I²C-Stecker | 38 / 39 | 16 / 15 |
| HX711 DOUT / SCK | 45 / 46 am P3-Erweiterungsstecker (Strapping-Pins, siehe Hinweis oben) | 14 / 21 am Erweiterungsstecker |
| microSD CLK / CMD / D0 | 5 / 4 / 6 | 38 / 40 / 39 |
| Hintergrundlicht / RGB / Akku | 41 / 40 / 8 | 45 / 42 / 9 |
| ES8311 MCLK / BCLK / WS / DOUT | 17 / 18 / 21 / 15 | 4 / 5 / 7 / 6 |

Die Pinangaben sind GPIO-Nummern. Sensoren mit 3,3-V-Logik und gemeinsamer Masse betreiben. Der PN532 verwendet I²C ohne IRQ und ohne Resetleitung. Der Touchcontroller und der Audiocodec teilen diesen Bus. Am 3,5-Zoll-Modell ist UART0 für die Waage reserviert. Keinen weiteren UART-Adapter anschließen. Für Diagnose und Upload natives USB verwenden. Die Verdrahtungs-PDF im Projekt gilt nur für den ursprünglichen ESP32.

Beim ersten Mal nur den zum Platinenaufdruck passenden Befehl aus dem Projektordner verwenden.

```sh
pio run -e es3c35p -t upload
pio run -e es3c40p -t upload
```

Danach für OTA ausschließlich die gleichnamige Boardvariante auswählen. Die kombinierte factory.bin ist für die Erstinstallation per USB ab Adresse 0x0 vorgesehen. Sie gehört nicht ins OTA-Formular. Bei Wechsel des Modells keine alten Touch-Kalibrierwerte übernehmen. Die HX711-Kalibrierung mit einem Referenzgewicht kontrollieren.

### Startdiagnose ab 7.0

Bei einer Neustartschleife per USB mit dem passenden PlatformIO-Profil aktualisieren. Die gespeicherten Einstellungen müssen für dieses Update nicht gelöscht werden. Nach erfolgreicher LCD-Initialisierung erscheint im seriellen Monitor die Meldung `[LCD] Startbild gezeichnet`. Bei fehlendem PSRAM bleibt die Hintergrundbeleuchtung aus und die serielle Diagnose nennt das Problem.

Der lokale Adafruit-PN532-Treiber 1.3.4 prüft vor pinMode, ob IRQ und Reset angeschlossen sind. Den Treiber nicht zusätzlich in lib_deps eintragen. [BSD-Lizenz](include/Adafruit_PN532.LICENSE.txt). Die I²C-Kommunikation läuft weiterhin über Adafruit BusIO.

### Lautsprecher

Einen passenden Lautsprecher am Speaker-Anschluss verwenden. Der Wiedergabeeingang DSDIN liegt beim [ES3C35P](https://www.lcdwiki.com/res/ES3C35P/ESP32-S3%E5%8E%9F%E7%90%86%E5%9B%BE.pdf) an GPIO15 und beim [ES3C40P](https://www.lcdwiki.com/res/ES3C40P/4.0inch_ESP32-S3_Display_Schematic.pdf) an GPIO8. Die Firmware meldet beim Start im seriellen Monitor mit 115200 Baud unter `[Audio]` die Chip-ID 8311 und den verwendeten Ausgang oder den fehlgeschlagenen Schritt. Die Meldung bestätigt nur die Initialisierung. Der ES8311 wird über I²C an Adresse 0x18 oder 0x19 eingerichtet. Der Verstärker wird über GPIO1 aktiviert. In [Config.h](include/Config.h) schaltet ENABLE_SOUNDS alle Signale ein oder aus. Das klassische ESP32-Profil bleibt stumm.

Die [Hörprobe](Signaltoene.wav) enthält die Signale in dieser Reihenfolge. Die tatsächliche Lautstärke hängt vom Lautsprecher ab.

1. Kurzer Klick bei einer Berührung.
2. Zwei steigende Töne bei einem erkannten NFC-Tag. Ein dauerhaft aufliegender Tag löst keinen Dauerton aus.
3. Zwei gleich hohe Töne nach gesetzter Tara.
4. Zwei helle Töne für ein erkanntes Touchpanel.
5. Drei steigende Töne bei erfolgreicher Startprüfung.
6. Drei fallende Töne bei Startwarnungen, AMS-Fehlern, HX711-Zeitüberschreitung oder fehlgeschlagenem NFC-Schreiben am Display.

Die QSPI-Initialisierung in PanelInit.h und die Touchabfrage stammen aus dem zugehörigen AMS-Terminal ESP32-S3. [Boardbelegung](boards/Hosyond.h) und [Audioausgabe](src/Sound.cpp) sind separat abgelegt.

## Hardware und Pinbelegung

Die Referenzhardware ist ein ESP32-32E mit 3,5-Zoll-Display (320 × 480 Pixel, ST7796U), resistivem XPT2046-Touch, HX711, 5-kg-Wägezelle, PN532 und microSD. Die Pinbelegung steht in [boards/E32R35T_E32N35T.h](boards/E32R35T_E32N35T.h), die übrigen Einstellungen in [include/Config.h](include/Config.h).

| Funktion | GPIO | Hinweis |
| --- | --- | --- |
| LCD SCK / MOSI / MISO | 14 / 13 / 12 | SPI mit 40 MHz |
| LCD CS / DC / Reset | 15 / 2 / EN | Reset mit ESP32 gekoppelt |
| Hintergrundbeleuchtung | 27 | Schaltet nach dem ersten vollständigen Bild ein |
| Touch CS / IRQ | 33 / 36 | Direkter XPT2046-Zugriff über den Displaybus |
| microSD CS / SCK / MOSI / MISO | 5 / 18 / 23 / 19 | Separater SPI-Bus |
| HX711 DOUT / SCK | 39 / 21 | GPIO 39 als Eingang |
| PN532 SDA / SCL | 32 / 25 | Modul auf I²C stellen, kein IRQ erforderlich |
| PN532 Reset | 26 | Optional, standardmäßig aktiv |
| RGB-LED Rot / Grün / Blau | 22 / 16 / 17 | Gemeinsame Anode, aktiv LOW |
| Akkuspannung | 34 | Spannungsteiler über `BATTERY_DIVIDER_FACTOR` anpassen |

**PN532-Reset:** GPIO 26 darf nur an den Reset-Eingang `RSTPD_N` angeschlossen werden. Der Ausgang `RSTO` bzw. `RSTOUT_N` bleibt frei. Ohne angeschlossenen Reset-Eingang `ENABLE_PN532_RESET = false` setzen. GPIO 4 dient auf dem Board der Audio-Steuerung. Ältere Hinweise zur Verkabelung über GPIO 35 und 4 sind für 6.6 überholt.

Über `ENABLE_HX711`, `ENABLE_SD_CARD`, `ENABLE_PN532` und `ENABLE_DEBUG` lassen sich Module und Diagnoseausgaben ein- oder ausschalten. Eine beschreibbare SD-Karte ist nur für dauerhafte lokale Rollendaten und den SD-Abgleich nötig. `DISPLAY_ROTATION_DEGREES` unterstützt 0, 90, 180 und 270 Grad. Das Bedienfeld ist für Hochformat ausgelegt.

## Rollen wiegen

1. **Kalibrieren.** Die leere Waage tarieren, ein bekanntes Prüfgewicht auflegen und den HX711-Faktor in den Einstellungen korrigieren. Bei einer stabilen Anzeige ungleich null gilt `neuer Faktor = bisheriger Faktor × Anzeige / Prüfgewicht`. Anschließend Tara und Prüfgewicht erneut kontrollieren.
2. **Rolle auflegen.** Eine bekannte NFC-ID wählt die Rolle aus und weckt das LCD. Eine neue, zuverlässig gelesene ID erhält genau eine graue Rolle mit Hersteller und Material „Unbekannt“. Das Startgewicht beträgt 0 g, bis die erste Wiegung gespeichert wird. Die Angaben lassen sich in der WebUI ergänzen.
3. **Spule auswählen.** Am Touchscreen unter **Spulenart** den Typ und das Leergewicht auswählen. Der lokale Spulenkatalog ist über das Menü oben rechts in der WebUI erreichbar. Bei Kopplung verwaltet Spulenwerk die Typen zentral.
4. **Wiegen.** Das LCD zeigt das Bruttogewicht und das Materialgewicht live. Für das Materialgewicht zieht die Waage das Leergewicht ab und begrenzt das Ergebnis auf mindestens 0 g. **Wiegen** speichert den Wert. Die angezeigte Differenz ist das aktuelle Materialgewicht minus dem zuletzt gespeicherten Wert. Ein Verbrauch von 50 g erscheint als −50 g.
5. **Rolle abnehmen.** Nach drei leeren Lesezyklen löscht die Waage die aktive Auswahl. Ohne aktive Rolle ist **Wiegen** inaktiv.

Unter **Einstellungen → Tools** lassen sich Touch, Gewichtsrundung, Status-LED und Displayzeit einstellen. Nach fünf Minuten ohne Berührung schalten sich Display und Beleuchtung aus. Einstellbar sind 0 bis 1440 Minuten, wobei 0 die Abschaltung deaktiviert. Die erste Berührung weckt nur das Display. Sensoren und Netzwerk bleiben aktiv.

### NFC und Handy-Links

Die Firmware unterstützt Hardware-UIDs, ältere FS1- und FS2-Kennungen und Spulenwerk-Links im NDEF-Format. Die Waage prüft vor dem Schreiben die ID erneut. Ist Seite 4 unlesbar, kann die Hardware-UID angezeigt werden. Eine unbekannte 7-Byte-UID mit unlesbaren Nutzdaten erzeugt keine zusätzliche Rolle. Unvollständige Kennungen werden nicht als neue Rollen gespeichert.

Bei einem beschreibbaren NTAG21x kann Spulenwerk unter **Geräte → Spule und NFC → Handy-Link schreiben** einen Link für Android und iPhone hinterlegen. Dafür eine vom Handy erreichbare Serveradresse verwenden. Der Link ersetzt die bisherigen Tag-Daten. Bis zur Prüfung den Tag am Leser lassen. Die Waage verwendet die ersten 144 Nutzbytes und erhält den Link bei späteren Wiegungen. Das aktuelle Gewicht steht im Bestand.

## Spulenwerk koppeln

Waage und Server müssen im selben privaten IPv4-Broadcastnetz liegen. WLAN-Client-Isolation verhindert die Suche. Dem Server möglichst eine feste IP oder DHCP-Reservierung geben.

1. Auf dem Touchscreen **Kettensymbol → Koppeln** oder in der WebUI **Einstellungen → Filamentverwaltung → Mit Spulenwerk koppeln** wählen. Die Waage startet neu und pausiert die Messungen.
2. In Spulenwerk **Geräte → Filamentwaagen → Pairing starten** wählen. Beide Zeitfenster laufen fünf Minuten. Die Reihenfolge ist frei.
3. Alle vier Blöcke des SHA-256-Fingerabdrucks am LCD mit Spulenwerk vergleichen. Nur bei Übereinstimmung die achtstellige LCD-PIN in Spulenwerk eingeben, den Vorrang für vorhandene IDs wählen und **Waage + AMS koppeln und synchronisieren** bestätigen.
4. Die Waage übernimmt Serveradresse, Geräte-ID und individuellen Schlüssel, startet neu und beginnt den Abgleich. Nach dem Neustart die WebUI neu laden und „Synchronisiert“ abwarten.

| Ziel | Port | Aufgabe |
| --- | --- | --- |
| Spulenwerk | UDP 42100 | Automatische Suche während des Pairings |
| Waage | TCP 443 | Temporärer HTTPS-Dienst für den Schlüsselaustausch |
| Spulenwerk | TCP 8443 | Bestand und Fernsteuerung über TLS 1.2 mit gerätespezifischem Schlüssel |

**Zugriff schützen.** Die normale WebUI der Waage einschließlich OTA verwendet HTTP ohne Anmeldung. Nur im vertrauenswürdigen LAN betreiben, den Zugriff auf Verwaltungsgeräte beschränken und keine Internetfreigabe einrichten. Die Zugangsdaten liegen im internen Speicher des ESP32. Ältere SD-Karten und Sicherungen können noch `/server.json` mit einem Schlüssel im Klartext enthalten. SD-Karte und Sicherungen geschützt aufbewahren.

### Datenabgleich und Fernsteuerung

Beim Erstimport mit SD sichert die Waage die lokale Rollenliste unter `/vor-<Geräte-ID>.json`. Eine bestehende Sicherung bleibt erhalten. Der Abgleich umfasst aktive NFC-Rollen mit bekanntem Nettogewicht, Spulentypen, Leergewichte und eigene Hersteller und Materialien. Fotos und weitere Serverdaten bleiben in Spulenwerk. Der komplette synchronisierte JSON-Bestand darf höchstens **12 KiB** umfassen.

Die Waage prüft etwa alle 30 Sekunden auf Änderungen und überträgt lokale Änderungen zeitnah. Bei SD-Abgleich enthält `/filament.json` den zuletzt gespiegelten Rollenbestand. Spulenwerk kann Livewerte abrufen und unter anderem Tara, NFC-Lesen, Wiegen und Speichern auslösen. Im gekoppelten Betrieb liefert Spulenwerk die Uhrzeit. Lokal nutzt die Waage NTP mit deutscher Sommerzeitregelung.

### Entkoppeln

Unter **Einstellungen → Filamentverwaltung → Von Spulenwerk entkoppeln** bestätigen. Spulenwerk widerruft den Gerätezugang, die Waage entfernt die Zugangsdaten und startet lokal neu. Bei SD-Abgleich bleibt der letzte synchronisierte Stand auf der Karte. Rollen und Buchungen bleiben erhalten. Offene Übertragungen zuerst abschließen.

Ist der Server nicht erreichbar, erscheint nach dem fehlgeschlagenen Versuch **Nur auf der Waage entkoppeln**. In diesem Fall den alten Zugriff zusätzlich in Spulenwerk unter **Geräte** prüfen und gegebenenfalls entziehen.

## Versionskonflikt beheben

**Ohne SD** die offene Änderung aus der WebUI vor dem Neustart manuell sichern. „Lokale Änderung verwerfen und Serverstand laden“ ersetzt den Arbeitsspeicher durch den Serverbestand.

**Mit SD** gelten die folgenden Schritte. HTTP 412 bedeutet, dass die lokale Änderung auf einer älteren Serverrevision beruht. **NFC-Lesen bleibt aktiv.** Bekannte Rollen werden aus dem geladenen Stand angezeigt. Neue IDs werden bei bestehender Kopplung unter `/neu-<Geräte-ID>/` auf der SD-Karte vorgemerkt. Änderungen am gesperrten Bestand und das Schreiben auf Tags bleiben blockiert.

1. Rolle abnehmen und `/inventory.pending` sichern. Die ersten drei Zeilen enthalten Server-IP, Geräte-ID und Basisrevision. Danach folgt der offene Bestand als JSON.
2. Mit Spulenwerk vergleichen und wichtige lokale Änderungen dort nachtragen. Die alte Änderung wird nicht automatisch zusammengeführt.
3. Wenn der Serverbestand stimmt, in der Waagen-WebUI **Offene Änderung sichern und Spulenwerk-Stand laden** bestätigen.
4. Nach erfolgreicher Prüfung und Speicherung archiviert die Waage die offene Datei unter `/konflikt-<Zufallswert>.pending`. Der Dateiname steht bis zum Neustart in der WebUI. Bereits bekannte IDs behalten ihre Serverdaten. Fehlende vorgemerkte Rollen werden ergänzt. Die Vormerkung bleibt bis zur Bestätigung und zum erneuten Abruf erhalten.

Bei einem Fehler bleibt die offene Datei bestehen. Bei HTTP 413 die Bestandsgröße prüfen, bei 422 die Eingaben. Bei SD-Fehlern die Karte vor weiteren Änderungen sichern.

## Diagnose und Tests

Im seriellen Monitor mit **115200 Baud** die Meldungen `[PN532]`, `[NFC]`, `[HX711]` und `[DB]` prüfen. Die WebUI zeigt den Leserstatus und die erkannte Kennung. Der NFC-Zyklus startet nominell jede Sekunde. Nach bestätigtem Abschalten des Funkfelds wartet die Waage 500 ms und mittelt drei frische Messungen mit mindestens 50 ms Abstand. Ohne bestätigtes Abschalten wird keine neue Messreihe freigegeben.

Alle drei PlatformIO-Profile wurden erfolgreich kompiliert. Die WebUI-Einstellungen, Rotation, Neustart und Wischgesten wurden zusätzlich softwareseitig geprüft. Die vollständige Geräteprüfung aller neuen Funktionen steht noch aus.

## Änderungen seit 5.8

| Version | Wichtigste Änderung |
| --- | --- |
| **8.5** | Einstellungs-Tabs, Neustart und animierte Hosyond-Wischübergänge |
| **8.4** | Displayrotation in NVS und Wischgesten zwischen Waage und AMS |
| **8.3** | Displayrotation 0°, 90°, 180°, 270° |
| **8.2** | AMS-Fachkarten und größere Pfeile am klassischen ESP32 |
| **8.1** | Einheitliche Bedienung des klassischen ESP32 |
| **8.0** | HX711 GPIO45/GPIO46 am 3,5-Zoll-Hosyond |
| **7.9** | Kontaktfilter gegen unbeabsichtigtes Zurückspringen |
| **7.8** | Verlässliche AMS-Zuweisung mit Server-Rückprüfung |
| **7.7** | Sensor-/NFC-Aufgabe getrennt von Touch und Anzeige |
| **7.3** | Optionale SD-Karte, interner Waagenzugang, einheitliche Touchflächen und direkter AMS-Einstieg |
| **7.2** | Touch-Pairing und gemeinsamer Zugang für Waage und integriertes AMS-Terminal |
| **7.1** | ES3C40P – IPS-Farbdarstellung korrigiert |
| **7.0** | ES3C40P-Start ohne direkten TFT_eSPI-Hardwarezugriff, PN532 ohne GPIO 255, ADC- und NVS-Initialisierung korrigiert |
| **6.9** | Hosyond ES3C35P und ES3C40P, kapazitiver Touch, SD_MMC und sechs Signaltöne |
| **6.8** | Integriertes AMS-Terminal mit eigener Kopplung, NFC-Zuordnung, Fachfreigabe und Prüfung der Belegung |
| **6.7** | Startbildschirm im AMS-Design mit WLAN-, PN532-, HX711-, SD- und Spulenwerk-Prüfung |
| 6.6 | NFC-Auswahl bei Schreibsperre, automatische Rollenzuordnung, SD-Warteliste und Konfliktlösung in der WebUI |
| 6.5 | NDEF-Handy-Links mit Leseprüfung und Erhalt bestehender Links |
| 6.4 | Zentrale Spulentypen und blätterbare Auswahl am LCD |
| 6.3 | Fernsteuerung, Livewerte und Uhrzeit von Spulenwerk |
| 6.2 | Koppeln und Entkoppeln statt manueller Servereinrichtung |
| 6.1 | Automatische LAN-Erkennung, Pairing, SD-Abgleich und Display-Timer |
| 6.0 | Temporärer HTTPS-Einrichtungsdienst mit PIN und Fingerabdruck |
| 5.9 | Lokaler oder verschlüsselter Serverbetrieb, Revisionsprüfung und größeres OTA-Partitionslayout |


## Release V8.5 – Downloads

Für ein OTA-Update die normale BIN des passenden Boardprofils verwenden (ESP32 Dev, ES3C35P oder ES3C40P). Die jeweilige Factory-BIN ist ausschließlich für die Erstinstallation per USB ab Adresse 0x0 vorgesehen. Der Quellcode-ZIP enthält die zum Kompilieren benötigten Dateien und alle drei PlatformIO-Profile. V6.7 bleibt weiterhin als frühere Version verfügbar. Die folgenden älteren Bilder zeigen den Stand 6.7 als Orientierung.

![Beispielansicht Waage (6.7)](Waage-6.7.png)

![Beispielansicht WebUI (6.7)](WebUI-6.7.png)
