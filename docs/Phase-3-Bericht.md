# Phase 3 – Bericht

Stand: Dezember 2026. Ziel: Pedale, EQ und Post-FX über den Prototyp hinaus erweitern, ohne den
Klang bestehender Presets zu ändern.

## Neu

| Sektion | Neu | Parameter |
|---|---|---|
| FX 2 | Kompressor vor dem Gate (feed-forward, stereo gekoppelt, 6 dB Soft Knee) | `comp_on`, `comp_threshold`, `comp_ratio`, `comp_attack`, `comp_release`, `comp_level` |
| FX 2 | Gate-Schlüssel: Gitarreneingang oder angereichertes DI | `gate_key` |
| FX 2 | Pedal „Jade drive“: Mittenbuckel-Overdrive, 4-fach überabgetastet | `pedal_type` = 3 |
| EQ | CHUG-Band: dynamische Absenkung, nur bei lauten tiefen Tönen | `eq_chug`, `eq_chug_freq` |
| FX 3 | Doubler: verzögerte, schwankende zweite Spur auf dem rechten Kanal | `doubler`, `doubler_spread` |

Alle neuen Parameter starten neutral (Kompressor aus, Chug 0 dB, Doubler 0 %). Die Golden-Tests gegen
den Prototyp 0.2 laufen weiter bitgenau. Parameterzahl: 80.

Oberfläche: FX 2, EQ und FX 3 bekommen unten Ansichts-Knöpfe wie die CAB-Seite
(GATE & DRIVE / COMPRESSOR, BANDS / CHUG, EFFECTS / DOUBLER).

## Geprüft (automatische Tests, `[phase3]`)

- Kompressor: −20 dBFS bei −30 dB Threshold und 4:1 ergibt 7,5 dB Reduktion (±0,1 dB). Aus = Prototyp-Klang
  bitgenau. Eine Folge mit 30 dB Pegelsprung wird auf unter 14 dB verengt.
- Jade drive: 1 kHz liegt bei vollem Drive mehr als 6 dB über 100 Hz. Tone 0 → 100 % hebt 4 kHz um
  mehr als 10 dB.
- Chug (12 dB, 120 Hz): bei −50 dBFS weniger als 0,5 dB Absenkung, bei lautem Anschlag mehr als 9 dB.
- Doubler: Korrelation links/rechts bei 0 % über 0,999, bei 100 % unter 0,2.
- Gate-Schlüssel DI: Ein Brummen bei 30 Hz (−26 dBFS), das der DI-Enhancer mit Tight 100 % entfernt,
  öffnet das Gate mit Schlüssel „Gitarre“. Mit Schlüssel „DI“ bleibt es zu: über 20 dB leiser.
- Jeder Parameter ändert den Klang (Engine-Test), jeder hat genau ein Bedienelement (Editor-Test).

## Nicht umgesetzt

- **EQ pro Amp** (eigene EQ-Einstellung je Amp-Modell) aus dem 1.0-Entwurf: verschoben. Das bräuchte
  eine EQ-Speicherbank pro Modell und eine Regel, was beim Modellwechsel mit automatisierten Bändern
  passiert. Mit A/B und Presets ist derselbe Zweck heute erreichbar.
- Kein Hörtest mit Gitarre in dieser Phase. Die Werte oben sind Messungen mit Testsignalen.
