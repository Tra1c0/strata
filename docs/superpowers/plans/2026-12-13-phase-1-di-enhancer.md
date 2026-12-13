# Phase 1 – DI-Enhancer v2 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** FX1 wird ein echter DI-Enhancer: Er tauscht die elektrische Pickup-Kennlinie (eigener Pickup → Ziel-Pickup), gleicht den Klang tonweise an Referenz-DIs an, formt Anschlag und Dynamik und frischt alte Saiten auf. Ein PC-Werkzeug misst Aufnahmen und erzeugt die Profile.

**Architecture:** Drei Teile. **A** – Python-Werkzeug `tools/dimatch` (Messen, Vergleichen, Fitten, Profil-JSON, Bericht). **B** – C++-Modul `DiEnhancer` im Slot FX1 mit Profilen aus JSON. **C** – mit Lewins Aufnahmen: Kalibrierung seines Pickups, Saiten-Alterungsmodell, kleines GRU-Netz (RTNeural), Auswertung. A und B brauchen keine Aufnahmen; C startet, sobald `privat/aufnahmen/A-alt` und `B-neu` gefüllt sind.

**Tech Stack:** Python 3.14 (numpy 2.5, scipy 1.18, soundfile 0.14, matplotlib 3.11; PyTorch 2.15 CPU erst in Teil C), C++20/JUCE 9.0.7, nlohmann/json v3.12.0, RTNeural (Commit `c74c295`, Teil C).

**Spec:** `docs/superpowers/specs/2026-12-13-strata-1.0-design.md` (Phase 1). Aufnahme-Anleitung: `docs/Aufnahme-Anleitung.md`.

## Global Constraints

- Branch `phase-1-di-enhancer` (von `phase-0-fundament`), Merge erst nach Abnahme durch den Projektinhaber.
- Fremdes Audio und eigene Aufnahmen nur in `privat/`; ins Repo kommen nur abgeleitete Profile (JSON) und synthetische Testsignale.
- Python-Werkzeug läuft in `.venv` im Projektstamm (gitignored), Aufruf `python -I -m tools.dimatch …`.
- Audio-Thread: keine Allokation, keine Locks; Profilwechsel über vorab vorbereitete Koeffizienten (wie IR-Austausch).
- Latenz bleibt 0 Samples.
- UI-Namen der Ziele sind eigene Bezeichnungen; der Bezug auf das reale Produkt steht im Profil (`reference`) und im Tooltip.
- Ehrlichkeit: Profile ohne Referenz-DI tragen `"status": "draft"` und werden in der UI als Entwurf markiert.

## Review Focus

1. Referenz und eigene DI mit unterschiedlicher Stimmung oder Tonhöhenlage → Abgleich nur über gemeinsame Tonhöhen; zu wenig Überlappung (< 8 gemeinsame Töne) bricht mit klarer Meldung ab statt eine Kurve zu raten. Test in A3.
2. MP3-Referenz oder Rauschen → Analyse bis 15 kHz begrenzt, Warnung unter 192 kbit/s; Rauschboden aus Teil „Stille“ begrenzt jede Anhebung. Test in A2/A3.
3. Extreme Profilwerte (Inversion sehr tiefer Resonanz) → Anhebung je Frequenz auf +12 dB begrenzt, Filter stabil bei 32–192 kHz. Test in B2.
4. Profilwechsel während der Wiedergabe → kein Klick über −40 dBFS, kein NaN. Test in B4.
5. Alle Regler auf 0 / Mix 0 % → FX1 exakt neutral (Null-Test wie im Prototyp). Test in B4.

---

## Teil A – Analyse-Werkzeug `tools/dimatch`

### Task A1: Umgebung, Audio-Laden, Notenfinder

**Files:** `tools/dimatch/{__init__.py,__main__.py,audio.py,notes.py}`, `tools/requirements.txt`, `tests/python/test_notes.py`

**Interfaces – Produces:**
- `load(path) -> Audio` mit `samples: np.ndarray (mono float32)`, `rate: int`, `lossy: bool`, `bitrate_kbps: int | None`; WAV/FLAC/MP3 über soundfile, Stereo → Mono-Mittel, Umrechnung auf 48 kHz (scipy `resample_poly`).
- `find_notes(audio, min_db=-50) -> list[Note]` mit `start, end` (Samples), `f0` (Hz), `midi` (float), `peak_db`. Onsets über Spektralfluss, Tonhöhe über YIN auf den ersten 120 ms nach dem Onset, 30–1400 Hz.
- Synthetische Testsignale `tools/dimatch/synth.py`: `pluck(midi, rate, seconds, brightness, decay)` (Karplus-Strong) und `pickup_filter(x, rate, f0, q)` (analoges RLC-Modell, bilinear).

