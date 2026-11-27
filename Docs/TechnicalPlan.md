# Ancient Realms – Technischer Projektplan

Stand: Phase 1 abgeschlossen (Code), Grundlagen der Phasen 2, 3, 4, 6 und 8 angelegt.
Dieses Dokument ist die verbindliche technische Referenz; Entscheidungen mit Begründung stehen in
[Decisions.md](Decisions.md).

---

## 1. Analyse der Entwicklungsumgebung

| Befund | Konsequenz |
|---|---|
| Leeres Git-Repository | Projekt vollständig neu aufgesetzt (uproject, Targets, Module, Config, Tools, Doku). |
| Linux-Container, 4 Kerne, 15 GB RAM, **keine Unreal Engine**, kein Windows, keine GPU | C++ konnte **nicht kompiliert** und der Editor nicht gestartet werden. Code ist gegen die UE-5.6-API geschrieben und statisch geprüft (Klammern, UHT-Regeln, API-Makros, Modulabhängigkeiten). |
| Keine `.uasset`-Erzeugung ohne Editor möglich | Alles, was zum Spielen nötig ist, funktioniert **ohne Content-Assets**: Input-Layout, Fähigkeiten, Gegnertypen, Behavior Tree und Tagesabläufe werden zur Laufzeit aus C++-Daten erzeugt; Figuren/Gebäude nutzen Engine-Grundformen. Autorisierte Assets ersetzen diese Defaults ohne Codeänderung. |
| Python 3.13 + numpy + Pillow vorhanden | Weltgenerator in Python geschrieben und **hier ausgeführt** (4033² Heightmap, Layer, Layout, Vorschau). |
| Kein Kunst-Content (Meshes, Animationen, Texturen, Audio) | Phase-1-Optik ist ein hochwertiges Blockout (Fachwerk, Dächer, Möbel, Straßen aus Instanzen). Art-Pipeline siehe §11. |

**Zielplattform:** Windows 10/11 x64, DirectX 12, SM6. Engine **5.6** (`EngineAssociation` im uproject; 5.5 ist die
Mindestversion wegen der GAS-API `GetDynamicSpecSourceTags`/`SetAssetTags`).

### Plugins und externe Abhängigkeiten

Ausschließlich Engine-Plugins, keine Drittanbieter:

| Plugin | Zweck |
|---|---|
| GameplayAbilities (+ GameplayTags, GameplayTasks) | Fähigkeiten, Effekte, Attribute |
| EnhancedInput | Eingabe |
| MotionWarping | Angriffe rasten auf Ziele ein (bei Montages mit Warp-Notify) |
| PCG | Vegetation/Detailstreuung (Phase 2) |
| Niagara | Partikel (Zauber, Wetter) |
| PythonScriptPlugin, EditorScriptingUtilities (nur Editor) | Region-/Materialaufbau per Skript |
| ModelingToolsEditorMode (nur Editor) | Blockout-Werkzeuge für Level-Design |

Werkzeuge außerhalb der Engine: Python 3.10+ mit `numpy`, `Pillow` (nur `Tools/WorldGen`).

---

## 2. Architektur

### 2.1 Modulgraph

```
                         ┌──────────────┐
                         │   ARCore     │  Tags, Interfaces, Teams, Messages
                         └──────┬───────┘
            ┌───────────────────┼──────────────────────────┐
     ┌──────▼──────┐     ┌──────▼──────┐             ┌──────▼──────┐
     │ ARAbilities │     │ARInteraction│             │   ARWorld   │ Zeit, Wetter, Regionen, Himmel
     └──────┬──────┘     └──────┬──────┘             └──────┬──────┘
     ┌──────▼──────┐            │                    ┌──────▼──────┐
     │  ARCombat   │            │                    │    ARNPC    │ Tagesabläufe, Bewohner
     └──────┬──────┘            │                    └──────┬──────┘
     ┌──────▼──────────────────▼┐                    ┌──────▼──────┐
     │       ARCharacter        │                    │ARSettlement │ Gebäude, Dorfgenerator
     └──────┬───────────────────┘                    └─────────────┘
     ┌──────▼──────┐
     │    ARAI     │ Gegner, KI, Spawner
     └─────────────┘
     AncientRealms (primär): GameMode, PlayerController, HUD – kennt nur, was es anzeigt.
```

