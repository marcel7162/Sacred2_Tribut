# Technische Entscheidungen (ADR-Log)

Kurzform: Kontext → Entscheidung → Konsequenz. Neue Einträge unten anfügen.

### ADR-001 – Zehn Laufzeitmodule statt eines Spielmoduls
Masterplan fordert klare Trennung und keine harten Abhängigkeiten. → Module nach Verantwortung
(Core, Abilities, Combat, Interaction, Character, AI, World, NPC, Settlement, primäres Spielmodul),
Abhängigkeiten nur „nach unten“, Kommunikation über Interfaces/Tags/Subsysteme. → Mehr Build.cs-Pflege,
dafür isoliert testbare Systeme und erzwungene Architekturgrenzen durch den Linker.
Inventar, Items, Progression, Quest, UI, Audio, SaveSystem werden als eigene Module angelegt, sobald sie
implementiert werden – keine leeren Platzhaltermodule.

### ADR-002 – ASC auf dem Charakter, Einzelspieler zuerst
Kein Mehrspieler im Masterplan. → `UAbilitySystemComponent` am Charakter (nicht PlayerState), keine
Attribut-Replikation, Ressourcen-Regeneration per Timer und `ApplyModToAttribute`. → Einfacher, schneller;
ein späterer Mehrspieler-Umbau beträfe `AARCharacterBase` und die Attribute-Sets.

### ADR-003 – Kosten und Abklingzeiten als Daten auf der Ability statt GE-Assets
Kampfserien haben dynamische Kosten/Abklingzeiten (Summe ihrer Fertigkeiten). → `UARGameplayAbility`
berechnet Kosten (`GetManaCost`/`GetStaminaCost`) und wendet einen generischen `UARCooldownEffect` mit
SetByCaller-Dauer und dynamischem Cooldown-Tag an. → Eine Cooldown-Klasse für alle Fähigkeiten, keine
Asset-Explosion; GAS-Abfragen (`CheckCooldown`, Restzeit im HUD) funktionieren unverändert.

### ADR-004 – Ein Angriffsschritt-Datentyp für alles
Basisangriffe, Fertigkeiten, Kampfserien und Gegnerangriffe teilen sich `FARAttackStep`; Treffer und Schaden
laufen ausschließlich über `UARCombatLibrary::ApplyStepToTarget`. → Kein doppelter Kampfcode; neue
Angriffsformen = eine neue `EARAttackShape`.

### ADR-005 – Daten-Timing statt Anim-Notify-Timing
Ohne Animationen muss der Kampf spielbar sein; mit Animationen soll er nicht anders funktionieren. →
`HitTime`/`Duration` im Schritt bestimmen den Ablauf, Montages sind rein visuell. → Balancing unabhängig von
Animationsdateien; Animatoren richten Montages am Datentiming aus.

### ADR-006 – Laufzeit-Defaults statt fehlender Assets
Repository wird ohne Editor erstellt. → `UARCombatDefaults`, `UAREnemyDefaults`, `UARInputConfig::CreateDefault`,
Rollen-Tagespläne, Laufzeit-Behavior-Tree. Alles sind Objekte derselben Klassen, die Designer als Assets
anlegen; zugewiesene Assets haben immer Vorrang. → Projekt ist sofort spielbar; Defaults dienen später als
Referenz/Testdaten.

### ADR-007 – Behavior Tree aus C++-Knoten, optional zur Laufzeit gebaut
Masterplan fordert Behavior Trees; Assets sind hier nicht erzeugbar. → Eigene Knoten (Service, Tasks) plus
konfigurierbare Engine-Knoten; `UARAIBehaviorLibrary` setzt pro Archetyp einen Baum zusammen und cached ihn.
Archetypen können einen autorisierten Baum referenzieren. → Volle BT-Debugging-Unterstützung, gleiche Knoten im
Editor nutzbar.

### ADR-008 – Weltgenerator außerhalb der Engine (Python)
Heightmaps, Flüsse und Straßen sollen reproduzierbar, versionierbar und ohne Editor iterierbar sein. →
`Tools/WorldGen` erzeugt Heightmap/Layer/Layout; Editor-Skripte setzen die Welt zusammen. → Seeds statt
Binärdateien im Repository; Landscape-Import bleibt ein dokumentierter manueller Schritt (Editor-API ist dafür
nicht stabil skriptbar).

### ADR-009 – Prozedurale Gebäude als ISM-Blockout mit finalen Proportionen
Begehbare Gebäude mit Innenräumen sind Pflicht; Art-Assets fehlen. → `AARProceduralBuilding` baut Wände mit
echten Öffnungen, Geschosse, Treppen, Dächer, Möbel aus instanzierten Boxen. Kollision und Navigation sind
bereits korrekt. → Phase 3b ersetzt nur Meshes/Materialien.

### ADR-010 – Simulations-LOD für NPCs
Große NPC-Mengen dürfen keine volle KI kosten. → Drei Stufen (voll/reduziert/ruhend) nach Distanz, gesteuert von
einem Weltsubsystem mit 2-Hz-Takt; Tagesplanzustand läuft in allen Stufen weiter. → Bewohner stehen beim
Annähern an plausiblen Orten; Kosten skalieren mit nahen statt allen NPCs.

### ADR-011 – Eigene, prozedural erzeugte Assets statt extrahierter Spieldateien
Es werden Assets benötigt; das Extrahieren aus dem Originalspiel wäre eine Urheberrechtsverletzung und ist
im Masterplan ausgeschlossen. → Python-Generatoren erzeugen Texturen (FFT-Rauschen, Voronoi) und Modelle
(glTF) reproduzierbar per Seed; Unreal importiert sie per Skript. Ergebnisse liegen unter `SourceArt/` (normale Git-Dateien; LFS nur für .uasset/.umap).
→ Rechtlich sauber, sofort nutzbar, beliebig variierbar; künstlerische Spitzenqualität erfordert später
handgefertigte oder lizenzierte Assets (Fab/Megascans), die dieselben Materialslots verwenden.