- [x] Tests: Folge aus 6 Plucks (MIDI 33, 40, 45, 52, 59, 64) mit Pausen → 6 Noten, |midi − Soll| < 0.3, Onset-Fehler < 10 ms; Stille → 0 Noten.
- [x] Implementieren, Tests grün (`python -I -m pytest tests/python`), Commit.

### Task A2: Messen – Obertonprofile, Abklingen, Langzeitspektrum

**Files:** `tools/dimatch/measure.py`, `tests/python/test_measure.py`

**Interfaces – Produces:**
- `harmonics(audio, note, count=40, window_ms=300) -> Harmonics` (Frequenzen, Pegel in dB relativ zum Grundton-Band; nur Teiltöne < `fmax` = 15 kHz bzw. 20 kHz bei verlustfreiem Material).
- `decay_rates(audio, note, bands) -> dict[band_hz, dB_per_s]` über 1,5 s, Bänder 250/500/1k/2k/4k/8k.
- `noise_floor(audio) -> spectrum` aus dem leisesten Abschnitt (Teil „Stille“).
- `measure_folder(path) -> Measurement` (alle Noten aller Dateien, gruppiert nach gerundetem MIDI).

- [x] Tests: Pluck mit bekannter Helligkeit → Obertonabfall pro Oktave ±1 dB; zwei Plucks mit doppelter Dämpfung → gemessenes Abklingen im 4-kHz-Band Faktor 2 ±15 %; MP3-Flag setzt `fmax` 15 kHz.
- [ ] Implementieren, Tests grün, Commit.

### Task A3: Vergleichen und Fitten

**Files:** `tools/dimatch/match.py`, `tools/dimatch/fit.py`, `tests/python/test_fit.py`

**Interfaces – Produces:**
- `compare(source: Measurement, reference: Measurement) -> Curve`: für jede gemeinsame Tonhöhe Differenz der Obertonpegel (Referenz − Quelle) über der Frequenz, Median über alle Tonhöhen, Glättung in Terzbändern 80 Hz–15 kHz, begrenzt auf ±12 dB und auf (Rauschboden + 6 dB). Wirft `NotEnoughOverlap` bei < 8 gemeinsamen Tönen.
- `fit(curve, source_pickup) -> FittedProfile`: Kleinste Quadrate (scipy `least_squares`) über Ziel-Resonanz (f, Q), Pegel und bis zu 6 Bänder (Peak/Low-Shelf/High-Shelf); Startwerte aus dem Quellprofil.
- `refresh_from(source_decay, reference_decay) -> float` (0–1).

- [x] Tests (Ground Truth, 8 Anschläge je Ton mit wechselnder Anschlagposition): Plucks durch `pickup_filter(3.2 kHz, Q 2.2)` als Quelle, dieselben durch `pickup_filter(5.5 kHz, Q 1.1)` + Peak +3 dB @ 700 Hz als Referenz → gefittete Kette reproduziert die Differenzkurve auf ±1 dB (100 Hz–8 kHz); Quelle in Drop A, Referenz in E-Standard → Abgleich nur auf gemeinsamen Tönen, Ergebnis ±1,5 dB; nur 5 gemeinsame Töne → `NotEnoughOverlap`.
- [ ] Implementieren, Tests grün, Commit.

### Task A4: Profil-JSON, Bericht, Kommandozeile, Entwurfsprofile

**Files:** `tools/dimatch/profile.py`, `tools/dimatch/report.py`, `profiles/targets/*.json`, `profiles/sources/*.json`, `profiles/README.md`, `tests/python/test_profile.py`