Regeln:
- Abhängigkeiten zeigen nur nach unten. Kein Modul kennt das primäre Spielmodul.
- Querschnittskommunikation über **Interfaces in ARCore** (`IARInteractable`, `IARCombatAlertReceiver`),
  **Gameplay Tags** (Zustände, Eingaben, Schadensarten) und **Subsysteme mit Delegates**
  (`UARMessageSubsystem`, `UARTimeOfDaySubsystem`, `UARWeatherSubsystem`, `UARRegionSubsystem`).
- Beispiel: Ein Dorfbewohner spricht → `UARMessageSubsystem::PostMessage` → HUD zeigt es an. Weder NPC noch HUD kennen sich.

### 2.2 Klassenwahl nach Verantwortung

| Verantwortung | Klasse | Begründung |
|---|---|---|
| Spieluhr | `UTickableWorldSubsystem` | weltgebunden, genau eine Instanz, kontinuierlich |
| Wetter, Regionen, NPC-Simulation, KI-Baumcache | `UWorldSubsystem` | weltgebunden, ereignis-/timergetrieben |
| Nachrichten, Default-Inhalte | `UGameInstanceSubsystem` | levelübergreifend |
| Fähigkeiten pro Figur | `UAbilitySystemComponent` (+ Attribute-Sets) | GAS-Standard |
| Kampfserien, Interaktion, Kamera, Tagesablauf | `UActorComponent` | wiederverwendbar, keine Logik in der Charakterklasse |
| Fertigkeiten, Angriffssets, Gegnertypen, Regionen, Tagespläne, Ability-Sets | `UPrimaryDataAsset`/`UDataAsset` | datengetrieben, von Designern pflegbar |

Die Charakterklassen bleiben dünn: `AARCharacterBase` (ASC, Tod, Graybox) ≈ 250 Zeilen,
`AARPlayerCharacter` (Input-Routing, Kamera-Setup) ≈ 300 Zeilen.

### 2.3 Namenskonventionen

- Präfix `AR` für alle Projekttypen (`AARPlayerCharacter`, `UARCombatSeriesComponent`, `FARAttackStep`).
- Module `AR<Bereich>`, Export-Makro `AR<BEREICH>_API`.
- Gameplay Tags hierarchisch: `Input.*`, `Ability.*`, `State.*`, `Cooldown.*`, `Damage.*`, `Status.*`, `Data.*`,
  `Event.*`, `Activity.*`, `Weather.*`, `Region.*`. Native Tags in `ARGameplayTags.h`.
- Assets (ab Phase 2): `DA_` Data Asset, `BP_` Blueprint, `M_`/`MI_` Material, `SK_`/`SM_` Meshes, `AM_` Montage,
  `NS_` Niagara, `L_` Level, `PCG_` PCG-Graph. Ordner `/Game/<Bereich>/<Typ>`.
- Keine Tick-Funktion ohne Begründung: tickende Klassen sind nur `AARSkyController` (10 Hz),
  `UARTimeOfDaySubsystem`, Kamera-Rig und Türen (jeweils nur während sie sich bewegen/interpolieren).

---

## 3. Charakter, Kamera, Eingabe (Phase 1 – implementiert)

- **Bewegung** (`UARCharacterMovementComponent`): Gangarten Gehen/Laufen/Sprinten, Sprint verbraucht Ausdauer
  (über `State.Sprinting` im ASC), langsamer beim Blocken und Angreifen, Rückwärts-/Seitwärtsgehen mit
  reduzierter Geschwindigkeit, wenn die Figur nicht in Laufrichtung dreht (Blockhaltung). Läuft vollständig in
  `UpdateCharacterStateBeforeMovement`, kein zusätzlicher Tick.
- **Kamera** (`UARCameraRigComponent` + SpringArm): leicht erhöht und versetzt, frei drehbar, Pitch-Grenzen im
  CameraManager, weicher Zoom (Mausrad/Steuerkreuz), Positions- und Rotationsverzögerung, Kollisionsprobe gegen
  Wände, Kampf-Framing (zieht beim Kämpfen/Blocken zurück und höher), blendet die eigene Figur aus, wenn Geometrie
  die Kamera in den Charakter drückt.
- **Eingabe**: Enhanced Input. `UARInputConfig` bildet Aktionen auf Tags ab; ohne Asset wird ein vollständiges
  Tastatur/Maus- und Gamepad-Layout zur Laufzeit erzeugt (Gamepad-Blick bildratenunabhängig über Scalar +
  ScaleByDeltaTime). Fähigkeits-Eingaben gehen per Tag an den ASC.
