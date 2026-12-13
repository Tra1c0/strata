# Strata – Schnellstart (Stand Phase 0)

Strata ist ein Gitarren-Rig mit der festen Kette **FX 1 → FX 2 → AMP → CAB → EQ → FX 3**.
Dieser Stand baut den Klang des Prototyps 0.2 auf einer neuen Grundlage (JUCE 9) nach. Der neue
DI-Enhancer, echte Amp-Modelle und die Cab-Sektion folgen in den nächsten Phasen.

## Installieren

- **VST3:** den ganzen Ordner `Strata.vst3` nach `C:\Program Files\Common Files\VST3` kopieren und in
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

## Grenzen dieses Stands

- Klang identisch mit dem Prototyp 0.2 (automatisch verglichen), also noch ohne echten Pickup-Bezug.
- Parameter-Automation wirkt pro Audioblock mit 16-Sample-Glättung (der Prototyp teilte Blöcke an
  Automationspunkten).
- Getestet automatisch (Tests, pluginval Stufe 5) und mit einem Start der Standalone-App. Test mit
  Gitarre, Interface und DAW steht aus.
