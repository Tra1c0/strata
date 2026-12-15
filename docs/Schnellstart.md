# Strata – Schnellstart (0.4.2)

Strata ist ein Gitarren-Rig mit der festen Kette **FX 1 → FX 2 → AMP → CAB → EQ → FX 3**.
Dieser Stand baut den Klang des Prototyps 0.2 auf einer neuen Grundlage (JUCE 9) nach.
Seit Phase 1 gibt es den DI-Enhancer, seit Phase 2 spielt der Amp-Slot NAM-Captures und die Cab-Sektion
hat zwei IR-Slots für lange IRs. Phase 3 bringt Kompressor, ein drittes Drive-Pedal, das
CHUG-Band im EQ und einen Doubler.

## Installieren

- **Installation und Wartung** – Schließe Strata und deine DAW. Starte die
  Datei `Strata-Setup-<Version>.exe` aus dem Windows-Build. Wähle die Standalone-App,
  das VST3 oder beides aus. Das Setup braucht Administratorrechte und ist unsigniert:
  Windows SmartScreen fragt nach („Weitere Informationen“ → „Trotzdem ausführen“).
- Bei einer erkannten Installation bietet **Strata verwalten** ein Update oder eine Reparatur an.
  Ist schon eine neuere Version installiert, heißt die Option „Auf die ältere Version … zurückgehen“.
  Wähle die Komponenten aus, die du aktualisieren willst. Vor dem Überschreiben sichert der Wizard
  vorhandene Programmdateien unter `C:\ProgramData\Strata\Backups`. Er behält fünf Sicherungen:
  die neue und die vier jüngsten älteren. Andere Dateien und Ordner dort bleiben unberührt. Wenn die Sicherung
  fehlschlägt, bricht das Setup ab. Der alte Prototyp bleibt beim ersten Wechsel als
  `Strata-0.2.vst3` mit allen seinen Dateien verfügbar, sofern dort noch keine Kopie liegt.
  Sicherungen aus 0.4.1 liegen noch unter `%LOCALAPPDATA%\Strata\Backups` des Kontos,
  das das Setup ausgeführt hat; du kannst sie dort löschen.
- **Installierte Version deinstallieren** öffnet die Rückfrage des installierten Deinstallationsprogramms.
  Du kannst auch die Windows-Einstellungen nutzen. Eigene Presets und Backups bleiben erhalten.
  Dateien aus dem Prototyp 0.2 haben ein anderes Format. Für diese Dateien wird weiterhin 0.2 benötigt.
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
  ebenso das Power-Symbol oder der rote Netzschalter am Amp. Ausgeschaltete Sektionen sind gedimmt.
- Regler: senkrecht ziehen, **Shift** für feine Schritte, Mausrad, **Doppelklick** = Standardwert.
  Mit der Tab-Taste lassen sich Regler auswählen und mit den Pfeiltasten verstellen.
- Wer mit der Maus auf einem Regler verweilt, bekommt eine kurze Erklärung.
- **Klick auf den Presetnamen** öffnet den Preset-Explorer: Suche, die zehn Werksklänge und eigene
  Presets aus `Dokumente\Strata Presets` (Unterordner = Kategorien). Ein Klick lädt sofort, die
  Pfeiltasten blättern mit Vorhören. **SAVE AS** speichert (`Ordner/Name` legt eine Kategorie an),
  **DELETE** schiebt eine Datei in den Papierkorb, Esc oder **CLOSE** schließt.
- Pfeile am Presetnamen blättern durch Werks- und eigene Presets, der Stern zeigt Änderungen.
  Ordner lädt, Diskette speichert einen Klang als `.strata`-Datei (inklusive Capture und IRs).
  `.strata`-Dateien des Prototyps 0.2 lassen sich nicht laden (anderes Format).
- **A / B** sind zwei Vergleichsspeicher, **COPY** kopiert den aktiven auf den anderen.
- **TUNER** zeigt Note, Frequenz und Cent in der Fußleiste.
- **IN 1 / IN 2** in der Fußleiste wählt den Eingang, an dem die Gitarre steckt. Der gewählte
  Eingang speist beide Kanäle der Kette. Die Wahl wird mit dem Projekt gespeichert.