**Interfaces – Produces:**
- Profilformat (gleich in C++ gelesen, Task B1):
```json
{ "format": 1, "kind": "target|source", "id": "modern-active-ceramic", "name": "Modern Active C",
  "reference": "Bezug, z. B. Fishman Fluence Modern Ceramic (Voice 1), Quelle der Werte",
  "status": "draft|matched|calibrated",
  "pickup": { "type": "passive|active", "resonanceHz": 4500, "q": 1.1, "levelDb": 0.0 },
  "eq": [ { "type": "peak|lowshelf|highshelf", "hz": 700, "q": 0.8, "db": 2.0 } ],
  "dynamics": { "comp": 0.3, "pick": 0.4 }, "refresh": 0.0 }
```
- CLI: `python -I -m tools.dimatch measure <ordner>`, `match <quelle> <referenz> --name … --out profiles/targets/x.json --report privat/berichte/x.html`.
- Entwurfsprofile (status draft) aus veröffentlichten Daten: Ziele `modern-active-ceramic`, `modern-active-alnico`, `classic-active-81`, `active-57-66`, `aftermath-style`, `high-output-passive`; Quellen `generic-passive-ceramic`, `generic-passive-alnico`, `generic-active`. Jeder Wert mit Quelle in `profiles/README.md`; wo keine Zahl veröffentlicht ist, steht „geschätzt“.

- [x] Tests: JSON-Schema-Prüfung (Namen höchstens 26 Zeichen, damit sie ins Auswahlfeld passen) (Pflichtfelder, Bereiche: resonanceHz 1–20 kHz, q 0.3–6, db ±12, ≤ 6 Bänder), Rundreise Lesen/Schreiben, CLI auf synthetischem Ordner erzeugt Profil und HTML-Bericht.
- [ ] Implementieren, Tests grün, Commit.

## Teil B – Plugin-Modul `DiEnhancer`

### Task B1: Profile im Kern

**Files:** `Source/fx1/Profile.h/.cpp`, `cmake/Dependencies.cmake` (nlohmann/json v3.12.0), `tests/ProfileTests.cpp`

**Interfaces – Produces:** `struct PickupModel { bool active; float resonanceHz, q, levelDb; }`, `struct Band { enum Type { Peak, LowShelf, HighShelf } type; float hz, q, db; }`, `struct Profile { std::string id, name, reference, status; bool target; PickupModel pickup; std::vector<Band> eq; float comp, pick, refresh; }`, `std::optional<Profile> parseProfile (std::string_view json, std::string& error)`, `const std::vector<Profile>& factoryTargets()`, `const std::vector<Profile>& factorySources()` (aus BinaryData bzw. eingebetteten Strings des Ordners `profiles/`).

- [x] Tests: alle Werksprofile laden; kaputtes JSON, fehlende Felder, Werte außerhalb der Bereiche → `nullopt` mit Fehlertext. Implementieren, Commit.

### Task B2: Filter – Pickup-Tausch und Match-EQ

**Files:** `Source/fx1/PickupSwap.h/.cpp`, `Source/fx1/MatchEq.h/.cpp`, `tests/Fx1FilterTests.cpp`

**Interfaces – Produces:** `class PickupSwap { void prepare(float sr); void design(const PickupModel& source, const PickupModel& target, float amount); float tick(float); }` – analoger Biquad H(s) = Ziel/Quelle (beide 2.-Ordnung-Tiefpass, aktiv = flache Resonanz bei 10 kHz, Q 0.7), bilinear mit Vorverzerrung bei der Ziel-Resonanz, Anhebung begrenzt auf +12 dB durch Hochregal-Kompensation; `amount` blendet zwischen neutral und voll. `class MatchEq { void prepare(float sr); void design(const std::vector<Band>&, float amount); float tick(float); }` (RBJ-Biquads, bis 6 Bänder).

- [x] Tests: Betragsgang gegen analytische Formel ±0.5 dB (Pickup-Tausch, bilineare Verzerrung) bzw. ±0.3 dB (EQ) (50 Hz–0.45·sr) bei 44.1/48/96/192 kHz; amount 0 → exakt neutral; maximale Anhebung ≤ 12.1 dB; Pole im Einheitskreis für 200 Zufallsprofile. Implementieren, Commit.

### Task B3: Dynamik und String Refresh

**Files:** `Source/fx1/Dynamics.h/.cpp`, `Source/fx1/StringRefresh.h/.cpp`, `tests/Fx1DynamicsTests.cpp`

**Interfaces – Produces:** `class Dynamics { void prepare(float sr); void set(float comp, float pick); float tick(float); }` (Kompressor 2:1…6:1, Attack 3 ms, Release 80 ms, plus Anschlag-Formung über schnelle/langsame Hüllkurve oberhalb 1.5 kHz); `class StringRefresh { void prepare(float sr); void set(float amount, float noiseFloorDb); float tick(float); }` (Hochband ab 2.5 kHz, Anhebung folgt dem Abfall Hochband vs. Gesamtband einer Note, maximal +9 dB, nur oberhalb Rauschboden + 10 dB).

