# Phase 2 – Amp & Cab: Design

Stand 13.12.2026. Gehört zu `docs/superpowers/specs/2026-12-13-strata-1.0-design.md` (Abschnitt Phase 2).

## Warum

Der Prototyp-Amp (drei tanh-Stufen mit sehr hoher fester Verstärkung) verdeckt den DI-Enhancer:
Direkt hinter FX1 unterscheiden sich die Ziel-Pickups um 4–13 dB, hinter dem Amp nur noch um höchstens
1,2 dB (gemessen mit `strata-render` und dem Demo-Riff). Deshalb hört man beim Wechsel des Ziel-Pickups
nichts. Phase 2 ersetzt den Amp durch echte Amp-Captures (Neural Amp Modeler, „NAM“) und die Box durch
echte Impulsantworten (IRs). Damit klingt die Kette wie ein echtes Rig, und Änderungen in FX1 werden so
hörbar, wie sie es vor einem echten Verstärker wären.

## Ziele

1. Der Amp-Slot spielt `.nam`-Dateien (Format 0.5–0.7, darunter A2 als „SlimmableContainer“) klanglich
   identisch zur Referenz-Laufzeit, ohne Allokation oder Sperre im Audio-Thread.
2. Modellwechsel ohne Klick und ohne Aussetzer: Laden im Hintergrund, Überblendung im Audio-Thread.
3. Pegel wie im NAM-Ökosystem üblich: Eingang optional kalibriert, Ausgang auf −18 dB normalisiert.
4. Cab mit zwei IR-Slots, IRs beliebiger Abtastrate und bis 1 s Länge, ohne Latenz.
5. Captures mit eingebauter Box („full-rig“) schalten die Cab-Stufe sichtbar ab; der Nutzer kann das
   überstimmen.
6. Projekte bleiben vollständig: Capture und IRs werden im Plugin-Zustand gespeichert.
7. Messbar: Der Wechsel des Ziel-Pickups ändert das Spektrum hinter Amp und Box deutlich stärker als mit
   dem Prototyp-Amp (gleiche Messung wie im Fehlerbefund).

## Nicht-Ziele (Phase 2)

- Eigene Amps mit echten Reglern (parametrische Captures). Das braucht einen echten Verstärker, Reamp-Box,
  Loadbox und eine Trainings-Umgebung; eigener Plan, sobald das geklärt ist.
- Anmeldung und Download über die TONE3000-API im Plugin (vorher Klärung mit TONE3000).
- Neues Noise-Gate, Doubler, neue Pedale (Phase 3).
- Mitliefern von Captures aus dem TONE3000-Katalog.

## Anti-Ziele

- Höhere Latenz bei 48 kHz (bleibt 0 Samples).
- Ein Projekt, das nach dem Neuladen anders klingt, weil eine Datei fehlt.
- Knöpfe, die so tun, als wären sie die echten Regler des gecapturten Verstärkers.

## Rahmen

- AGPLv3; nur MIT/BSD/Apache/GPL-kompatible Bausteine, feste Versionen über CMake FetchContent.
- Kette bleibt FX1 → FX2 → Amp → Cab → EQ → FX3, Steuerraster 16 Samples, Engine ohne JUCE.
- Fremde Captures und IRs nie ins Repo, außer mit nachgewiesener Lizenz CC0 oder CC BY (mit Credits).
- Testmodelle für CI sind selbst erzeugte, kleine `.nam`-Dateien (zufällige Gewichte, MIT).

## Ansätze

| Ansatz | Was | Vorteil | Nachteil |
|---|---|---|---|
| **A – NAM-Player (gewählt)** | Fertige NAM-Laufzeit im Amp-Slot, eigene Klangregelung danach, Cab mit IRs | sofort echte Amp-Klänge, Lewins 5 Captures laufen direkt, bewährter Code | Regler sind nur EQ danach; Gain ist Vorverstärkung, nicht der echte Gain-Regler |
| B – Grey-Box-Amp jetzt | neuronale Vor- und Endstufe plus nachgebaute Klangregelung | echte Regler | Forschung, braucht Messdaten eines echten Amps, Monate |
| C – parametrisch trainieren jetzt | ein Netz lernt alle Reglerstellungen (Konditionierung) | Regler wie Neural DSP | braucht echten Amp, ~60 Messstellungen, Trainings-PC-Setup; Formate experimentell |

