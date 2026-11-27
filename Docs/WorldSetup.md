# Spielwelt im Editor aufbauen

Diese Anleitung baut die Spielwelt (16,3 × 16,3 km, fünf Regionen) aus den Dateien des Weltgenerators auf.
Die meisten Schritte sind skriptgesteuert. Für schnelle Tests gibt es eine kleinere Variante (siehe Schritt 0).

## 0. Weltdaten erzeugen

```bash
pip install numpy Pillow
```

```bash
python Tools/WorldGen/generate_world.py --size 8129 --meters-per-px 2 --seed 7
```

Schnelle Testvariante (gleiche Welt, gröbere Höhenauflösung 8 m, ~2 Minuten):

```bash
python Tools/WorldGen/generate_world.py --size 2017 --meters-per-px 8
```

Ausgabe in `Tools/WorldGen/output/` (nicht versioniert, jederzeit reproduzierbar):
`heightmap.png`, `layers/*.png`, `forest_density.png`, `layout.json`, `vegetation.json`, `preview.png`.
Anderer Seed = andere, aber gleich aufgebaute Welt. Die Vollauflösung braucht ≈ 6–8 GB RAM und einige Minuten.
Landscape-Scale X/Y ist dann 200 (2 m pro Höhenpunkt); alle Werte stehen in `layout.json → landscape`.

## 1. Level anlegen

1. *File → New Level → Open World* (World Partition aktiv). Speichern als `/Game/Maps/L_GreenLands`.
2. Das Standard-Landscape und die Standard-Beleuchtung des Templates **löschen** (Himmel liefert `AR_Sky`).
3. *Project Settings → Maps & Modes*: Editor Startup Map und Game Default Map = `L_GreenLands`.

## 2. Assets importieren und Landscape-Material

1. *Tools → Execute Python Script…* → `Tools/Unreal/ar_import_assets.py`
   (importiert `SourceArt/` nach `/Game/AR/`: 60 Texturen, 33 Modelle, Master-Materialien
   `M_AR_Surface`, `M_AR_Foliage`, `M_AR_WorldAligned` und alle Material-Instanzen; Felsen mit Nanite,
   Bäume/Felsen mit Kollision ohne Blattkarten, Requisiten mit Box-Kollision).
2. *Tools → Execute Python Script…* → `Tools/Unreal/ar_create_landscape_material.py`.
   Erzeugt `/Game/World/Materials/M_AR_Landscape` mit den Layern Grass, Meadow, ForestFloor, Rock, Snow,
   Sand, Mud, Road – texturiert (Farbe, Normal, Rauheit, AO, Nah-/Fern-Tiling gegen Kachelmuster), oder mit
   Flachfarben, falls Schritt 1 fehlt.

## 3. Landscape importieren

*Landscape Mode → Manage → New → Import from File*:

| Feld | Wert |
|---|---|
| Heightmap File | `Tools/WorldGen/output/heightmap.png` |
| Material | `M_AR_Landscape` |
| Layers | für jeden Layer „Weight-Blended“ Layer-Info anlegen und die gleichnamige `layers/<Layer>.png` zuweisen |
| Section Size / Sections per Component | aus `layout.json → landscape` (8129: 255 / 2) |
| Location | `layout.json → landscape.location` |
| Scale | `layout.json → landscape.scale` (X/Y 100, Z z. B. 141.2) |

Nach dem Import entspricht die Höhe exakt den Weltkoordinaten in `layout.json` (Z in cm).

## 4. Region automatisch bestücken

*Tools → Execute Python Script…* → `Tools/Unreal/ar_build_region.py`.

Das Skript (wiederholbar; vorher erzeugte Akteure werden ersetzt) platziert – für die Fünf-Regionen-Welt:
Regionsvolumen als 1-km-Streifen je Region, einen Siedlungsgenerator pro Siedlung (Stadt 40, Dorf 10–16,
Weiler 6–7 Gebäude), Gegnergruppen an allen bewachten Orten, Markierungen an den übrigen, Seen, Navigation und
die Vegetation. Für die ältere Einzelregion:
- `AR_Sky` – Sonne, Mond, Atmosphäre, Wolken, Nebel, Himmelslicht (Tag-Nacht + Wetter)
- Regionsvolumen für grüne Lande, alten Wald, Hochgebirge (Wettertabellen nach Klima, Regionsname im HUD)
- `Settlement_Eichenfurt` und ruft **Generate** auf → Straßen, Markt, ~16 Gebäude, Felder, Bewohner
- PlayerStart an der Oststraße vor dem Dorf
- Gegner-Spawner: Banditenlager, Wolfsbau, Ruine, Wölfe an der Waldstraße
- Vegetationszellen (256 m, World-Partition-gestreamt) mit ~130 000 Bäumen, Büschen, Felsen und
  Felswänden aus `vegetation.json`
- NavMeshBoundsVolume über die Karte, Seeoberfläche auf Seehöhe

Danach: *Build → Build Paths* (Navigation) und *Build → Build HLODs*. Play.

Feinschliff: Den Generator auswählen, `Params` (Seed, Gebäudezahl, Radius, Straßenanzahl) ändern und im Details-
Panel **Generate** klicken. **Clear** entfernt alles Generierte.

## 5. Vegetation verfeinern (optional, PCG)

Die Grundvegetation setzt bereits Schritt 4. PCG eignet sich zusätzlich für dichte Bodendetails:

1. PCG-Graph `PCG_Forest` anlegen: *Get Landscape Data* → *Surface Sampler* (Punktabstand 400 cm) →
   *Texture Sampler* mit `forest_density.png` (Import als Textur, sRGB aus, Tiling = Landscape-Bounds) oder
   *Attribute Filter* auf den Layer `ForestFloor` → *Density Filter* → *Self Pruning* (Radius nach Baumgröße) →
   *Static Mesh Spawner* mit 3–5 Baumvarianten (Gewichte, Zufallsrotation, Skalierung 0,8–1,3).
2. Zweite Stufe: Unterholz, Farne, Pilze, Totholz mit kleinerem Abstand um die Baumpunkte.
3. `PCG_Meadow`: Blumen/hohes Gras auf `Meadow`, Felsbrocken am Rand von `Rock`, Schilf an `Sand`/`Mud`.
4. PCG-Volume über die Region, *Is Partitioned* aktivieren, Generieren.

## 6. Schnelltest ohne Landscape (Kampf, KI, Dorf in 5 Minuten)

1. *File → New Level → Basic*, Boden auf 500 × 500 skalieren (= 500 m), alte Sonne/Himmel löschen.
2. Akteure aus dem Place-Actors-Panel (Suche „AR“) ziehen:
   - `ARSkyController`
   - `ARSettlementGenerator`: `Generate On Begin Play` aktivieren (oder im Editor **Generate** klicken)
   - 2 × `AREnemySpawner` (einer mit `Use Default Wolf`), 40–60 m vom Dorf entfernt
   - `NavMeshBoundsVolume`, groß genug für Dorf und Spawner, dann *Build Paths*
3. Play: Bewegung, Kamera, Combo (LMB), Serien (1–3), Blocken (RMB), Ausweichen (Alt), Türen und Bewohner (E),
   Tag-Nacht-Wechsel (ein Spieltag = 48 Minuten).

## Koordinaten

- Norden = −Y (oben im Vorschaubild), Osten = +X.
- Alle Positionen in `layout.json` sind Unreal-Weltkoordinaten in cm, Z bereits auf Geländehöhe.
