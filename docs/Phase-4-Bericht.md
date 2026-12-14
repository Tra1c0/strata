# Phase 4 – Bericht

Stand: 14.12.2026, Version 0.4.0. Ziel aus dem 1.0-Entwurf: Preset-Explorer, Undo/Redo, MIDI Learn,
Transpose, Metronom, Installer.

## Umgesetzt

| Funktion | Kern | Geprüft (Tests `[phase4]`) |
|---|---|---|
| Undo/Redo | `core/History.h`: Schnappschüsse aller Parameterwerte, ein Schritt pro fertiger Geste, Programm-, Preset- und A/B-Wechsel, max. 200 Schritte | Grenzen, Redo-Verlust nach neuer Änderung, Prozessor-Undo von Reglern und Programmen, Projekt lädt ohne Schritte |
| Transpose | `core/PitchShifter.h`: Delay-Line mit zwei Abgriffen, sin²-Überblendung, Spleiß-Position per Korrelation (Suche 16 ms) | Tonhöhe bei −12, −5, 0, +7 Halbtönen auf 1 % genau (stärkste Frequenz, 220-Hz-Sinus); 0 st bitgenau unverändert |
| MIDI Learn | CC → Parameter im Prozessor, Rechtsklick-Menü an jedem gebundenen Bedienelement | Zuweisung, Schalter über/unter 64, eins-zu-eins, Vergessen, Speichern im Projekt, Presets behalten Zuweisungen |
| Metronom | `core/Metronom.h`, nach der Kette; folgt Tempo und Taktschlägen des Hosts | Klicks bei 120 BPM auf ±1 Sample; Host-synchron ab Schlag 3,5 → nächster Schlag nach 12 000 Samples |
| Preset-Explorer | `plugin/PresetLibrary`, `ui/PresetBrowser` | Liste, Kategorien, Suche, Laden, Speichern, kaputte Datei wird abgelehnt |
| Installer | `tools/installer/Strata.iss` (Inno Setup 6) | CI: bauen, still installieren, beide Ziele prüfen, deinstallieren |

## Bekannte Grenzen

- Transpose: Der naive Delay-Line-Shifter lag 3–9 % neben der Zieltonhöhe (Seitenbänder durch die
  Überblendung); erst die korrelierten Spleiße brachten 1 %. Er verzögert um etwa 15–45 ms und tiefe
  Töne können schweben. Für Aufnahmen ist echtes Runterstimmen besser.
- Undo umfasst Parameter, nicht geladene Captures oder IRs.
- MIDI: nur Control Change, kein Program Change, keine Kanalfilterung.
- Installer ist nicht signiert (SmartScreen-Abfrage).
- Kein Test mit Gitarre, DAW und MIDI-Controller in dieser Phase.
