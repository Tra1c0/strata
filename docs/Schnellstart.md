# Strata – Schnellstart (Stand Phase 2, Teil A)

Strata ist ein Gitarren-Rig mit der festen Kette **FX 1 → FX 2 → AMP → CAB → EQ → FX 3**.
Dieser Stand baut den Klang des Prototyps 0.2 auf einer neuen Grundlage (JUCE 9) nach. Der neue
Seit Phase 1 gibt es den DI-Enhancer, seit Phase 2 spielt der Amp-Slot NAM-Captures. Zwei IR-Slots und
lange IRs in der Cab-Sektion folgen in Phase 2, Teil B.

## Installieren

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
- Pfeile am Presetnamen blättern durch sieben Werksklänge, der Stern zeigt Änderungen.
  Ordner lädt, Diskette speichert einen Klang als `.strata`-Datei (inklusive geladener IR).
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

## Grenzen dieses Stands

- Klang identisch mit dem Prototyp 0.2 (automatisch verglichen), also noch ohne echten Pickup-Bezug.
- Parameter-Automation wirkt pro Audioblock mit 16-Sample-Glättung (der Prototyp teilte Blöcke an
  Automationspunkten).
- Getestet automatisch (Tests, pluginval Stufe 5) und mit einem Start der Standalone-App. Test mit
  Gitarre, Interface und DAW steht aus.