A ist Voraussetzung für B und C (dieselbe Laufzeit, derselbe Slot) und löst Lewins Problem sofort.

## Design

### Amp-Slot

- **Modellwahl:** Das Auswahlfeld zeigt zuerst die Captures (aus den Capture-Ordnern, Name aus den
  Metadaten), dann die drei Prototyp-Amps (bleiben bis Phase 4 zum A/B-Vergleich). Parameter `amp_model`
  bekommt den Eintrag „Capture“; welches Capture, steht im Zustand (nicht automatisierbar).
- **Laufzeit:** NeuralAmpModelerCore **v0.6.2** (MIT, Tag vom 11.12.2026) direkt, über CMake FetchContent
  mit festem Tag; Eigen und AudioDSPTools in den Versionen, die der Tag als Submodule festlegt.
  Grund: v0.6.2 liest `.nam`-Versionen 0.5.0 bis 0.7.0 (`NAM/get_dsp.h`) und enthält den A2-Container
  (`NAM/container.h`, `NAM/wavenet/slimmable.h`). NeuralAudio v0.1.3 (MIT) wäre bei Standard-Architekturen
  schneller, bindet aber eine ältere Kernversion ein (Commit `896c5f1`, Stand v0.5.4 + 6 Commits) und
  schickt nicht-standardisierte A2-Modelle ohnehin an den NAM-Kern. Rückfallebene: Verfehlt die
  CPU-Messung das Ziel (siehe Abnahme), wird NeuralAudio für die Standard-Architekturen nachgerüstet;
  die Schnittstelle des Amp-Slots kapselt die Laufzeit, damit der Tausch nur eine Datei betrifft.
- **Laden:** Hintergrund-Thread liest und prüft die Datei, baut das Modell, setzt die Qualität, wärmt es
  vor (Reset mit Host-Rate und Blockgröße). Übergabe an den Audio-Thread ohne Sperre; dort 20 ms
  Überblendung alt → neu. Das alte Modell gibt der Hintergrund-Thread frei, nie der Audio-Thread.
- **Qualität:** „Voll“ / „Leicht“ (A2 Full / Lite). Standard „Voll“. Umschalten = neues Modell bauen
  und überblenden (kein Umschalten am laufenden Modell).
- **Mono:** ein Netz auf Kanal 1, Kanal 2 wird kopiert (wie FX1).
- **Pegel:** Gain-Regler = Vorverstärkung ins Modell, ±20 dB, 50 % = 0 dB. Eingangskalibrierung nur,
  wenn das Capture `input_level_dbu` trägt und der Nutzer sie einschaltet (Einstellung „Interface-Pegel
  bei 0 dBFS“, Standard 12 dBu). Ausgang „normalisiert“: Verstärkung −18 dB − `loudness`.
- **Regler danach:** Bass Low-Shelf 150 Hz, Mid Peak 425 Hz (Q 0,7 Anhebung / 1,5 Absenkung), Treble
  High-Shelf 1,8 kHz (wie das offizielle NAM-Plugin), Presence High-Shelf 4 kHz, Master = Ausgangspegel.
  Die UI sagt ehrlich: „Klangregelung nach dem Amp“.
- **Abtastrate:** Das Netz läuft mit seiner Trainingsrate (meist 48 kHz). Andere Host-Raten werden
  umgerechnet; die zusätzliche Latenz meldet das Plugin dem Host. Bei 48 kHz bleibt sie 0.
- **Box im Capture:** `gear_type` ∈ {`full-rig`, `amp-cab`, `amp_cab`, `amp_pedal_cab`} → Cab-Stufe wird
  übersprungen; Cab-Seite zeigt „Box im Capture enthalten“ und einen Schalter „Box trotzdem nutzen“.
- **Ohne Capture:** Amp-Stufe lässt das Signal unverändert durch, die Seite zeigt „Kein Capture geladen“.

### Cab-Slot

- Zwei IR-Slots A und B, je: Quelle (Werkskurve oder eigene Datei), An/Aus, Pegel, Pan, Verzögerung
  0–1 ms (Mikrofon-Laufzeit), Phase umkehren. Danach die bisherigen Filter (Low Cut, High Cut, Mic Edge,
  Room, Level, Mix).
