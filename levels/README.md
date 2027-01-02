# ChainGore-Level 1.5

The web build includes each `level.json` under `levels/`, including nested dungeons. Rebuild after adding or editing a level. Use the same English paths under `artwork/game-design/levels/` and `artwork/art-design/levels/` in the Asset Pool. Each folder name may contain ASCII letters, digits, hyphens and underscores.

The area file [the-farm/level.json](the-farm/level.json) describes the surface. The reserved folder `the-farm/butcher-cellar/` will appear in the menu once it contains its own playable `level.json`. The menu displays `name` and `type`. The HUD fades in the same `name` after loading and fades it out while you play.

The main menu selects **Die Farm** by default. Click **SPIEL STARTEN** to enter it. To play the original [Demo](demo/level.json), click an arrow beside the level name under **STEUERUNG** until **Demo** appears, then click **SPIEL STARTEN**. On a controller, use the D-pad up or down to change levels.

The loader also supports 1.1, 1.2 and 1.4. An earlier dungeon prototype used 1.3 with different fields.

## Welche Dateien braucht das Level?

- `version` benennt das JSON-Format. `poolVersion` hält fest, mit welchem Asset-Bestand das Level erstellt wurde. Übernimm den Wert aus [pool.json](../assets/pool.json).
- `assets` sammelt die direkten Bezüge aus der Levelbeschreibung, etwa das Spielermodell sowie die Musik aus `audio`.
- `dynamicAssets` sammelt die zusätzlichen Dateien, die der Spielcode beim Aufbau oder später im Spiel direkt anfordert. Ein Beispiel ist `/materials/iron` für Metallsplitter. Lege jeden direkten Bezug nur einmal in einer der beiden Listen ab.

Im Kopf stehen Asset-Namen mit Kategorie wie `/models/packing-case.uv-1m`, `/materials/rail`, `/textures/smoke` und `/sounds/ravens`. Die Namen enthalten keine Dateiendung. In einem Objekt ergibt sich die Kategorie bereits aus dem Feld, etwa `"material": "rail"`.

Ein in C++ erzeugtes Modell benötigt keinen Eintrag für seine Geometrie. Lädt der Code dafür ein Material von der Platte, gehört dieses in die Liste. Farbtextur, Normal Map und Masken ergeben sich aus dem Material. Lädt ein Effekt selbst eine Textur, gehört diese direkt in die Liste. Menü und HUD gehören zum Spiel und werden unabhängig vom Level aufgebaut.

Die [Paketlisten](../assets/packages/) enthalten unter `assets` die Auswahl und unter `dependencies` deren Abhängigkeiten. Dort lässt sich für beide Levellisten nachschlagen, welche Pakete ein Asset anbieten. Für Texturen und Sounds steht im Katalog zusätzlich die Dateiendung. Mehrere Pakete können dieselbe Datei enthalten. Im Level gibt es kein Feld für Paketnamen.

Die Listen dokumentieren den Bedarf. Der Loader liest sie ein. Es gibt keine automatische Nachladung, Versionssperre oder Kontrolle von C++-Zugriffen zur Laufzeit.

## Einmal beschreiben, mehrfach platzieren

`objects` enthält benannte Spielobjekte. `placements` ordnet jedem Namen eine Liste von Positionen zu. Erst jede Platzierung erzeugt ein eigenes Spielobjekt. Der folgende Ausschnitt zeigt zwei Stühle mit unterschiedlichen Lebenspunkten.

