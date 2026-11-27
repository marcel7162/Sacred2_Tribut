# Ancient Realms

Open-World-Fantasy-Action-RPG auf Basis von **Unreal Engine 5** (C++ + Blueprint), inspiriert vom
Spielgefühl klassischer Action-RPGs mit Kampfserien, freier Erkundung und lebendigen Siedlungen.
Alle Inhalte (Namen, Texte, Welt, Code) sind eigenständig; es werden keine fremden Spielinhalte übernommen.

![Spielwelt – generiert mit Tools/WorldGen/generate_world.py](Docs/Images/world_preview.png)

*Zusammenhängende Spielwelt 16,3 × 16,3 km (265 km²) mit allen fünf Regionen: nördliche Lande (NW, Schnee,
Frostsee), Hochgebirge (N), alter Wald (W), grüne Lande (Mitte/Süd, größte Stadt, Spiegelsee) und dunkle Lande
(O, Sümpfe, Tümpel, tote Wälder). 12 Siedlungen (Stadt, Dörfer, Weiler), Straßennetz, drei Flüsse, drei Seen,
~40 besondere Orte (Banditenlager, Wolfsbaue, Ruinen, Krypten, Minen, Drachenhöhle, Eishöhle …), umschlossen
von einem natürlichen Randgebirge. Die ältere Einzelregion (4 × 4 km) erzeugt weiterhin `generate_region.py`.*

## Stand (Phase 1 + Grundlagen der Phasen 2–4, 6, 8)

| Bereich | Stand |
|---|---|
| Modulare C++-Architektur (10 Module) | implementiert |
| Third-Person-Charakter, Kamera, Enhanced Input (Tastatur/Maus + Gamepad) | implementiert |
| Gameplay Ability System: Attribute, Schadensmodell, Kosten, Abklingzeiten | implementiert |
| Kampf: Combo-Angriffe, Kampfserien, Projektile, Flächenschaden, Statuseffekte, Ausweichen, Blocken | implementiert |
| Gegner-KI: Wahrnehmung, Behavior Tree, Flucht, Abstand halten, Verstärkung rufen, Geräusche untersuchen | implementiert |
| Gegnertypen Wegelagerer + Grauwolf, Spawner mit Distanz-Aktivierung | implementiert |
| Tag-Nacht-Zyklus, regionales Wetter, Regionen, dynamischer Himmel | implementiert |
| NPC-Tagesabläufe, Simulations-LOD, Dorfbewohner mit Rollen | implementiert |
| Prozedurale, begehbare Gebäude + organischer Dorfgenerator | implementiert (Blockout-Optik) |
| Region-Generator (Heightmap, Fluss, See, Straßen, Layer, Wald-Dichte) | implementiert, hier getestet |
| Editor-Skripte: Landscape-Material, Region aufbauen | implementiert, im Editor zu testen |
| Eigene Assets: 20 PBR-Texturensets, 33 Modelle (Bäume, Büsche, Felsen, Requisiten, Waffen), Vegetationsverteilung | implementiert (prozedural generiert, im Repo unter `SourceArt/`) |
| Import-Pipeline: Materialien (UV, Blattwerk, triplanar), Landschaftsmaterial mit Texturen, Vegetationszellen | implementiert, im Editor zu testen |
| Inventar, Loot, Level/XP, Klassen, Quests, Dialoge, Speichern, UMG-UI | geplant (Phasen 5–8) |

**Wichtig:** Dieses Repository wurde in einer Linux-Umgebung ohne Unreal Engine erstellt. Der C++-Code ist
gegen die UE-5.6-API geschrieben und statisch geprüft, **aber noch nicht kompiliert**. Der erste Schritt auf
einem Windows-Rechner ist daher der Build (siehe unten); Compiler-Meldungen bitte zurückmelden.

## Schnellstart

Voraussetzungen: Windows 10/11, Unreal Engine **5.6** (5.5+ sollte funktionieren), Visual Studio 2022
mit „Game development with C++“, Git LFS, Python 3.10+ mit `numpy` und `Pillow` (nur für den Weltgenerator).

```bash
git lfs install
```

```bash
python Tools/WorldGen/generate_world.py --size 8129 --meters-per-px 2 --seed 7
```

1. `AncientRealms.uproject` → Rechtsklick → *Generate Visual Studio project files*.
2. Projekt in Visual Studio (Konfiguration *Development Editor*) bauen und den Editor starten.
3. Region aufbauen: siehe [Docs/WorldSetup.md](Docs/WorldSetup.md) (≈ 15 Minuten, größtenteils automatisiert).
4. Schneller Test ohne Landscape: ebenfalls in WorldSetup.md, Abschnitt „Schnelltest“.

## Steuerung