- **Animation**: `UARAnimInstance` liefert Geschwindigkeit, Richtung, Fallen, Sprint, Block, Tod für AnimBP
  State-Machine und Blend Spaces. Angriffsschritte spielen optional Montages; Motion-Warp-Ziel `AttackTarget`
  wird gesetzt.
- **Klettern an ausgewählten Stellen**: geplant für Phase 6 (Kletterzonen-Volumes + Motion Warping auf Kanten).

## 4. Kampfsystem (Phase 4 – Kern implementiert)

### 4.1 Pipeline

```
Input-Tag ─► UARAbilitySystemComponent ─► UARGameplayAbility (Kosten/Abklingzeit datengetrieben)
                                             │
                     UARAttackAbilityBase ◄──┘  führt FARAttackStep-Folgen aus:
                     Soft-Lock-Ziel ► Ausrichten ► Motion-Warp ► Montage/FX ► HitTime ► Treffer ► Duration
                                             │
            UARCombatLibrary::ApplyStepToTarget  (einziger Pfad für Schaden, Status, Rückstoß, FX, KI-Geräusch)
                                             │
            UARDamageEffect ─► UARDamageExecution ─► FARDamageModel (rein, getestet)
                                             │
            UARVitalAttributeSet: IncomingDamage/IncomingCriticalDamage ─► Health ─► OnOutOfHealth ─► Tod
```

- **Schadensmodell** (`FARDamageModel`): Basisschaden × (1 + Stat × 1 %), Stärke für physisch, Intelligenz für
  Elemente; kritischer Treffer (Chance/Multiplikator); Rüstung `A/(A+200)`; Resistenzen max. 75 %;
  frontales Blocken reduziert um `BlockReduction`; Unverwundbarkeit (Ausweich-i-Frames).
- **Schadensarten**: Physisch, Feuer, Frost, Blitz, Gift. **Statuseffekte** als periodischer GE (`Status.Burning` …).
- **Formen**: Nahkampfbogen, Fläche um sich, Fläche am Ziel, Projektil (mit optionaler Explosion).
- **Basisangriff**: Combo aus beliebig vielen Schritten; erneutes Drücken während eines Schlags puffert den
  nächsten, kurz danach wird die Kette fortgesetzt. Jeder Schritt kostet eigene Ausdauer.
- **Ausweichen**: Root-Motion-Dash in Eingaberichtung, unverwundbar, bricht Angriffe ab (Dodge-Cancel).
- **Blocken**: halten; Kampfhaltung (strafen), Rückstoß-Immunität, frontale Schadensreduktion.

### 4.2 Kampfserien

- `UARSkillDefinition` (Data Asset): eine Kampfkunst = ein `FARAttackStep` + Rangskalierung (Schaden ↑,
  Abklingzeit ↓ bis 30 %, Kosten ↑).
- `UARCombatSeriesComponent`: bekannte Fertigkeiten mit Rang, bis zu 4 Serien à `MaxSkillsPerSeries`
  (Start 3, wächst mit Level in Phase 5). Spieler stellen Serien frei zusammen.
- `UARCombatSeriesAbility` pro Slot: Kosten = Summe, Abklingzeit = Summe × Faktor (eigener Cooldown-Tag je Slot),
  Kettenbonus +10 % Schaden je weiterem Schritt – lange Serien sind stark, aber teuer und langsam aufzuladen.
- Startausstattung (Krieger): „Klingensturm“ (Schwerthieb › Wirbelangriff › Bodenstoß), „Elementarzorn“
  (Feuerball › Blitzschlag › Feuerexplosion), „Feuerball“ (Einzelschritt).

### 4.3 Klassen (Phase 5)

Klasse = `UARAbilitySet` (Basisattribute, Basisangriff, Ausweichen/Blocken) + erlernbarer Fertigkeitspool
(`AllowedClasses`-Tags) + Ausrüstungsbeschränkungen. Geplant: Krieger, Waldläufer, Magier, Paladin,
Schattenkämpfer, Beschwörer (Beschwörungen = Projektil-/Spawn-Schritt-Erweiterung von `EARAttackShape`).

## 5. Gegner und KI (Phase 4 – implementiert)

