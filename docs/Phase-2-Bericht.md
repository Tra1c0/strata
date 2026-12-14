# Phase 2 – Bericht (Amp-Captures und Cab)

Stand 13.12.2026, Branch `phase-2-amp-z0ovvx`. Gemessen unter Linux im Build-Container, nicht auf dem
Test-PC (i3-9100). Wiederholen: `StrataTests "[.measure]"`.

## Umgesetzt

- NAM-Kern v0.6.2 im Amp-Slot (`Source/amp/Capture.*`, `Source/amp/AmpSlot.*`), Übergabe ohne Sperre
  (`Source/core/Handoff.h`), 20 ms Überblendung, Klangregelung nach dem Capture, Normalisierung auf −18 dB,
  Umrechnung fremder Abtastraten mit gemeldeter Latenz, Box-Erkennung über `gear_type`.
- Zustand Version 2 mit eingebettetem Capture; Version 1 lädt weiter.
- Oberfläche: LOAD CAPTURE mit Menü (Laden, Entfernen, Full/Lite, Kalibrierung), EXTRA CAB.

## Teil B: Cab mit zwei IR-Slots

- `cab::CabSlot` ersetzt die Prototyp-Box: Slot A und B mit Pegel, Pan (Balance), Verzögerung 0–1 ms,
  Phase, an/aus; danach die bisherigen Filter. Werkskurven laufen weiter über den Prototyp-FIR, Slot A
  allein ist bitgleich mit der Prototyp-Box (Test).
- Eigene IRs: WAV/AIFF/FLAC beliebiger Rate, Mitte aus Stereo, Fensterte-Sinc-Umrechnung auf die
  Host-Rate, auf 1 s gekürzt (10 ms Ausblendung), Energie wie `decodeIR` und unabhängig von der Rate
  (Test 48 gegen 96 kHz: < 0,2 dB). Faltung ohne Latenz über `TwoStageFFTConvolver` (Kopf 64, Schwanz 1024),
  Abweichung zur direkten Faltung < −90 dB.
- Übergabe wie bei Captures (`Handoff`), 20 ms Überblendung, kein `new`/`delete` im Audio-Thread (Test).
- Zustand Version 3: beide IRs als eingebettete Samples mit Originalrate; Version 1 und 2 laden weiter.
- CAB-Seite: Ansichten FILTERS / SLOT A / SLOT B.

## Geprüft (automatisch)

- Capture in 16er-Häppchen gegen NAM-Referenz: Abweichung < −80 dB (LSTM, WaveNet, A1 Standard, A2).
- Kein `new` im Audio-Thread während Modellwechsel (Zähler im Test).
- Kein Klick beim Wechsel, falsche Rate wird verworfen, große Host-Blöcke gleich wie kleine.
- Zustand: Capture überlebt Speichern/Laden ohne Originaldatei.

## Messungen

**FX1-Hörbarkeit** (Demo-Riff, Ziel-Pickup 1 gegen 6, Terzbänder 100 Hz–10 kHz, größte / mittlere Differenz):

| Kette | max | Mittel |
|---|---|---|
| Prototyp-Amp, Boost an | 0,7 dB | 0,3 dB |
| Prototyp-Amp, Boost aus | 1,0 dB | 0,4 dB |
| A1-Beispiel-Capture (High-Gain), Boost an | 0,7 dB | 0,2 dB |
| A1-Beispiel-Capture, Boost aus | 0,6 dB | 0,2 dB |
| A1-Beispiel-Capture, Boost aus, −10 dB Gain | 0,8 dB | 0,3 dB |
| Clean-Capture (LSTM-Beispiel) | 3,9 dB | 2,1 dB |
| DI solo (direkt hinter FX1) | 4,0 dB | 2,0 dB |

Befund: Das Abnahmeziel „FX1 hinter Amp deutlich hörbarer als mit dem Prototyp-Amp“ ist **mit dem
High-Gain-Beispiel nicht erreicht**. Ein Clean-Capture lässt den Unterschied fast vollständig durch.
Wahrscheinliche Ursache: starke Sättigung gleicht Spektralunterschiede im Langzeitmittel aus; das trifft
echte High-Gain-Amps ebenso. Offen ist, ob der Unterschied in Anschlag, Dynamik und Ausklingen hörbar bleibt,
was diese Messung nicht erfasst. Das Beispiel-Capture ist kein bekannter Djent-Amp; mit Lewins Captures
wiederholen.

**Gegenprobe mit echtem DI** (doppelt eingespielte Rhythmusgitarre, 272 s, 44,1 kHz, Preset 1 „Drop F#  /  Precision“,
Ziel-Pickup 1 gegen 6, Terzbänder 50 Hz–12,8 kHz, pegelbereinigt, nur Abschnitte mit Signal):