| Aktion | Tastatur/Maus | Gamepad |
|---|---|---|
| Bewegen / Kamera | WASD / Maus | linker / rechter Stick |
| Zoom | Mausrad | Steuerkreuz hoch/runter |
| Sprinten (Ausdauer) | Shift halten | linker Stick drücken |
| Springen | Leertaste | A |
| Angriff (Combo durch erneutes Drücken) | linke Maustaste | X |
| Blocken (Seitwärts-/Rückwärtsgehen) | rechte Maustaste halten | LT |
| Ausweichen | Alt oder C | B |
| Kampfserien 1–4 | 1–4 | RB, RT, LB, Steuerkreuz rechts |
| Interagieren (Türen, Bewohner) | E | Y |

## Eigene Assets

![Element-Waffen](Docs/Images/weapons_elemental.png)

*32 verzierte Element-Waffen (Einhand-/Zweihandschwert, Dolch, Axt, Streitkolben, Stab, Bogen, Schild) in den
Ausprägungen Feuer (geflammte Klingen, Glutkern, Gold), Eis (Kristallsplitter, leuchtende Schneiden, Silber),
Gift (Widerhaken, Giftzähne, grünes Leuchten) und Magie (Halbmond-Parierstangen, Ringe, violettes Leuchten).
Leuchtteile nutzen das pulsierende Material `M_AR_Emissive`.*

![Generierte Modelle](Docs/Images/assets_preview.png)

Alle Texturen und Modelle sind **originale, prozedural erzeugte Inhalte** (`Tools/AssetGen`, nur numpy/Pillow) –
es werden keine Dateien aus anderen Spielen verwendet. Sie liegen fertig in `SourceArt/` und lassen sich
jederzeit neu erzeugen:

```bash
python Tools/AssetGen/textures.py
```

```bash
python Tools/AssetGen/meshes.py
```

Import in Unreal: `Tools/Unreal/ar_import_assets.py` (siehe [WorldSetup.md](Docs/WorldSetup.md), Schritt 2).
Gebäude, Straßen, Marktplatz und die Waffen der Figuren verwenden die importierten Materialien/Modelle automatisch;
ohne Import bleibt die Graybox-Optik aktiv. Figuren selbst (Skelett + Animationen) sind noch Platzhalter – dafür ist
das kostenlose Unreal-Mannequin mit dem „Game Animation Sample“ von Epic vorgesehen.

## Dokumentation

- [Docs/TechnicalPlan.md](Docs/TechnicalPlan.md) – technischer Projektplan: Umgebungsanalyse, Architektur, Systeme, Welt, Performance, Roadmap
- [Docs/WorldSetup.md](Docs/WorldSetup.md) – Region im Editor aufbauen (Landscape, Material, Dorf, Gegner, Navigation, PCG)
- [Docs/Decisions.md](Docs/Decisions.md) – technische Entscheidungen (ADR-Log)

## Verzeichnisstruktur

```
AncientRealms.uproject
Config/                 Engine-, Spiel-, Input- und Skalierungs-Konfiguration
Source/
  ARCore/               Gameplay-Tags, Interfaces, Teams, Nachrichten-Subsystem
  ARAbilities/          GAS: Attribute, Schadensmodell, Effekte, ASC, Ability-Basis, Ability-Sets
  ARCombat/             Angriffsschritte, Combos, Kampfserien, Projektile, Ausweichen, Blocken
  ARInteraction/        Interaktionskomponente, Türen
  ARCharacter/          Charakter-Basis, Spieler, Bewegung, Kamera, Input, AnimInstance
  ARAI/                 Gegner-Archetypen, KI-Controller, Behavior-Tree-Knoten, Spawner
  ARWorld/              Uhrzeit, Wetter, Regionen, Himmel
  ARNPC/                Tagesabläufe, Ankerpunkte, Bewohner, Simulations-LOD
  ARSettlement/         prozedurale Gebäude, Dorfplaner und -generator
  AncientRealms/        GameMode, PlayerController, HUD (primäres Spielmodul)
SourceArt/              generierte Texturen (PNG) und Modelle (glTF)
Tools/
  WorldGen/             Python-Regionengenerator (Heightmap, Layer, Layout, Vegetation)
  AssetGen/             Python-Asset-Generator (Texturen, Modelle, Vorschau)
  Unreal/               Editor-Python-Skripte (Import, Materialien, Region aufbauen)
Docs/
```

## Tests

Automatisierte Tests (Session Frontend → Automation, Filter `AncientRealms`):
Schadensmodell, Team-Haltungen, Kampfserien-Mathematik, Fertigkeitsränge, Tageszeit-Phasen,
Wettertabellen/regionale Regeln, NPC-Tagesplan-Auflösung, Dorfplaner (Überlappung, Pflichtgebäude, Determinismus).

```bash
UnrealEditor-Cmd.exe AncientRealms.uproject -ExecCmds="Automation RunTests AncientRealms; Quit" -unattended -nullrhi
```