- **Archetyp** (`UAREnemyArchetype`): Werte, Fähigkeiten, Wahrnehmung, Taktik (Angriffsreichweite,
  Mindestabstand für Fernkämpfer, Fluchtschwelle, Ausweichchance, Verstärkung), Bewegung, optional eigener
  Behavior Tree, Mesh/AnimBP, Graybox-Farbe/Skalierung. Neue Gegner = neues Data Asset.
- **Controller**: AI Perception (Sicht + Gehör, Zugehörigkeit über Team-Solver), Ziel auf Blackboard.
- **Behavior Tree** (aus C++-Knoten, zur Laufzeit gebaut oder als Asset): Flucht › Kampf (Verstärkung rufen,
  Abstand halten, angreifen, verfolgen) › Geräusch untersuchen › Patrouille. Service `Combat State` aktualisiert
  Reichweiten, Flucht mit Abklingzeit, reaktives Ausweichen.
- **Teams**: Spieler, Monster, Banditen, Dorfbewohner (neutral). Monster und Banditen ignorieren sich.
- **Skalierung**: `AAREnemySpawner` erzeugt Gruppen nur in Spielernähe (9 km Standard → Phase 8 profilieren),
  merkt sich Überlebende, respawnt nach Abwesenheit. Ferne Gegner existieren nicht.
- Elite/Boss (Phase 6/9): Archetyp-Flag + Phasen-Fähigkeiten über Gameplay Events.

## 6. Lebendige Welt (Phase 6 – Grundlage implementiert)

- **Tagesabläufe** (`UARNPCScheduleComponent`): ereignisgetrieben vom Spieluhr-Takt (15 Spielminuten).
  Einträge: Startzeit, Aktivität, Anker-Slot (Home/Work/Market/Tavern/Chapel/Patrol/Field), „im Gebäude
  verschwinden“. Rollen-Standardpläne für Schmied, Händler, Wirt, Bauer, Wache, Priester, Reisender, Bewohner.
- **Simulations-LOD** (`UARNPCSimulationSubsystem`): < 60 m voll (Navmesh, Animation), < 160 m reduziert
  (sichtbar, springt zu Zielen), darüber ruhend (versteckt, nur Zeitplanzustand). Hysterese gegen Flackern.
- **Türen** öffnen sich für NPCs automatisch und schließen hinter ihnen; Navmesh führt durch Türen.
- **Gespräche**: Rollen- und tageszeitabhängige Sätze. Dialogbäume, Handel, Questgeber: Phase 5/7.

## 7. Siedlungen (Phase 3 – implementiert als hochwertiges Blockout)

- **Gebäude** (`AARProceduralBuilding`): Steinsockel, der Hangneigung ausgleicht; verputzte Wände mit echten
  Tür-/Fensteröffnungen; Fachwerk (Ständer, Schwellen, Rähm, Streben je Seed); Obergeschosse mit
  Treppenloch und Treppe; Satteldach mit Überstand, Giebel, First, Kamin; Wehrturm mit Zinnen; Brunnen mit
  Dach. Inneneinrichtung je Typ (Esse/Amboss, Theke/Tische/Kamin, Ladentheke/Regale, Altar/Bänke, Heuballen,
  Bett/Truhe/Tisch/Herd). Farbpalette (Lehmziegel, Stroh, Schiefer) je Seed – keine geklonten Häuserreihen.
- **Dorfplaner** (`FARSettlementPlanner`, rein, getestet): Marktplatz; 3–4 Straßen, die bei jedem Schritt die
  flachste von fünf Richtungen wählen (folgen dem Gelände); wichtige Gebäude am Marktring, Wehrturm am Rand,
  Häuser/Höfe/Scheunen straßenseitig abwechselnd mit unregelmäßigem Abstand und leichter Drehung; Ablehnung bei
  Überlappung (SAT), Straßenkonflikt, Steilheit oder Wasser.
- **Generator** (`AARSettlementGenerator`): baut Plan, Straßen, gepflasterten Markt mit Ständen, Höfe mit
  Zäunen und Feldern, Requisiten, Anker und Bewohner mit Rollen und Namen. Im Editor per Knopf „Generate“
  (Ergebnis wird mit dem Level gespeichert) oder zur Laufzeit.
- Größenklassen: Dorf 5–20 Gebäude (Standard 16), mittlere Siedlung 20–60 (Parameter), Stadt mit Mauern/Vierteln:
  Phase 6 (Erweiterung des Planers um Mauerring, Tore, Viertelzonen).

