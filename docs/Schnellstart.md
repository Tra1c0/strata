# Strata – Schnellstart (Stand Phase 4)

Strata ist ein Gitarren-Rig mit der festen Kette **FX 1 → FX 2 → AMP → CAB → EQ → FX 3**.
Dieser Stand baut den Klang des Prototyps 0.2 auf einer neuen Grundlage (JUCE 9) nach. Der neue
Seit Phase 1 gibt es den DI-Enhancer, seit Phase 2 spielt der Amp-Slot NAM-Captures und die Cab-Sektion
hat zwei IR-Slots für lange IRs. Phase 3 bringt Kompressor, ein drittes Drive-Pedal, das
CHUG-Band im EQ und einen Doubler.

## Installieren

- **Installer (ab Phase 4):** `Strata-Setup-<Version>.exe` aus dem CI-Artefakt „Strata-Setup“ starten.
  Er installiert das VST3 nach `C:\Program Files\Common Files\VST3` und die App nach
  `C:\Program Files\Strata` (beides abwählbar). Ein Prototyp 0.2 wird zu `Strata-0.2.vst3` umbenannt,
  ein älterer Build landet in `%LOCALAPPDATA%\Strata\Backups`. Deinstallieren über die
  Windows-Einstellungen. Der Installer ist nicht signiert: Windows SmartScreen fragt nach
  („Weitere Informationen“ → „Trotzdem ausführen“).
- **VST3 mit Skript:** im entpackten Download `Strata-installieren.cmd` doppelklicken und die
  Administratorfrage bestätigen (DAW vorher schließen). Ein vorhandener Prototyp 0.2 heißt danach
  `Strata-0.2.vst3` und bleibt zum Vergleich; ältere Builds landen in `%LOCALAPPDATA%\Strata\Backups`.
- **VST3 von Hand:** den ganzen Ordner `Strata.vst3` nach `C:\Program Files\Common Files\VST3` kopieren und in
  der DAW neu scannen. Strata als Insert auf eine Mono-Gitarrenspur legen, Monitoring der Spur einschalten.
- **Standalone:** `Strata.exe` starten.

## Standalone: Audio einrichten

1. **AUDIO SET** (oben rechts) öffnet die Audio-Einstellungen. Treibertyp **ASIO** wählen, dann den
   Treiber des Interfaces, den Instrumenteneingang und die Ausgänge. 48 kHz und 128 Samples Puffer sind
   ein guter Start; bei Knacksern 256.
2. Beim ersten Start meldet die App „Audio input is muted to avoid feedback loop“. Das schützt vor
   Rückkopplung über ein eingebautes Mikrofon. Mit Kopfhörern oder Monitoren am Interface über
   **Settings…** den Haken bei „Mute audio input“ entfernen. Die App merkt sich das.
3. Ohne Gitarre: **DEMO** in der Fußleiste spielt ein eingebautes Riff durch die Kette.

## Bedienung

- Reiter oben wählen die Sektion. **Rechtsklick auf einen Reiter** schaltet die Sektion ein oder aus,
  ebenso das Power-Symbol neben dem Titel. Ausgeschaltete Sektionen sind gedimmt.
- Regler: senkrecht ziehen, **Shift** für feine Schritte, Mausrad, **Doppelklick** = Standardwert.
  Mit der Tab-Taste lassen sich Regler auswählen und mit den Pfeiltasten verstellen.
- Wer mit der Maus auf einem Regler verweilt, bekommt eine kurze Erklärung.
- **Klick auf den Presetnamen** öffnet den Preset-Explorer: Suche, die sieben Werksklänge und eigene
  Presets aus `Dokumente\Strata Presets` (Unterordner = Kategorien). Ein Klick lädt sofort, die
  Pfeiltasten blättern mit Vorhören. **SAVE AS** speichert (`Ordner/Name` legt eine Kategorie an),
  **DELETE** schiebt eine Datei in den Papierkorb, Esc oder **CLOSE** schließt.
- Pfeile am Presetnamen blättern durch Werks- und eigene Presets, der Stern zeigt Änderungen.
  Ordner lädt, Diskette speichert einen Klang als `.strata`-Datei (inklusive Capture und IRs).
  `.strata`-Dateien des Prototyps 0.2 lassen sich nicht laden (anderes Format).
- **A / B** sind zwei Vergleichsspeicher, **COPY** kopiert den aktiven auf den anderen.
- **TUNER** zeigt Note, Frequenz und Cent in der Fußleiste.
- **BYPASS** schickt das Eingangssignal unverändert zum Ausgang.

## Amp-Captures laden (ab Phase 2)

- Auf der AMP-Seite **LOAD CAPTURE** → „Load capture...“ und eine `.nam`-Datei wählen (Neural Amp
  Modeler). Das Amp-Modell springt auf „Capture“. Die drei Prototyp-Amps bleiben im Auswahlfeld.
- Gain = Pegel ins Capture (±20 dB, Mitte = unverändert). Bass, Mid, Treble, Presence und Master wirken
  **nach** dem Amp, nicht wie die echten Regler des gecaptureten Verstärkers.
- Captures mit eingebauter Box („full-rig“): die CAB-Stufe wird übersprungen. **EXTRA CAB** auf der
  CAB-Seite schaltet sie trotzdem dazu.
- Im Menü: Qualität Full / Lite (nur A2-Captures mit beiden Größen), Eingangskalibrierung und der Pegel
  deines Interfaces bei 0 dBFS (in dBu, steht im Datenblatt).