- IR-Dateien: WAV/AIFF beliebiger Rate, mono oder stereo (→ Mitte), beim Laden auf die Host-Rate
  umgerechnet, auf 1 s gekürzt (mit kurzer Ausblendung), Pegel normalisiert. Laden im Hintergrund.
- Faltung ohne Latenz: FFTConvolver (HiFi-LoFi, MIT, Stand 2017, ohne Abhängigkeiten), Klasse
  `TwoStageFFTConvolver` (kurzer Kopfblock, langer Schwanzblock). Laut Header gibt jeder Aufruf das
  gefaltete Signal sofort aus und allokiert nur in `init()`; `init()` läuft deshalb im Hintergrund-Thread,
  der fertige Falter wird wie das NAM-Modell ohne Sperre übergeben und überblendet. Blockgrößen legt die
  CPU-Messung fest. `juce::dsp::Convolution` scheidet aus, weil die Engine ohne JUCE bleibt.
- Werks-IRs: die drei Prototyp-Kurven bleiben; dazu CC0-IRs, wenn die Lizenz an der Primärquelle belegt ist.

### Engine

- Die Engine verarbeitet heute alle Stufen gemeinsam in Häppchen von 16 Samples. Ein NAM-Netz rechnet in
  größeren Blöcken effizienter. Erst messen (NAM in 16er-Häppchen gegen ganzen Block auf dem Test-PC);
  liegt der Mehraufwand über 25 %, verarbeitet die Engine stufenweise (jede Stufe den ganzen Block, die
  Steuerwerte weiter im 16er-Raster). Die Golden-Tests sichern ab, dass sich am Klang nichts ändert.

### Zustand

- Zustand `STRATA` Version 2: Capture als eingebetteter Dateiinhalt (JSON-Text, ~300 KB) plus Dateiname,
  Qualität, Kalibrierung, „Box trotzdem nutzen“; IR-Slots als eingebettete Samples plus Name.
- Version-1-Zustände laden weiter (Prototyp-Amp, eine Nutzer-IR in Slot A).

### Oberfläche

- Amp-Seite: Auswahlfeld (Captures, dann Prototyp-Amps), Knopf „CAPTURE LADEN“, Zeile mit Name, Typ
  („Amp“ / „Amp + Box“), Qualität Voll/Leicht; Regler Gain, Bass, Mid, Treble, Presence, Master.
- Cab-Seite: zwei Slot-Zeilen (Quelle, Laden, An/Aus, Pegel, Pan, Verzögerung, Phase), darunter die
  bisherigen Filter; Hinweis bei „Box im Capture“.
- Einstellungen: Capture-Ordner (Standard `Dokumente\Strata\Captures`), Eingangskalibrierung.
- Vor „fertig“: ui-consistency-Checkliste und Impeccable-Kritik.

## Abnahme

- Null-Test: Lewins Captures und das CI-Testmodell klingen in Strata wie in der Referenz-Laufzeit
  (Abweichung < −80 dB bei 48 kHz).
- Kein `new`/`delete` im Audio-Thread (Zähler im Test), auch beim Modell- und IR-Wechsel.
- Modellwechsel unter Last: kein Klick über −40 dBFS, keine NaN.
- 44,1 / 88,2 / 96 kHz: gemeldete Latenz = gemessene Latenz; Klang wie bei 48 kHz (Toleranz im Plan).
- FX1-Hörbarkeit: Messung wie im Fehlerbefund, Ergebnis im Bericht.
- CPU auf dem Test-PC (i3-9100): Amp + Cab unter 10 % eines Kerns bei 48 kHz, 128 Samples Puffer.
- pluginval Stufe 5, Golden-Tests unverändert grün, CI grün.
- Nur Lewin kann prüfen: Klang und Spielgefühl in Cubase 15 mit Focusrite, A/B gegen seine Neural-DSP-Suites.

## Dem Umsetzer überlassen

Klassennamen, Dateiaufteilung, genaue Normalisierung der IRs, Aussehen innerhalb der bestehenden
Oberflächen-Regeln.