## 8. Open World (Phase 2 – Generator und Aufbau-Pipeline implementiert)

### 8.1 Maßstab und Aufbau

| Größe | Wert |
|---|---|
| Spielwelt (aktuell) | 8129 × 8129 Höhenpunkte à 2 m = **16,3 × 16,3 km (265 km²)**, ~200 km² innerhalb des Randgebirges, fünf Regionen mit weichen Übergängen (~600 m) |
| Vergleich | Referenzspiel ≈ 57 km² Oberfläche; die Welt ist bewusst größer, damit jede Region Stadt/Dörfer, Wildnis und Dungeons trägt |
| Erste Region (Legacy) | 4033 × 4033 à 1 m = 16 km² (`generate_region.py`) |
| Ausbauziel | 5 Regionen, je Region 1–2 Landscapes oder ein gemeinsames 8129² Landscape pro Weltquadrant |
| Landscape | Section Size 255, 1 Section/Komponente (16 × 16 Komponenten), Z-Skalierung aus `layout.json` |
| World Partition | Zellgröße 12 800 cm, Laderadius 25 600 cm (Standard „Open World“), HLOD-Layer für Gebäude und Felsen |
| Data Layers (Phase 2) | `Settlements`, `Enemies`, `Vegetation` (zum isolierten Testen ein-/ausschaltbar) |

### 8.2 Regionengenerator (`Tools/WorldGen/generate_region.py`)

Spektral erzeugtes, band-begrenztes Rauschen (keine Meter-Artefakte) mit Domain-Warping;
Regionsmasken (Gebirge Nord, Wald West, Ebenen); gratbetontes Multifraktal für Gebirge; See mit Becken;
Fluss per A* von einer Bergquelle zum See mit monoton fallendem Bett, Tal-Einschnitt und Mäandern abhängig von
der Ebenheit; thermische Erosion; Dorfplatz (eben, nahe Fluss) wird geglättet; POIs (Banditenlager, Wolfsbau,
Ruine, Pass, Angelplatz); Straßen per A* mit Steigungs-, Wasser- und Waldkosten, Brückenpunkte, leichter
Planierung; acht Material-Layer (Gras, Wiese, Waldboden, Fels, Schnee, Sand, Schlamm, Weg) nach Höhe, Neigung,
Wassernähe und Wegen; Walddichtekarte für PCG; JSON mit allen Welt-Koordinaten in Unreal-Einheiten.

### 8.3 Vegetation (PCG)

- `PCG_Forest`: Landscape-Sampler → Dichte aus `forest_density.png` (Texture Sampler) bzw. Layer `ForestFloor`
  → Self-Pruning für natürliche Abstände → drei Baumgrößen (Altbäume selten, mittlere, Jungwuchs) mit
  Zufallsrotation/-skalierung → Unterholz/Farne/Pilze/Totholz in Abhängigkeit von Baumnähe.
- `PCG_Meadow`: Blumen und hohes Gras auf `Meadow`, Felsen auf `Rock`-Rändern, Schilf an `Sand`/`Mud`.
- Ausschlüsse: Straßen (`Road`-Layer), Dorfradius, Wasser. Regionale Varianten über Attribut-Sets je Region.
- Assets: Nanite-Bäume (Quixel Megascans/Fab oder eigene), HISM-Instanzen; Grasschicht als Landscape Grass Type.

### 8.4 Wasser

Phase 2: See als Fläche auf Seehöhe (Skript); Phase 8: Water-Plugin (`WaterBodyLake`, `WaterBodyRiver` aus
den Flusspunkten in `layout.json`), Brücken als modulare Meshes an den Brückenpunkten.

## 9. Performance

- **Budgets** (Ziel: 60 FPS bei 1440p auf RTX 3070-Klasse, 30 FPS auf GTX 1660-Klasse mit Profil „Niedrig“):
  Game Thread ≤ 8 ms, Render Thread ≤ 10 ms, GPU ≤ 14 ms, ≤ 3 GB Streaming-Pool.
- **Bereits umgesetzt**: keine unnötigen Ticks (Timer 0,1–1 s), Simulations-LOD für NPCs, distanzaktivierte
  Gegnergruppen, Instanced Static Meshes für alle Gebäude-/Straßenteile, Projektil- und Interaktionsabfragen
  per Overlap statt Tick, KI-Bäume pro Archetyp geteilt.