- **BYPASS** schickt das Eingangssignal unverändert zum Ausgang, beide Kanäle so, wie sie ankommen,
  unabhängig von IN 1 / IN 2 und Transpose.

## Hardware-Oberfläche ab 0.4.5

- Unter AMP wählen OBSIDIAN, COPPER und GLASS direkt das Modell. GEN 2 schaltet die Generation um. Das Auswahlfeld daneben bietet auch Capture. SET INPUT misst vier Sekunden, APPLY übernimmt den vorgeschlagenen Trim.
- In CAB zeigt MIC beide Quellen und in der Mitte die ausgewählte Box. Eine der äußeren Boxen anklicken oder A bzw. B wählen, um beide Mixer zu öffnen. MIC kehrt zur Übersicht zurück. Das mittlere Mikro waagerecht verschieben, mit Shift fein. Alle drei Mikrofonbilder folgen demselben Parameter.
- FX1 und die Leiste des Kompressors zeigen den Eingangspegel. Die Zeiger in Copper und Glass folgen dem Ausgangspegel der gesamten Kette.
- Die Fußtaster in FX3 setzen den Mix des Effekts auf null und stellen beim erneuten Drücken den letzten Wert wieder her. Auch die gesamte Sektion muss eingeschaltet sein.

## Amp-Captures laden (ab Phase 2)

- Auf der AMP-Seite **LOAD CAPTURE** → „Load capture...“ und eine `.nam`-Datei wählen (Neural Amp
  Modeler). Das Amp-Modell springt auf „Capture“. Die drei Prototyp-Amps bleiben im Auswahlfeld.
- Gain = Pegel ins Capture (±20 dB, Mitte = unverändert). Bass, Mid, Treble, Presence und Master wirken
  **nach** dem Amp, nicht wie die echten Regler des gecaptureten Verstärkers.
- Captures mit eingebauter Box („full-rig“): die CAB-Stufe wird übersprungen. **EXTRA CAB** auf der
  CAB-Seite schaltet sie trotzdem dazu.
- Die Zeile über dem Amp zeigt **FULL RIG** oder **AMP ONLY**. Ein „?“ dahinter heißt: die Datei sagt
  nichts darüber, Strata nimmt „Amp only“ an. Im Menü stellst du unter **Capture contains** ein,
  was das Capture wirklich enthält: wie in der Datei, nur Amp oder ganzes Rig (dann „(SET)“).
  Die Einstellung wird mit dem Projekt gespeichert und beim Laden einer neuen Datei zurückgesetzt.
- Dieselbe Zeile zeigt den Eingangspegel: **INPUT LEVEL UNKNOWN** (die Datei nennt keinen),
  **NOT CALIBRATED** oder **CALIBRATED x DBU**.
- Im Menü: Qualität Full / Lite (nur A2-Captures mit beiden Größen), Eingangskalibrierung und der Pegel
  deines Interfaces bei 0 dBFS (in dBu, steht im Datenblatt). Die Kalibrierung lässt sich nur wählen,
  wenn die Datei ihren Eingangspegel angibt.
- Der rote Netzschalter schaltet auch ein Capture aus. Dann kommt das Signal trocken, mit derselben
  Latenz, damit nichts springt. Ein Capture mit Box lässt die CAB-Stufe nur überspringen, solange der
  Amp an ist.
- Das Capture wird im Projekt gespeichert. Das Projekt klingt auch dann gleich, wenn die Datei fehlt.
- Captures von TONE3000 und anderen Seiten lädst du selbst; Strata liefert keine fremden Captures mit.
  Bei anderer Abtastrate als der des Captures rechnet Strata um und meldet die Latenz an die DAW.

## Eigene IRs und zwei Slots (ab Phase 2)

- Auf der CAB-Seite sind **A** und **B** gleichzeitig zugänglich. Die Tasten A und B markieren
  den jeweiligen Slot und zeigen sein Boxenmodell. **MIC** wählt die gemeinsame Ansicht.
  Ziehe das Mikrofon horizontal über die Box, um **Mic Edge** zu verändern. Nach rechts wird
  der Klang dunkler. Die untere Reglerreihe wirkt auf die Summe beider Slots.