```json
{
  "version": "1.5",
  "poolVersion": "2.0",
  "name": "Wachstube",
  "type": "Dungeon",
  "assets": ["/models/club-chair"],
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

In `audio.music` und `audio.sawIdle` steht jeweils der Name ohne Pfad und Dateiendung. `audio.sounds` legt gemeinsame Geräusche fest. Ein Name spielt einen Clip, eine Liste spielt alle Clips gleichzeitig.

Unter `objects` kann eine Figur mit `sounds` einzelne Aktionen ersetzen. Bei `hit` zählt die getroffene Figur. So spielt die Demo beim Spieler nur `gore-contact`, beim Gegner alle vier Clips aus `audio.sounds.hit`. Fehlt eine Aktion auch dort, bleibt sie stumm.

| Zuordnung | Aktionen |
|---|---|
| Spieler | `hit`, `block`, `swing`, `impact`, `pickUp`, `recover` |
| Gegner und Boss | `hit`, `kill`, zusätzlich beim Boss `groundImpact` |
| Nur im Level | `ravens`, `wood`, `metal`, `glass`, `crash`, `inventoryOpen`, `inventoryClose`, `defeat` |

## Was der Builder baut

- **Gegenstände** nutzen `prop`. Ohne `material` gilt die im Modell hinterlegte Oberfläche. Für eine einzelne abweichende Variante kann ein zweiter Eintrag in `objects` dasselbe Modell mit einem anderen `material` verwenden. Jede Platzierung darf `solid`, `mass`, `destructible` und `health` überschreiben. Bäume mit Fallverhalten haben den Typ `tree`.
- **Boden** entsteht bei `floor` aus `size` und `materials.surface`. Bei `terrain` definiert `tiles` die Kacheln mit Material und optionaler Y-Drehung in 90°-Schritten. `rows` setzt ihre Namen ins Raster, spaltenweise nach +X und zeilenweise nach +Z. `tileSize` gibt die Kantenlänge an. Der Builder erzeugt die flachen Modelle und eine durchgehende Kollisionsfläche. Die Position bezeichnet die Mitte der Oberseite.
- **Häuser** mit `type: "house"` können eine vorhandene Bauform über `variant` wählen. In der Demo stehen `farmhouse`, `barn`, `cabin` und `station` für Wohnhaus, Scheune, Hütte und Tankstelle. Die Bauform liefert Fassade, Dach und feste Anbauten. Ohne lokale `placements` bleibt das Haus unmöbliert.
- **Frei bemessene Häuser** verwenden anstelle von `variant` die Felder `size`, `materials` und optional `rise` und `walls`. Die Vorderseite `front` zeigt nach +Z. In `openings` gibt `at` den Abstand von der Wandmitte an. Türen unterstützen `width` und `height`, Fenster die Brüstungshöhe `sill`.
- **Feuerstellen** verwenden `type: "fire"`. Die Demo kombiniert `variant: "campfire"` mit dem Modell `campfire` und `variant: "barrel"` mit `drum`. Die Variante steuert die Höhe der Flamme und die Glut im Fass. Licht und Partikel folgen der Lebensdauer der Feuerstelle.
- **Tiere** verwenden `type: "animal"`. Bei `variant: "raven"` ist `position` der Sitzplatz und die Y-Drehung die Blickrichtung. Bei `variant: "bat"` ist `position` die Mitte der Flugbahn und die Y-Drehung die Startphase. Das Modell braucht die passenden Animationen.
- **Figuren** verwenden `models.body`. Die optionale Säge liegt als `weapon` mit Variante `saw` im Level. Beim Aufheben hängt der Spieler sie an `ToolGrip`.
- **Gegner** haben den Typ `enemy`. `role` kennzeichnet die Rolle im Kampf, `variant` wählt die konkrete C++-Implementierung. Die beiden unterstützten Kombinationen stehen unten. Mehrere Bosse kämpfen unabhängig. Die gemeinsame Leiste zeigt den Mittelwert ihrer verbleibenden Lebensanteile. Der Sieg erfordert den Tod aller Bosse.
- **Lichter** haben den Typ `light`. Punkt- und Spotlichter sowie Gegenstände können über `children` einer Platzierung folgen. In der Demo folgt `player-lamp` dem Spieler `survivor`.

Beispiel für Einträge unter `objects`

```json
{
  "walker": { "type": "enemy", "role": "regular", "variant": "shambler", "models": { "body": "shambler" } },
  "village-boss": { "type": "enemy", "role": "boss", "variant": "butcher", "models": { "body": "butcher", "weapon": "butcher-cleaver" } }
}
```

In 1.1 und 1.2 liest der Loader die bisherigen Typen `npc` und `boss` als dieselben beiden Rollen.

## Beleuchtung

Lege Lichter einmal in `objects` an und verteile sie über `placements`.
Die RGB-Werte von `color` sind lineare Lichtanteile. `intensity` multipliziert
alle drei. Die folgenden Wirkungen gelten für den RendererRich.

| `variant` | Einstellung und Wirkung |
|---|---|
| `ambient` | Bestimmt das Grundlicht. Nach oben gerichtete Flächen erhalten mehr und etwas kühleres Licht. Die Unterseite erhält weniger und wärmeres Licht. |
| `directional` | Die Rotation der Platzierung bestimmt die Richtung. Das hellste abwärts gerichtete Licht prägt auch Himmel und Dunst. |
| `point` | Wirkt im Umkreis von `radius`. Prüfe, wie weit das Licht den Boden und die nächste Wand erreicht. |
| `spot` | Begrenzt die Wirkung zusätzlich durch die Ausrichtung und den Öffnungswinkel `cone` in Grad. |

Ein Raum mit lokalen Lichtquellen kann ohne Richtungslicht auskommen. Prüfe,
ob sich die Figuren auch zwischen den Lichtquellen vom Boden abheben. Setze
`shadows` bewusst. Insbesondere ein schattenwerfendes Punktlicht braucht
sechs Blickrichtungen. Ein leuchtend bemaltes Modell allein beleuchtet
keine Nachbarflächen.

Welt, Dunst und transparente Effekte werden vor der Bildschirmumrechnung
zusammengesetzt. Die Farben des HUD bleiben separat. Die Zuordnung von
Farbe, Normalen und Rauheit steht in der [Bauanleitung](../../chaingore_asset_pool/README.md#farb--und-datenkanäle).

## Ein Haus einrichten

Im Haus beziehen sich `placements` auf die Mitte des Hausbodens. Beim Aufbau verschiebt und dreht der Builder die Einrichtung mit jeder Kopie des Hauses. Das funktioniert für beide Hausformen mit Gegenständen, Lichtern, Innenwänden, Feuerstellen und Tieren. Einträge in den äußeren `placements` verwenden dagegen Weltkoordinaten.

Dieser Ausschnitt aus einer Objektliste stellt denselben Sessel in jede Kopie der Hütte. Der Rabe sitzt auf dem Dach.

```json
{
  "armchair": { "type": "prop", "model": "club-chair", "destructible": true },
  "bird": { "type": "animal", "variant": "raven", "model": "raven" },
  "lodge": {
    "type": "house", "variant": "cabin",
    "placements": {
      "armchair": [ { "position": [1, 0.01, 0] } ],
      "bird": [ { "position": [0, 4.1, 0] } ]
    }
  }
}
```

In der Demo hängen `table-lamp` und `lamp-light` als `children` an der Werkbank. Ihre Koordinaten beziehen sich auf die Mitte der Werkbank. Wird sie zerstört, verschwinden beide mit ihr.

Bei den Hausvarianten befestigt der Builder die Außenlaterne am Wandstück neben der Tür. Sägt der Spieler dort die Halterung heraus, verschwinden Laterne und Punktlicht. Blendet die Kamera die Wand nur vorübergehend aus, bleibt das Licht an.

## Wo die Daten bleiben

`LevelDefinition` enthält nur Daten. Der `LevelBuilder` lädt die benötigten Assets aus `assets/` und fügt die Entitäten dem Level hinzu.

`GameLevel::objectIds(name)` liefert die Laufzeit-IDs der Platzierungen. `objectName(id)` findet den gemeinsamen Namen. Bei Häusern steht die Dachentität für die Platzierung. Automatisch erzeugte Bauteile erhalten keinen eigenen Eintrag.

Die Demo nutzt `district` mit Variante `farmSurroundings` für Vegetation, Zäune, Straßenrand und die restliche Hofdekoration. Sie folgen weiterhin dem ursprünglichen Straßenraster. Die ältere Variante `farmland` baut zusätzlich die bisherigen möblierten Gebäude, Tiere und Feuerstellen. Verwende sie nur für den alten Komplettaufbau, sonst entstehen doppelte Platzierungen.