- Das Capture wird im Projekt gespeichert. Das Projekt klingt auch dann gleich, wenn die Datei fehlt.
- Captures von TONE3000 und anderen Seiten lädst du selbst; Strata liefert keine fremden Captures mit.
  Bei anderer Abtastrate als der des Captures rechnet Strata um und meldet die Latenz an die DAW.

## Eigene IRs und zwei Slots (ab Phase 2)

- Die CAB-Seite hat unten drei Ansichten: **FILTERS** (Low Cut, High Cut, Mic Edge, Room, Pegel, Mix –
  wirken nach beiden Slots), **SLOT A** und **SLOT B**.
- Pro Slot: Pegel, Pan, Verzögerung (0–1 ms, wie ein weiter entferntes Mikrofon), Phase umkehren, an/aus.
  Slot A nimmt das Lautsprechermodell links, Slot B hat ein eigenes Auswahlfeld. Ab Werk spielt nur Slot A.
- **LOAD IR** lädt eine eigene IR in den gerade gezeigten Slot: WAV, AIFF oder FLAC, mono oder stereo,
  jede Abtastrate. Strata rechnet auf die Projektrate um und nutzt die erste Sekunde. Die Faltung hat
  keine Latenz. **REMOVE IR** entfernt sie wieder.
- Beide IRs werden im Projekt gespeichert.
- Zwei Mikrofone an derselben Box: A und B mit je einer IR, bei B die Verzögerung oder Phase anpassen,
  bis der Klang voll statt hohl wird.

## Kompressor, Drive, Chug, Doubler (ab Phase 3)

- **FX 2** hat unten zwei Ansichten. **GATE & DRIVE**: Gate, Pedal und Boost wie bisher, dazu
  **KEY GUITAR / KEY DI**: wonach das Gate öffnet (Gitarreneingang oder angereichertes DI).
  **COMPRESSOR**: Threshold, Ratio, Attack, Release, Pegel und **COMP ON**. Der Kompressor sitzt vor dem
  Gate und regelt beide Kanäle gemeinsam.
- Im Pedal-Auswahlfeld gibt es **Jade drive**: Mittenbuckel-Overdrive vor dem Amp, der tiefe Frequenzen
  vor der Verzerrung absenkt. Drive, Tone und Level wirken wie bei den anderen Pedalen.
- **EQ**: Ansicht **CHUG**. Tiefe (0–12 dB) und Frequenz (60–250 Hz) eines Bands, das nur bei lauten
  tiefen Anschlägen absenkt. Palm Mutes bleiben straff, leise Passagen behalten ihren Bass.
- **FX 3**: Ansicht **DOUBLER**. Spielt rechts eine leicht verzögerte, schwankende zweite Spur dazu
  (Menge 0–100 %, Abstand 5–30 ms). Bei DI SOLO ist er aus.

## Rückgängig und Transpose (ab Phase 4)

- **Pfeile links neben dem Presetnamen** oder **Strg+Z / Strg+Y** (auch Strg+Umschalt+Z): letzten
  Schritt zurücknehmen oder wiederholen. Ein Schritt ist ein fertiger Regler-Zug, ein Klick oder ein
  Preset-, Programm- oder A/B-Wechsel. Geladene Captures und IRs gehören nicht dazu. In manchen DAWs
  fängt die DAW die Tastenkürzel ab; die Pfeile gehen immer.
- **Auswahlfeld rechts neben COPY** (zeigt „0 st“): verschiebt die Gitarre um −12 bis +12 Halbtöne,
  vor der ganzen Kette. Solange es nicht auf 0 steht, kommt etwa 25 ms Verzögerung dazu (15–45 ms) und
  tiefe Töne können leicht schweben. Zum Üben in anderer Stimmung gedacht, nicht als Ersatz für echtes
  Runterstimmen bei Aufnahmen.

## MIDI Learn und Metronom (ab Phase 4)

- **Rechtsklick auf einen Regler, Schalter oder ein Auswahlfeld** → „MIDI learn“, dann am
  Controller (Fußleiste, Expression-Pedal, Drehregler) bewegen. Die Fußleiste zeigt währenddessen
  „MIDI LEARN“. Ein Controller (CC) steuert genau einen Parameter. Im selben Menü: „Forget MIDI CC …“
  und „Forget all MIDI assignments“. Schalter springen bei CC-Werten über 63 auf an.
- Standalone: MIDI-Eingang in **AUDIO SET** aktivieren. In der DAW den MIDI-Ausgang des Controllers auf
  die Strata-Spur leiten.
- Zuordnungen gehören zum Projekt bzw. zur App-Sitzung. Presets und A/B ändern sie nicht.
- **CLICK** (oben) schaltet das Metronom ein, der Knopf zeigt dann das Tempo. **Rechtsklick**: Tempo
  (40–240 BPM) und Lautstärke. In der DAW folgt es dem Songtempo und, wenn die DAW läuft, ihren
  Taktschlägen (erster Schlag im Takt höher).

## Grenzen dieses Stands

- Klang identisch mit dem Prototyp 0.2 (automatisch verglichen), also noch ohne echten Pickup-Bezug.
- Parameter-Automation wirkt pro Audioblock mit 16-Sample-Glättung (der Prototyp teilte Blöcke an
  Automationspunkten).
- Getestet automatisch (Tests, pluginval Stufe 5) und mit einem Start der Standalone-App. Test mit
  Gitarre, Interface und DAW steht aus.