- Pro Slot: Pegel, Pan, Verzögerung (0–1 ms, wie ein weiter entferntes Mikrofon), Phase umkehren, an/aus.
  Slot A nimmt das Lautsprechermodell links, Slot B hat ein eigenes Auswahlfeld. Ab Werk spielt nur Slot A.
- **LOAD IR** lädt eine eigene IR in den zugehörigen Slot. Unterstützt werden WAV, AIFF oder FLAC, mono oder stereo,
  jede Abtastrate. Strata rechnet auf die Projektrate um und nutzt die erste Sekunde. Die Faltung hat
  keine Latenz. **REMOVE** entfernt sie wieder.
- Beide IRs werden im Projekt gespeichert.
- Zwei Mikrofone an derselben Box: A und B mit je einer IR, bei B die Verzögerung oder Phase anpassen,
  bis der Klang voll statt hohl wird.

## Kompressor, Drive, Chug, Doubler (ab Phase 3)

- **FX 2** zeigt Kompressor, Gate und Drive gleichzeitig. Der jeweilige Fußschalter schaltet das
  Pedal ein oder aus. Die LED zeigt den Zustand an. Über **KEY** wählst du den Gitarreneingang
  oder das angereicherte DI als Steuersignal für das Gate.
- Im Pedal-Auswahlfeld gibt es **Jade drive**: Mittenbuckel-Overdrive vor dem Amp, der tiefe Frequenzen
  vor der Verzerrung absenkt. Drive, Tone und Level wirken wie bei den anderen Pedalen.
- **FX 3** zeigt Doubler, Chorus, Delay und Reverb. Die Fußschalter setzen den Mix auf null oder
  holen den Mix zurück, den der Effekt beim Ausschalten hatte (solange die Oberfläche offen ist).
  Gespeichert wird der Mixwert.

## Grafischer EQ

- **31 FINE** zeigt die Terzbänder von 20 Hz bis 20 kHz. **8 BROAD** zeigt die bisherigen
  breiten Bänder. Beide bleiben aktiv und addieren sich. Die Kurve zeigt den gemeinsamen
  statischen Frequenzgang. Die Skala passt sich bei größeren Anhebungen automatisch an.
- Ziehe einen Fader oder die Kurve vertikal. Halte **Shift** für feinere Änderungen.
  Pfeiltasten ändern den Pegel um 0,1 dB. Die vier Tasten unten erlauben ±0,1 und ±1 dB.
  Ein Doppelklick oder Strg-Klick auf einen Fader setzt nur dieses Band auf 0 dB, auch wenn es
  gekoppelt ist.
- Wähle eine oder mehrere Gruppen aus **SUB**, **BASS**, **BODY**, **ATTACK** und **AIR**.
  Ziehe einen markierten Fader, um alle gekoppelten Bänder um den gleichen Betrag zu ändern.
  Die Werte sind bei ±12 dB pro Band begrenzt. **UNLINK** löst die Kopplung.
  Für einen ersten Versuch wähle BASS und ATTACK und drücke einmal **+0.1**.
- **FLAT BANK** setzt die sichtbare Bank auf 0 dB. **RESET EQ** setzt beide Bänke auf 0 dB und
  die CHUG-Tiefe auf 0, nicht auf die Werte des Presets. **CHUG** senkt nur laute tiefe Anschläge ab. **CENTRE** stellt die
  Mittenfrequenz des dynamischen Bands ein. CHUG wird in der statischen Kurve ausgeklammert.
  Ist die EQ-Sektion aus, ist auch CHUG aus. Ältere Projekte mit EQ aus und CHUG über 0 klingen
  deshalb seit 0.4.1 anders.
- Große Anhebungen können sich summieren. Achte auf den Ausgangspegel.
  Bänder ab der halben Abtastrate sind inaktiv. Bei 44,1 und 48 kHz sind alle 31 verfügbar.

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