- **Profile**: `Config/DefaultScalability.ini` (Sichtweite, Vegetationsdichte je Stufe); Phase 8 ergänzt
  Schatten (VSM-Auflösung), Lumen-Qualität, HLOD-Distanzen.
- **World Partition**: HLOD für Gebäude/Felsen, Nanite für Fels/Bäume, PCG-Generierung partitioniert
  (`Is Partitioned`), Laufzeit-Navmesh nur um Spieler (Navigation Invoker) als Option für sehr große Welten.
- Messung: `stat unit`, `stat game`, Unreal Insights, `wp.Runtime.ToggleDrawRuntimeHash2D`.

## 10. Speichern (Phase 7 – Entwurf)

- `UARSaveSubsystem` (GameInstance) mit modularen Fragmenten: Charakter (Attribute, Level, Klasse), Inventar/
  Ausrüstung, Fertigkeiten + Serien (`UARCombatSeriesComponent` ist bereits serialisierbar aufgebaut),
  Quests, Entdeckungen, Weltzustand, Einstellungen.
- Weltobjekte mit stabiler ID (`FGuid` als `UPROPERTY` an Truhen/Türen/Bossen bzw. World-Partition-`ActorGuid`);
  gespeichert wird nur die **Abweichung** vom Ausgangszustand.
- Mehrere Slots, Autosave bei Regionswechsel/Rast/Schnellreise, asynchrones Schreiben.

## 11. Inhalte und Art-Pipeline

- Figuren: UE5-Mannequin (Fab „Animation Starter“/Game Animation Sample) als Basis; AnimBP auf
  `UARAnimInstance`; Montages pro `FARAttackStep` (Hit-Timing bleibt datengetrieben).
- Gebäude: modulares Kit (Wand/Fenster/Tür/Ecke/Dach) – der Generator platziert heute Boxen exakt an diesen
  Rasterpositionen; Phase 3b tauscht die ISM-Meshes gegen Kit-Meshes.
- UI: UMG-Fantasy-Skin (Phase 8) liest dieselben Datenquellen wie das aktuelle Canvas-HUD.
- Audio: MetaSounds; Regionen liefern Ambience/Musik-Hooks (`UARRegionDefinition`).

## 8.5 Weltgenerator (`generate_world.py`)

Makro-Pipeline mit 8 m/px (Regionsgewichte aus verzerrten Voronoi-Abständen, Höhenprofil je Region, Randgebirge,
drei Seen, drei Flüsse per A* + Mäander, Tümpel in den dunklen Landen, Erosion, Siedlungsplätze, Straßen als
minimaler Spannbaum + Querverbindungen, ~40 Orte nach Regel je Region) und Feinpipeline mit 2 m/px (kachelbares
Meter-Detail, Flussbetten, Straßenplanierung, Layer, Wald, regionsabhängige Vegetation).

| Region | Gelände | Siedlungen | Orte |
|---|---|---|---|
| Grüne Lande | 30–90 m, sanfte Hügel, Wiesen, Felder | Stadt + 2 Dörfer + Weiler | Banditenlager, Wolfsbaue, Ruinen, Schreine |
| Alter Wald | 70–220 m, dicht bewaldete Hügel | Dorf + Weiler | Lager, Wolfsbaue, Tempel, Höhlen |
| Hochgebirge | 260–1300 m, Grate, Pässe, Schnee | Bergdorf + Weiler | Drachenhöhle, Minen, Burgruine |
| Dunkle Lande | 10–30 m, Sumpf, Tümpel, tote Bäume | Dorf + Weiler | Krypten, Friedhöfe, Lager, Höhle |
| Nördliche Lande | 190–800 m, Schneefelder, Kiefern, Frostsee | Dorf + Weiler | Eishöhle, Festungsruine, Wolfsbaue |

## 11a. Eigene Assets (implementiert)

