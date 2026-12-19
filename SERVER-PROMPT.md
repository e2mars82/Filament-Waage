# Auftrag für die Serversoftware der Filamentwaage v5.9

Erstelle eine vollständig lauffähige lokale Filamentverwaltung mit deutscher Weboberfläche, SQLite, automatisierten Integrationstests, Installationsanleitung und Sicherungsfunktion. Die Firmware ist vorgegeben. Implementiere das folgende Protokoll exakt.

## Netzwerk und Geräte

- Keine Cloud, Telemetrie, CDN, externen Dienste oder Portfreigaben. Binde den Geräteserver nur an eine konfigurierbare private IPv4-Adresse auf TCP 8443. Beschränke Zugriffe per Firewall auf das eigene LAN.
- HTTP/1.1 über TLS 1.2 mit gegenseitiger PSK-Authentifizierung. Verwende ausschließlich PSK-AES128-GCM-SHA256 (TLS_PSK_WITH_AES_128_GCM_SHA256). Kein Klartext, kein Bearer-Token, keine Redirects. Nutze eine etablierte TLS-Bibliothek, beispielsweise Node.js https.createServer mit pskCallback, minVersion und maxVersion TLSv1.2. Prüfe beim Start die Cipher-Verfügbarkeit. psK-Identität ist die Geräte-ID, der TLS-Schlüssel sind die 32 aus Hex dekodierten Bytes. Unbekannte oder gesperrte Geräte beim Handshake ablehnen. Bei Node die Identität am Socket an die Anfrage binden.
- Richte separat ein passwortgeschütztes HTTPS-Adminportal mit lokal vertrauenswürdigem Zertifikat, sicheren Sitzungen und CSRF-Schutz ein. Geräte anlegen, sperren, Schlüssel erneuern. Erzeuge pro Gerät mit dem Betriebssystem-Zufallsgenerator einen eigenen 256-Bit-Schlüssel. Schlüssel nur einmal zum Download anbieten, verschlüsselt auf dem Server ablegen, Master-Schlüssel außerhalb von Datenbank und Backups schützen. Keine Schlüssel in URLs, Logs oder Fehlermeldungen.
- Gib als Download server.json (UTF-8 ohne BOM, maximal 1024 Bytes) mit den Feldern {"mode":"server","ip":"192.168.178.20","device":"waage-01","psk":"<64 Hexzeichen>"} aus. Verwende die echte private LAN-IP und einen echten Zufallsschlüssel. Geräte-ID und Revisionswert entsprechen jeweils [A-Za-z0-9_-]{1,32}. Der Administrator ordnet jeder Waage einen Bestand zu. Geräte dürfen nur auf ihren eigenen zugeordneten Bestand zugreifen.

## Geräte-API

Einziger Gerätepfad ist /v1/inventory. Alle Nutzdaten sind JSON in UTF-8. Antworte immer mit Content-Length in Bytes, ohne Kompression oder Chunked Encoding. Verwende Connection: close. Keine HTML-Fehlerseiten. Pro Bestand maximal 12288 Bytes kompaktes JSON, auch nach Änderungen im Portal.

