# Filament-Rollenwaage für ESP32 · Firmware 6.7

Die Waage erkennt Filamentrollen per NFC und zeigt Gesamtgewicht, Materialgewicht und die Änderung seit der letzten Wiegung an. Sie arbeitet lokal mit einer microSD-Karte oder synchronisiert die Rollen mit **Spulenwerk** im eigenen Netzwerk. Touchscreen und WebUI bleiben auch ohne Server nutzbar.

**Neu in 6.7** ist die Startprüfung im Design des AMS-Terminals. Die Beleuchtung schaltet erst nach dem Zeichnen des ersten Bildes ein. Die Plattform für die automatische Tara beim Einschalten leer lassen.

[Installation und Update](#installation-und-update) · [Hardware](#hardware-und-pinbelegung) · [Bedienung](#rollen-wiegen) · [Pairing](#spulenwerk-koppeln) · [Versionskonflikt](#versionskonflikt-beheben) · [Änderungen](#änderungen-seit-58)

## Startprüfung

![Beispiel für einen erfolgreichen Start mit Spulenwerk](Startup-6.7.png)

*Beispielansicht; die IP-Adresse wurde für die Dokumentation anonymisiert.*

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

Beim ersten Start mit dem WLAN **FilamentScale-…** verbinden. Verwende das werkseitige Einrichtungskennwort. Unter [192.168.4.1](http://192.168.4.1) das eigene WLAN auswählen und das Passwort eingeben. Nach dem Verbinden steht die lokale IP unten rechts auf dem LCD. In der WebUI lassen sich WLAN, DHCP und statische IP ändern.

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

Über `ENABLE_HX711`, `ENABLE_SD_CARD`, `ENABLE_PN532` und `ENABLE_DEBUG` lassen sich Module und Diagnoseausgaben ein- oder ausschalten. Dauerhafte lokale Rollendaten und das Pairing benötigen eine beschreibbare SD-Karte. `DISPLAY_ROTATION_DEGREES` unterstützt 0, 90, 180 und 270 Grad. Das Bedienfeld ist für Hochformat ausgelegt.

## Rollen wiegen

![Waagenansicht mit einer Beispielrolle](Waage-6.7.png)

*Quellcodebasierte Darstellung mit fiktiven Beispielwerten; keine Aufnahme der physischen Hardware.*

1. **Kalibrieren.** Die leere Waage tarieren, ein bekanntes Prüfgewicht auflegen und den HX711-Faktor in den Einstellungen korrigieren. Bei einer stabilen Anzeige ungleich null gilt `neuer Faktor = bisheriger Faktor × Anzeige / Prüfgewicht`. Anschließend Tara und Prüfgewicht erneut kontrollieren.
2. **Rolle auflegen.** Eine bekannte NFC-ID wählt die Rolle aus und weckt das LCD. Eine neue, zuverlässig gelesene ID erhält genau eine graue Rolle mit Hersteller und Material „Unbekannt“. Das Startgewicht beträgt 0 g, bis die erste Wiegung gespeichert wird. Die Angaben lassen sich in der WebUI ergänzen.
3. **Spule auswählen.** Am Touchscreen unter **Spule** den Typ und das Leergewicht auswählen. Der lokale Spulenkatalog ist über das Menü oben rechts in der WebUI erreichbar. Bei Kopplung verwaltet Spulenwerk die Typen zentral.
4. **Wiegen.** Das LCD zeigt das Bruttogewicht und das Materialgewicht live. Für das Materialgewicht zieht die Waage das Leergewicht ab und begrenzt das Ergebnis auf mindestens 0 g. **Wiegen** speichert den Wert. Die angezeigte Differenz ist das aktuelle Materialgewicht minus dem zuletzt gespeicherten Wert. Ein Verbrauch von 50 g erscheint als −50 g.
5. **Rolle abnehmen.** Nach drei leeren Lesezyklen löscht die Waage die aktive Auswahl. Ohne aktive Rolle ist **Wiegen** inaktiv.

Unter **Einstellungen → Tools** lassen sich Touch, Gewichtsrundung, Status-LED und Displayzeit einstellen. Nach fünf Minuten ohne Berührung schalten sich Display und Beleuchtung aus. Einstellbar sind 0 bis 1440 Minuten, wobei 0 die Abschaltung deaktiviert. Die erste Berührung weckt nur das Display. Sensoren und Netzwerk bleiben aktiv.

### NFC und Handy-Links

Die Firmware unterstützt Hardware-UIDs, ältere FS1- und FS2-Kennungen und Spulenwerk-Links im NDEF-Format. Die Waage prüft vor dem Schreiben die ID erneut. Ist Seite 4 unlesbar, kann die Hardware-UID angezeigt werden. Eine unbekannte 7-Byte-UID mit unlesbaren Nutzdaten erzeugt keine zusätzliche Rolle. Unvollständige Kennungen werden nicht als neue Rollen gespeichert.

Bei einem beschreibbaren NTAG21x kann Spulenwerk unter **Geräte → Spule und NFC → Handy-Link schreiben** einen Link für Android und iPhone hinterlegen. Dafür eine vom Handy erreichbare Serveradresse verwenden. Der Link ersetzt die bisherigen Tag-Daten. Bis zur Prüfung den Tag am Leser lassen. Die Waage verwendet die ersten 144 Nutzbytes und erhält den Link bei späteren Wiegungen. Das aktuelle Gewicht steht im Bestand.

## Weboberfläche

![WebUI der Filamentwaage mit Beispieldaten](WebUI-6.7.png)

*Originale HTML/CSS/JavaScript-Oberfläche der Firmware, lokal mit fiktiven API-Daten gerendert.*

## Spulenwerk koppeln

Waage und Server müssen im selben privaten IPv4-Broadcastnetz liegen. WLAN-Client-Isolation verhindert die Suche. Dem Server möglichst eine feste IP oder DHCP-Reservierung geben.

1. An der Waage **Einstellungen → Filamentverwaltung → Mit Spulenwerk koppeln** wählen. Die Waage startet neu und pausiert die Messungen.
2. In Spulenwerk **Geräte → Pairing starten** wählen. Beide Zeitfenster laufen fünf Minuten. Die Reihenfolge ist frei.
3. Alle vier Blöcke des SHA-256-Fingerabdrucks am LCD mit Spulenwerk vergleichen. Nur bei Übereinstimmung die achtstellige LCD-PIN in Spulenwerk eingeben, den Vorrang für vorhandene IDs wählen und **Koppeln und synchronisieren** bestätigen.
4. Die Waage übernimmt Serveradresse, Geräte-ID und individuellen Schlüssel, startet neu und beginnt den Abgleich. Nach dem Neustart die WebUI neu laden und „Synchronisiert“ abwarten.

| Ziel | Port | Aufgabe |
| --- | --- | --- |
| Spulenwerk | UDP 42100 | Automatische Suche während des Pairings |
| Waage | TCP 443 | Temporärer HTTPS-Dienst für den Schlüsselaustausch |
| Spulenwerk | TCP 8443 | Bestand und Fernsteuerung über TLS 1.2 mit gerätespezifischem Schlüssel |

**Zugriff schützen.** Die normale WebUI der Waage einschließlich OTA verwendet HTTP ohne Anmeldung. Nur im vertrauenswürdigen LAN betreiben, den Zugriff auf Verwaltungsgeräte beschränken und keine Internetfreigabe einrichten. Die SD-Karte enthält den Schlüssel in `/server.json` im Klartext. SD-Karte und Sicherungen geschützt aufbewahren.

### Datenabgleich und Fernsteuerung

Beim Erstimport sichert die Waage die lokale Rollenliste unter `/vor-pairing.json`. Eine bestehende Sicherung bleibt erhalten. Der Abgleich umfasst aktive NFC-Rollen mit bekanntem Nettogewicht, Spulentypen, Leergewichte und eigene Hersteller und Materialien. Fotos und weitere Serverdaten bleiben in Spulenwerk. Der komplette synchronisierte JSON-Bestand darf höchstens **12 KiB** umfassen.

Die Waage prüft etwa alle 30 Sekunden auf Änderungen und überträgt lokale Änderungen zeitnah. `/filament.json` enthält den zuletzt gespiegelten Rollenbestand. Spulenwerk kann Livewerte abrufen und unter anderem Tara, NFC-Lesen, Wiegen und Speichern auslösen. Im gekoppelten Betrieb liefert Spulenwerk die Uhrzeit. Lokal nutzt die Waage NTP mit deutscher Sommerzeitregelung.

### Entkoppeln

Unter **Einstellungen → Filamentverwaltung → Von Spulenwerk entkoppeln** bestätigen. Spulenwerk widerruft den Gerätezugang, die Waage entfernt die Zugangsdaten und startet mit dem letzten synchronisierten SD-Bestand lokal neu. Rollen und Buchungen bleiben erhalten. Offene Übertragungen zuerst abschließen.

Ist der Server nicht erreichbar, erscheint nach dem fehlgeschlagenen Versuch **Nur auf der Waage entkoppeln**. In diesem Fall den alten Zugriff zusätzlich in Spulenwerk unter **Geräte** prüfen und gegebenenfalls entziehen.

## Versionskonflikt beheben

HTTP 412 bedeutet, dass die lokale Änderung auf einer älteren Serverrevision beruht. **NFC-Lesen bleibt aktiv.** Bekannte Rollen werden aus dem geladenen Stand angezeigt. Neue IDs werden bei bestehender Kopplung unter `/neu-<Geräte-ID>/` auf der SD-Karte vorgemerkt. Änderungen am gesperrten Bestand und das Schreiben auf Tags bleiben blockiert.

1. Rolle abnehmen und `/inventory.pending` sichern. Die ersten drei Zeilen enthalten Server-IP, Geräte-ID und Basisrevision. Danach folgt der offene Bestand als JSON.
2. Mit Spulenwerk vergleichen und wichtige lokale Änderungen dort nachtragen. Die alte Änderung wird nicht automatisch zusammengeführt.
3. Wenn der Serverbestand stimmt, in der Waagen-WebUI **Offene Änderung sichern und Spulenwerk-Stand laden** bestätigen.
4. Nach erfolgreicher Prüfung und Speicherung archiviert die Waage die offene Datei unter `/konflikt-<Zufallswert>.pending`. Der Dateiname steht bis zum Neustart in der WebUI. Bereits bekannte IDs behalten ihre Serverdaten. Fehlende vorgemerkte Rollen werden ergänzt. Die Vormerkung bleibt bis zur Bestätigung und zum erneuten Abruf erhalten.

Bei einem Fehler bleibt die offene Datei bestehen. Bei HTTP 413 die Bestandsgröße prüfen, bei 422 die Eingaben. Bei SD-Fehlern die Karte vor weiteren Änderungen sichern.

## Diagnose und Tests

Im seriellen Monitor mit **115200 Baud** die Meldungen `[PN532]`, `[NFC]`, `[HX711]` und `[DB]` prüfen. Die WebUI zeigt den Leserstatus und die erkannte Kennung. Der NFC-Zyklus startet nominell jede Sekunde. Nach bestätigtem Abschalten des Funkfelds wartet die Waage 500 ms und mittelt drei frische Messungen mit mindestens 50 ms Abstand. Ohne bestätigtes Abschalten wird keine neue Messreihe freigegeben.

Die folgenden Tests laufen auf einem Entwicklungsrechner mit C++14-Compiler und Node.js 24. Der TLS-Test verwendet die lokale Loopback-Adresse und das historische JSON-Beispiel aus [SERVER-PROMPT.md](SERVER-PROMPT.md). Für die aktuelle Einrichtung gilt die Pairing-Anleitung oben.

```sh
g++ -std=c++14 tests/startup.cpp -o startup
./startup
g++ -std=c++14 tests/tag_reader.cpp -o tag_reader
./tag_reader
g++ -std=c++14 tests/phone_tag.cpp -o phone_tag
./phone_tag
node tests/settings.mjs
node tests/protocol.mjs
```

## Änderungen seit 5.8

| Version | Wichtigste Änderung |
| --- | --- |
| **6.7** | Startbildschirm im AMS-Design mit WLAN-, PN532-, HX711-, SD- und Spulenwerk-Prüfung |
| 6.6 | NFC-Auswahl bei Schreibsperre, automatische Rollenzuordnung, SD-Warteliste und Konfliktlösung in der WebUI |
| 6.5 | NDEF-Handy-Links mit Leseprüfung und Erhalt bestehender Links |
| 6.4 | Zentrale Spulentypen und blätterbare Auswahl am LCD |
| 6.3 | Fernsteuerung, Livewerte und Uhrzeit von Spulenwerk |
| 6.2 | Koppeln und Entkoppeln statt manueller Servereinrichtung |
| 6.1 | Automatische LAN-Erkennung, Pairing, SD-Abgleich und Display-Timer |
| 6.0 | Temporärer HTTPS-Einrichtungsdienst mit PIN und Fingerabdruck |
| 5.9 | Lokaler oder verschlüsselter Serverbetrieb, Revisionsprüfung und größeres OTA-Partitionslayout |