- [x] Tests: Pluck mit schnellem Höhenabfall → nach Refresh 100 % ist der zusätzliche Höhenverlust (4 kHz gegenüber 500 Hz, 50–400 ms) mindestens halbiert (gemessen: 25 → 8,8 dB/s); Bezug für den Höhenanteil ist das Band unter 2,5 kHz, 40 ms nach dem Anschlag; Stille/Rauschen bei −70 dBFS wird nicht angehoben (< +1 dB); comp/pick/amount 0 → neutral (< 1e-6). Implementieren, Commit.

### Task B4: `DiEnhancer` in der Kette, neue FX1-Parameter

**Files:** `Source/fx1/DiEnhancer.h/.cpp`, `Source/core/Params.h/.cpp`, `Source/core/Presets.cpp`, `Source/core/Engine.cpp`, `tests/EngineTests.cpp`, `tests/GoldenTests.cpp`

**Festlegungen:** FX1-Parameter neu: `fx1_on`, `di_solo`, `di_source` (Auswahl Quellprofile), `di_target` (Auswahl Zielprofile), `di_match` (0–100 %), `di_tight`, `di_body`, `di_pick`, `di_comp`, `di_refresh`, `di_neural`, `di_mix`. Kette: Tight-Hochpass → PickupSwap → MatchEq (Match-Anteil) → Body → Dynamics → StringRefresh → Neural (bis Teil C das Prototyp-MLP als „Neural v0“) → Pegelausgleich des Profils → Mix. Profilwechsel: neue Koeffizienten auf dem Message-Thread vorbereitet, im Audio-Thread über 20 ms überblendet. Golden-Test vergleicht ab jetzt nur mit ausgeschaltetem FX1 (FX2–FX3 bleiben bit-nah zum Prototyp).

- [x] Tests: Null-Test (Mix 0 und Match 0 mit allen Reglern 0 → |x−y| < 1e-6); jeder neue Parameter wirkt; Zielwechsel alle 100 ms über 3 s Phrase → endlich, kein Sprung > −40 dBFS gegenüber dem Mittel der Nachbarsamples; Golden mit FX1 aus grün; pluginval Stufe 5. Implementieren, Commit.

### Task B5: FX1-Seite

**Files:** `Source/ui/Pages.cpp/.h`, `Source/ui/Tooltips.h`, `tests/EditorTests.cpp`

**Festlegungen:** Bühne links: zwei Auswahlfelder übereinander („DEIN PICKUP“, „ZIEL“; Entwurfs-Profile mit Zusatz „Entwurf“), Pickup-Bild verkleinert darüber. Rechts 4 × 2 Drehregler im Abstand 144 px: Match, Tight, Body, Pick, Comp, Refresh, Neural, (leer oder Output-Ausgleich). Untere Zeile: DI MIX + DI SOLO wie bisher. Vorher ui-consistency:adjusting, danach verifying durch ein zweites Agent und Impeccable-Kritik.

- [x] Tests: `attachedParameterCount() == Count`; Snapshot aller Seiten. Implementiert, von zweitem Agenten geprüft (Befunde behoben), Commit.
- [x] Zusatz: Rundreise-Test Plugin ↔ Werkzeug (`tests/python/test_plugin_roundtrip.py`): synthetische DI durch `strata-render` (nur FX1) gegen das analoge Profilmodell, Abweichung < 1 dB (100 Hz–8 kHz).

## Teil C – mit den Aufnahmen (eigener Plan, wenn die Daten da sind)

Kalibrierung „dein Pickup“ aus Sitzung A und B, Saiten-Alterungsmodell aus A vs. B, synthetische Paare (neu → künstlich gealtert), GRU 16 Einheiten in PyTorch, Export ins RTNeural-Format, Einbau als „Neural v1“, Auswertung auf zurückgehaltenen Aufnahmen (Terzband-Abweichung und HF-Abklingfehler vorher/nachher) und Blindtest-Protokoll für den Projektinhaber. Referenz-DIs aus `privat/referenzen/` → Zielprofile mit Status `matched`.

## Verifikation der Phase

- `python -I -m pytest tests/python`, `ctest --preset release`, pluginval Stufe 5, CI grün.
- Objektiv: `dimatch match` auf synthetischen Paaren (Teil A) und, sobald vorhanden, auf Lewins Aufnahmen gegen Referenz-DIs: Terzband-Abweichung vor und nach Strata-FX1 (gerendert mit `strata-render`).
- Nur der Projektinhaber: Klang und Spielgefühl in der DAW, Blindtest.
