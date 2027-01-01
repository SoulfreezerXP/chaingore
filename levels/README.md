# ChainGore-Level 1.2

Der Web-Build bindet alle `levels/<ordner>/level.json` ein. Nach einer Änderung oder einem neuen Level ist ein neuer Build nötig. Der Ordnername darf Buchstaben von A bis Z, Ziffern, Bindestriche und Unterstriche enthalten. Im Menü stehen `name` und `type` aus der Datei. Beide sind frei wählbare Anzeigetexte.

Im Hauptmenü steht zurzeit nur [Demo](demo/level.json). Klicke auf **SPIEL STARTEN**. Wenn mehrere Level vorhanden sind, erscheinen unter **STEUERUNG** Pfeile neben dem Levelnamen. Klicke dann zuerst auf den linken oder rechten Pfeil, bis der gewünschte Name zu sehen ist, und anschließend auf **SPIEL STARTEN**. Am Controller wechselt das Steuerkreuz oben und unten die Auswahl. Version 1.1 bleibt mit Ordnername und bisheriger Tonmischung spielbar.

Die [Paketlisten](../assets/packages/) zeigen den importierten Bestand nach Themen. Zum Beispiel enthält [furniture](../assets/packages/furniture.json) den Stuhl `/models/club-chair` und unter `dependencies` sein Material. Im Level steht der Modellname `club-chair`. Das Spiel lädt keine Pakete und braucht keine Paketnamen im Level.

## Einmal beschreiben, mehrfach platzieren

`objects` enthält benannte Spielobjekte. `placements` ordnet jedem Namen eine Liste von Positionen zu. Erst jede Platzierung erzeugt ein eigenes Spielobjekt. Der folgende Ausschnitt zeigt zwei Stühle mit unterschiedlichen Lebenspunkten.

```json
{
  "version": "1.2",
  "name": "Wachstube",
  "type": "Dungeon",
  "objects": {
    "kitchen-chair": { "type": "prop", "model": "club-chair", "destructible": true, "health": 20 }
  },
  "placements": {
    "kitchen-chair": [
      { "position": [1, 0, 3] },
      { "position": [3, 0, 3], "rotation": [0, 90, 0], "health": 120 }
    ]
  }
}
```

Ein spielbares Level braucht genau einen platzierten `player`. Positionen und Größen stehen in Metern als `[x,y,z]`, Drehungen in Grad. Y zeigt nach oben. `map.center` ist der Mittelpunkt der Karte in X und Z, `map.width` ihre Breite.

## Musik und Geräusche

`assets` führt die benötigten Dateien als `/sounds/<name>` auf. In `audio.music` und `audio.sawIdle` steht jeweils der Name ohne Pfad und Dateiendung. `audio.sounds` legt gemeinsame Geräusche fest. Ein Name spielt einen Clip, eine Liste spielt alle Clips gleichzeitig.

Unter `objects` kann eine Figur mit `sounds` einzelne Aktionen ersetzen. Bei `hit` zählt die getroffene Figur. So spielt die Demo beim Spieler nur `gore-contact`, beim Gegner alle vier Clips aus `audio.sounds.hit`. Fehlt eine Aktion auch dort, bleibt sie stumm.

| Zuordnung | Aktionen |
|---|---|
| Spieler | `hit`, `block`, `swing`, `impact`, `pickUp`, `recover` |
| Gegner und Boss | `hit`, `kill`, zusätzlich beim Boss `groundImpact` |
| Nur im Level | `ravens`, `wood`, `metal`, `glass`, `crash`, `inventoryOpen`, `inventoryClose`, `defeat` |

## Was der Builder baut

- **Gegenstände** nutzen `prop`. Ohne `material` gilt die im Modell hinterlegte Oberfläche. Für eine einzelne abweichende Variante kann ein zweiter Eintrag in `objects` dasselbe Modell mit einem anderen `material` verwenden. Jede Platzierung darf `solid`, `mass`, `destructible` und `health` überschreiben. Bäume mit Fallverhalten haben den Typ `tree`.
- **Boden** entsteht bei `floor` aus `size` und `materials.surface`. Bei `terrain` definiert `tiles` die Kacheln mit Material und optionaler Y-Drehung in 90°-Schritten. `rows` setzt ihre Namen ins Raster, spaltenweise nach +X und zeilenweise nach +Z. `tileSize` gibt die Kantenlänge an. Der Builder erzeugt die flachen Modelle und eine durchgehende Kollisionsfläche. Die Position bezeichnet die Mitte der Oberseite.
- **Häuser** besitzen `size`, Materialien und ein Dach. `walls` konfiguriert die Seiten, `front` zeigt nach +Z. In `openings` gibt `at` den Abstand von der Wandmitte an. Türen unterstützen `width` und `height`, Fenster die Brüstungshöhe `sill`. Lokale `placements` für Innenwände (`wall`), Gegenstände und Lichter drehen sich beim Aufbau mit dem Haus.
- **Figuren** verwenden `models.body`. `npc` unterstützt `shambler`. Der einzige optionale `boss` mit Variante `butcher` trägt `models.weapon` von Anfang an. Die optionale Säge liegt als `weapon` mit Variante `saw` im Level. Beim Aufheben hängt der Spieler sie an `ToolGrip`.
- **Lichter** haben den Typ `light`. Punkt- und Spotlichter sowie Gegenstände können über `children` einer Platzierung folgen. In der Demo folgt `player-lamp` dem Spieler `survivor`.

## Wo die Daten bleiben

`LevelDefinition` enthält nur Daten. Der `LevelBuilder` lädt die benötigten Assets aus `assets/` und fügt die Entitäten dem Level hinzu. Die optionale Liste `assets` dokumentiert den Bedarf. Downloads und das Speichern der laufenden Welt sind noch offen.

`GameLevel::objectIds(name)` liefert die Laufzeit-IDs der Platzierungen. `objectName(id)` findet den gemeinsamen Namen. Bei Häusern steht die Dachentität für die Platzierung. Automatisch erzeugte Bauteile erhalten keinen eigenen Eintrag.

Die Demo nutzt für Hofgebäude und Umgebung noch den C++-Baustein `district` mit Variante `farmland`. Seine Vegetation und Zäune folgen dem ursprünglichen Straßenraster, auch wenn man die Bodenkacheln ändert.