| Generator | Inhalt |
|---|---|
| `Tools/AssetGen/textures.py` | 20 kachelbare PBR-Sets (Farbe/Normal/ORM, 1024²): 8 Landschafts-Layer, Pflaster, Putz, Dielen, Fachwerkholz, Dachziegel, Stroh, Rinde, Metall, Leder, Stoff, Blatt- und Nadelatlas |
| `Tools/AssetGen/weapons.py` | 32 verzierte Element-Waffen (8 Typen × Feuer/Eis/Gift/Magie) mit Element-Formsprache und Leucht-Slots (`M_AR_Emissive`) |
| `Tools/AssetGen/meshes.py` | 33 glTF-Modelle (+ die Element-Waffen): 6 Felsen inkl. Findling und Felswand, Eichen, Buche, Kiefern, toter Baum, 2 Büsche, 11 Requisiten (Fass, Kiste, Zaun, Holzstapel, Sack, Amboss, Bank, Tisch, Marktstand, Karren, Wegweiser), 8 Waffen |
| `Tools/AssetGen/preview.py` | liest alle .glb zurück (Formatprüfung) und rendert `Docs/Images/assets_preview.png` |
| `Tools/WorldGen` → `vegetation.json` | Baumarten nach Region/Höhe, Waldränder mit Büschen, Einzelbäume in den Ebenen, Felsen nach Neigung/Fels-Layer |

Unreal-Seite: `AARVegetationCell` rendert Instanzen per HISM (nicht gespeichert, zentral austauschbar),
`FARMaterialLibrary` wählt texturierte Materialien mit Tint-Variation oder fällt auf Graybox zurück,
Figuren tragen ihr `WeaponAsset`. Noch fehlend: Skelett-Figuren mit Animationen (Epic-Mannequin vorgesehen),
Audio, Wasser-Shader, Gebäude-Modulkit.

## 12. Qualitätssicherung

| Ebene | Inhalt |
|---|---|
| Automatisierte Tests (`AncientRealms.*`) | Schadensmodell, Teams, Serien-Mathematik, Ränge, Tagesphasen, Wetter + regionale Regeln, Tagesplan-Auflösung, Dorfplaner |
| Manuelle Testkarte | `L_Test_Combat` (Schnelltest-Aufbau aus WorldSetup.md): Bewegung, Kamera an Wänden, Combo, Serien, Blocken, Ausweichen, Flucht/Verstärkung, Tür-NPC-Verhalten, Tageszyklus (`ar.TimeScale` in Phase 8) |
| Weltgenerator | deterministisch je Seed; Vorschau-PNG zur Sichtprüfung |
| Pro Phase | Build ohne Warnungen, alle Tests grün, Testkarte durchgespielt, Performance-Snapshot |

## 13. Roadmap und nächste konkrete Schritte

1. **Build-Verifikation** auf Windows (UE 5.6): Compiler-/UHT-Meldungen beheben, Tests ausführen.
2. **Phase 2 abschließen**: Region importieren (WorldSetup.md), PCG-Wald/-Wiesen mit Asset-Paket, Wasser-Plugin,
   HLOD bauen, Performance-Baseline.
3. **Phase 3b**: Art-Kit für Gebäude, Händler-/Schmied-Interaktion (Handelsfenster folgt mit Inventar).
4. **Phase 4b**: Animationen/Montages, Treffer-Feedback (Hit-Stop, Kamerawackeln, Schadenszahlen), Loot-Drops.
5. **Phase 5**: Level/XP (Archetyp-`ExperienceReward` existiert), Attribute → abgeleitete Werte per MMC,
   Inventar/Ausrüstung (sichtbar am Charakter), Seltenheitsstufen, Klassen.
6. **Phase 6–9** gemäß Masterplan: weitere Regionen, Stadt, Dungeons, Karte/Minimap, Quests/Dialoge, Speichern,
   Atmosphäre, Audio, Optimierung, Erweiterungen.

## 14. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Code nicht kompiliert (Umgebung) | Konservative API-Nutzung, statische Prüfungen; erster Schritt = Build auf Windows |
| API-Unterschiede zwischen 5.5/5.6/5.7 (z. B. BT-Knoten mit `FValueOrBBKey`, Input-Mapping-Kontext) | Anpassungen sind auf wenige Stellen begrenzt (`ARBTNodes.cpp`, `ARInputConfig.cpp`) |
| Laufzeit-erzeugter Behavior Tree | Gleiche Knoten sind als Asset nutzbar; Archetyp kann jederzeit einen autorisierten Baum referenzieren |
| Weltgröße vs. Inhaltsmenge („leere Welt“) | Regionen erst erweitern, wenn die vorherige mit Siedlungen, POIs, Gegnern und Vegetation gefüllt ist |
| Fehlende Kunst-Assets | Blockout ist vollständig spielbar; Asset-Austausch ohne Codeänderung vorgesehen |