- GET ohne Bedingung liefert 200 mit vollständigem Bestand und starkem ETag wie "42" inklusive Anführungszeichen. GET mit If-None-Match: "42" liefert bei gleichem Stand 304 ohne Inhalt, sonst den aktuellen Bestand mit 200. Nur wenn noch nie ein Bestand initialisiert wurde, antworte mit 204. Das veranlasst die Waage, ihre lokalen Daten einmalig hochzuladen. Ein absichtlich leerer Bestand erhält 200 und ein leeres Rollenarray.
- PUT enthält den vollständigen neuen Bestand. Erstimport mit If-None-Match: * nur bei uninitialisiertem Bestand zulassen. Änderungen mit If-Match: "42" müssen zur aktuellen Revision passen. Fehlende Vorbedingung ergibt 428. Vergleiche und speichere atomar in einer SQLite-Transaktion. Abwesende Rollen gelten als gelöscht. Nach dauerhaftem Commit mit 200, Content-Length: 0 und neuem starkem ETag antworten. Kein 201 oder 204 für PUT.
- Wiederholte PUTs nach verlorenen Antworten erkennen. Speichere pro Bestand die letzte Geräte-ID, Vorbedingung, exakten Request-Bytes und Ergebnisrevision dauerhaft mit. Ist die aktuelle Revision noch die Ergebnisrevision und die Anfrage identisch, erneut 200 mit demselben ETag liefern, ohne ein weiteres Ereignis zu erzeugen. Das gilt auch beim Erstimport. Andernfalls veraltete Vorbedingungen mit 412 ablehnen. Auch Änderungen im Adminportal erhöhen die Revision.
- Bei ungültigen Daten 400 oder 422, Übergröße 413, temporär 503. Die Waage hält genau einen offenen Schreibvorgang auf SD und wiederholt ihn. Bei 412 sperrt sie Änderungen. Implementiere im Portal eine Konfliktansicht mit Import von inventory.pending (erste drei Zeilen IP, Geräte-ID, bisherige Revision oder Leerzeile, danach JSON). Zeige Unterschiede, ermögliche bewusste Zusammenführung und sichere vorab beide Stände. Weise nach Klärung auf Sicherung und Entfernen der ausstehenden Datei bei ausgeschalteter Waage sowie Neustart hin.
- Die Waage prüft bei unverändertem Bestand etwa alle 30 Sekunden auf Aktualisierungen. Keine eingehenden Verbindungen vom Server zur Waage nötig.

## Datenformat

```json
{"schema":1,"rolls":[{"id":"UID-04abcd","material":"PLA+","maker":"eSun","color":"#ff8800","weight":720.5,"previous":780,"spoolWeight":210,"spoolType":"Karton"}],"spools":[{"name":"Karton","weight":210}],"makers":["eSun"],"materials":["PLA+"]}
```

Alle Felder sind Pflicht. IDs sind eindeutige unveränderliche Zeichenketten. Gewichtswerte sind endliche Zahlen in Gramm. weight und previous sind aktuelles und vorheriges Nettogewicht, spoolWeight ist das Leergewicht. Spulenarten haben einen eindeutigen Namen und nichtnegatives Leergewicht. Mindestens eine Spulenart muss bestehen. makers und materials enthalten eigene Auswahlwerte, die Firmware hat zusätzlich Vorgabewerte. Erhalte Umlaute und Sonderzeichen. Validiere Farben als #RRGGBB. Verhindere HTML-Injektionen, insbesondere in Namen und IDs, und lehne Steuerzeichen ab. Unbekannte Materialien und Hersteller sind zulässig.

## Verwaltung und Protokollierung

Ermögliche Suchen, Bearbeiten und Löschen von Rollen, Spulenarten, Herstellern und Materialien. Zeige Farbe, Netto- und Leergewicht und Differenz aktuell minus vorher an. Protokolliere ausschließlich lokal für jeden erfolgreichen Commit UTC-Zeit, Gerät oder Benutzer, Revision und Änderungen mit Vorher-/Nachherwerten. Es werden Bestandsänderungen übertragen, keine Rohmessungen. Die Firmware meldet keinen separaten Ereignistyp für Wiegen. Protokolliere daher keine erfundenen Messereignisse. Sichere Datenbank und Historie und dokumentiere die Wiederherstellung.

Teste echte TLS-PSK-Handshakes mit korrektem, falschem und gesperrtem Schlüssel, Erstimport, GET/304, Änderungen im Portal, Konflikte, Löschen, Neustarts, Verbindungsabbruch nach Commit, Wiederholung, Größenlimit und UTF-8. Liefere vollständigen Quellcode, lokale Startanleitung, Firewall-Beispiel und einen Testclient.