| Kette | max | Mittel |
|---|---|---|
| Prototyp-Amp | 0,4 dB | 0,1 dB |
| A1-Beispiel-Capture | 0,9 dB | 0,3 dB |
| DI solo | 5,7 dB | 1,6 dB |
| zum Vergleich: FX1 an gegen aus, Prototyp-Amp | 1,7 dB | 0,6 dB |
| zum Vergleich: FX1 an gegen aus, A1-Capture | 1,0 dB | 0,5 dB |

Befund: Echtes Spiel bestätigt das Demo-Riff. Hinter High-Gain bleibt vom Ziel-Pickup im Langzeitspektrum
weniger als 1 dB übrig. Dieselben Renderings mit 16er-, 128er- und 4096er-Blöcken sind bitgleich; kein
Ausgang clippt oder enthält NaN. Gerendert mit `strata-render --capture <datei.nam>` (neu in diesem Schritt).

**Reglerwirkung** (Lewins Rückmeldung: „Regler ändern nicht so stark, wie sie sollten“). Echtes DI, 15 s,
Preset 1, jeder Regler von Minimum bis Maximum, größte Klangfarbenänderung in Terzbändern (pegelbereinigt):

| Regler | Prototyp-Amp | A1-Capture | Bemerkung |
|---|---|---|---|
| Amp Gain / Bass / Mid / Treble / Presence | 7–12 dB | 8–16 dB | stark |
| EQ-Bänder | 18–20 dB | 18–20 dB | stark |
| Cab Low Cut / High Cut / Mic Edge | 8–22 dB | 8–22 dB | stark |
| FX1 Body / Tightness | 2–5 dB | 2–5 dB | hörbar |
| FX1 Match, Pick, Compression, Refresh, Neural | 0,1–0,8 dB | 0,2–1,0 dB | kaum hörbar |
| Pedal Tone (Boost an) | 0,3 dB | – | Prototyp-Pedal, ersetzt in Phase 3 |

Änderung: Pick, Compression, String Refresh und Neural Layer reichen in der oberen Reglerhälfte jetzt bis zum
Vierfachen des 50-%-Werts (bis 50 % unverändert), String Refresh hebt bis +15 dB statt +9 dB an.
DI solo, 0 → 100 %: Pick 2,0 → 3,7 dB, Refresh 2,7 → 5,7 dB, Neural 5,5 → 7,8 dB.
Hinter dem High-Gain-Capture bleibt es bei höchstens 1 dB: Das Capture verdichtet die Dynamik des Signals
auf 1,6 dB (95.- zu 50.-Perzentil der 10-ms-Hüllkurve), danach ist von Unterschieden vor dem Amp fast nichts
übrig. Das ist bei echten High-Gain-Amps genauso; FX1 wirkt deutlich bei wenig Gain, DI solo und auf Clean.

**Rechenzeit** (10 s Audio, eine CPU des Containers):

| Capture | 16er-Häppchen | 128er-Blöcke | Mehraufwand | Last |
|---|---|---|---|---|
| A1 Standard | 2,55 s | 2,21 s | +16 % | 25,5 % eines Kerns |
| A2 | 0,94 s | 0,71 s | +33 % | 9,4 % |
| LSTM (klein) | 0,07 s | 0,08 s | −5 % | 0,7 % |

Befund: Bei A2 lag der Mehraufwand über der Schwelle von 25 % aus dem Design. Umgesetzt: Die Engine
verarbeitet jetzt Stufe für Stufe Blöcke bis 256 Samples; die Steuerwerte bleiben im 16er-Raster (für jedes
16er-Stück vorab berechnet). Ein laufendes Capture rechnet den ganzen Block in einem Aufruf. Golden-Tests
bitgleich; Capture in Blöcken gegen 16er-Stücke bei bewegten Reglern < −80 dB (Test).
Gesamte Kette, 15 s echtes DI, Host-Puffer 16 (alter Weg) gegen 128: A1 6,5 → 5,5 s (−15 %),
A2 2,6 → 2,1 s (−22 %).
Das CPU-Ziel (< 10 % auf dem i3-9100) ist hier nicht prüfbar.

## Offen (Teil B und Folgeschritte)

- NAM-Kern prüft bei WaveNet/ConvNet die Gewichtszahl erst nach dem Lesen; eine abgeschnittene Datei kann
  dort über das Ende lesen, bevor sie abgelehnt wird. LSTM prüft Strata vorher selbst. Upstream melden.
- Test mit Gitarre in Cubase 15 (nur Lewin).
