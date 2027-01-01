# ChainGore · Masterplan 0.8

Ziel ist ein spielbares ChainGore, dessen Level sich aus wiederverwendbaren Bausteinen zusammensetzen lassen.

## 1. Entitäten verbinden und wieder lösen

- Das Level besitzt jede Entität. Licht, Spieler, Boss, Säge und Beil behalten eigene IDs und Zustände. Ein Kind folgt seinem Parent direkt oder an einem benannten Knochen. Es erbt Sichtbarkeit und Deckkraft. Beim Lösen bleibt seine Weltpose erhalten.
- Der lokale Drehpunkt liegt standardmäßig im Mittelpunkt. Die Waffe dreht sich am Griff. Bewegung des Trägers, Knochenpose, relative Drehung und eigene Modellanimation wirken zusammen. Auch zwischen den Tickgrenzen muss der Bogen der Schneide Kollisionen auslösen.
- Nur der Kollisionshandler fasst die Shapes vorübergehend zusammen. Jedes Shape behält die echte Entitäts-ID und seine lokale Shape-ID. Solide Kontakte korrigieren den Verbund einmal. Kein Eigenkontakt. Die bisherigen getragenen Waffen bleiben nicht solide.
- Jede Entität erhält eigene Nachrichten. Im selben Tick darf der Parent die Kontakte seiner Kinder lesen. Der Angriffskontext nennt den Angreifer. Ein geblockter Axthieb darf einen separaten Fußtreffer nicht verbrauchen. Derselbe Angriff kostet nur einmal Ausdauer oder Leben.
- Im Game Layer können Spieler und Boss dieselbe Waffe aufnehmen, fallen lassen und tauschen. Die Engine liefert Befestigung, Drehpunkt, Schwerkraft und Kollision. Die Spiellogik bestimmt Ausrüstung und Angriff. Die aktuellen Kampfzeiten bleiben erhalten.
- Spielerlicht und Waffen umstellen. Alte Modellanhänge, leere GroupEntity und die Shape-Setter auf Entity entfernen. Die Geometrie und der schreibbare Tickzustand übernehmen die Setter.
- Abnahme mit Regressionstests und Demolevel. Griff, eigene Animation, F8, Treffer während der Drehung, Block, Rückstoß, Belohnung, Zerstörung, Waffenwechsel und Laufzeit prüfen.

## 2. Level aus lokalen Daten aufbauen

Demo laden, entladen und neu laden. Ein zweites Level ergänzen. ChainGore liest anschließend Level-JSON für Typen, Varianten, Platzierung, Maße, Materialien und getrennte Körper- und Waffenmodelle. C++ konstruiert Häuser und Figuren und bestimmt Knochen, Verhalten und indirekte Asset-Abhängigkeiten. Die echte Demo bleibt der Vergleich.

Die vorhandenen Load- und Create-Methoden, geteilten Ressourcen und Renderer-Benachrichtigungen bleiben bestehen. Zunächst genügt der lokale Asset-Baum. Später liefert der globale Bestand fehlende Dateien vor dem Laden. GPU-Vorbereitung und Vorabladen erst bei Bedarf.

## 3. Spielgefühl und Performance

Sporadische R3-Aussetzer vom Eingang bis zur Markierung untersuchen. Zielwahl, Sichtfeld und Wechsel prüfen. Ohne Ziel soll die Kamera ruhig bleiben. Bewegung, Rolle, Zerstörung, Effekte und Ton mit dem alten Develop vergleichen. Spieler und Axtboss bei Bedarf feinabstimmen. Zusätzlicher Waffenschwung bleibt optional.

Für jedes Paket Simulationszeit und Darstellung unter vergleichbaren Bedingungen prüfen, Spielstand zum Testen bereitstellen und Änderungen vor Commit und Push gemeinsam prüfen.
