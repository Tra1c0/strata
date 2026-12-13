# Phase 0 – Fundament Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Strata als JUCE-9-Projekt (VST3 + Standalone mit ASIO) neu aufsetzen, mit einer Modul-Kette FX1 → FX2 → Amp → Cab → EQ → FX3, in die der Prototyp-DSP als Legacy-Module portiert ist, plus Offline-Renderer, Tests, pluginval, CI und Oberflächen-Gerüst.

**Architecture:** Ein JUCE-freier DSP-Kern (`strata_core`, reines C++20) enthält Parameter-Tabelle, Presets, Tuner, IR-Austausch, `Engine` und die sechs Modul-Slots. Die Engine arbeitet in Stücken von höchstens 16 Samples auf dem 16-Sample-Raster des Prototyps, damit der Legacy-Port bit-nah zum Original klingt. Plugin, Renderer und Tests binden den Kern ein; JUCE liefert Wrapper, Parameter (APVTS), Zustand, Oberfläche und WAV-Ein/Ausgabe.

**Tech Stack:** C++20, CMake ≥ 4.2, MSVC (Visual Studio Community 2026), JUCE 9.0.7, Catch2 v3.16.1, pluginval v1.0.4, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-12-13-strata-1.0-design.md`

## Global Constraints

- JUCE 9.0.7 per FetchContent (`GIT_TAG 9.0.7`), Catch2 `v3.16.1`, keine weiteren Abhängigkeiten in Phase 0.
- Lizenz AGPLv3 (`LICENSE`), Drittlizenzen in `THIRD_PARTY.md` (JUCE AGPLv3, ASIO SDK GPLv3, VST3 SDK MIT, Airwindows MIT, Emilyguitar CC0).
- Windows x64, Formate VST3 + Standalone, `JUCE_ASIO=1`, `JUCE_WEB_BROWSER=0`, `JUCE_USE_CURL=0`.
- Plugin-Name `Strata`, Hersteller `Strata Audio`, `PLUGIN_MANUFACTURER_CODE StAu`, `PLUGIN_CODE Strt`, Version `0.3.0`.
- Latenz 0 Samples. Im Audio-Thread keine Allokation, keine Locks, keine Datei-Ein/Ausgabe.
- Prototyp-Kern unverändert (nur Namensräume umbenannt) unter `reference/strata-0.2/` als Vergleichsbasis.
- Nie ins Repo: `privat/`, `build/`, eigene Aufnahmen, fremdes Audio. Erlaubt: `tests/fixtures/phrase.pcm` (CC0).
- Commit-Identität: Repo-lokal `Tra1c0` mit GitHub-noreply-Adresse (bereits gesetzt).

## Review Focus

1. Host übergibt dieselben Puffer für Ein- und Ausgang (JUCE in-place) und Mono-Eingang mit Stereo-Ausgang → Ausgabe identisch zur getrennten Pufferung. Test in Task 4.
2. Host schickt größere Blöcke als in `prepareToPlay` angekündigt oder ruft `prepareToPlay` mehrfach mit anderer Rate → kein Absturz, kein NaN. Test in Task 4.
3. Kaputte, riesige oder fremde IR-Datei bzw. kaputter Plugin-Zustand → wird abgelehnt, vorheriger Zustand bleibt. Tests in Task 4 und Task 5.
4. Lange Stille nach lautem Signal → keine subnormalen Zahlen in der Ausgabe (CPU-Spitzen). Test in Task 4.
5. Preset-Wechsel per Host (`setCurrentProgram`) → nächster Block klingt wie das Preset im Renderer. Test in Task 5.

---

### Task 1: Repo-Gerüst und durchgereichtes Plugin baut

**Files:**
- Create: `CMakeLists.txt`, `CMakePresets.json`, `cmake/Dependencies.cmake`, `.gitignore`, `.gitattributes`, `LICENSE`, `README.md`, `THIRD_PARTY.md`
- Create: `Source/plugin/PluginProcessor.h/.cpp`, `Source/plugin/PluginEditor.h/.cpp` (Minimal: durchreichen, leeres Fenster 1120×686)
- Test: `tests/SmokeTests.cpp`

**Interfaces:**
- Produces: CMake-Ziele `strata_core` (STATIC, ohne JUCE), `SharedCode` (INTERFACE: Plugin-Quellen + JUCE-Module), Plugin `Strata` mit `Strata_VST3`, `Strata_Standalone`, Testprogramm `StrataTests` (Catch2, linkt `strata_core` und `SharedCode`), `ctest`-Registrierung über `catch_discover_tests`.

- [ ] **Step 1:** `.gitignore`: `build/`, `privat/`, `out/`, `.vs/`, `*.wav`, `*.mp3`, `!tests/fixtures/**`. `.gitattributes`: `* text=auto eol=lf`, `*.pcm binary`, `*.png binary`.
- [ ] **Step 2:** `cmake/Dependencies.cmake` holt JUCE 9.0.7 und Catch2 v3.16.1 per `FetchContent_Declare(... GIT_SHALLOW TRUE)`. `CMakeLists.txt`: `cmake_minimum_required(VERSION 4.2)`, `CMAKE_CXX_STANDARD 20`, `juce_add_plugin(Strata FORMATS VST3 Standalone ...)` mit den Codes aus den Global Constraints, `COPY_PLUGIN_AFTER_BUILD FALSE`. `CMakePresets.json`: Preset `default` (binaryDir `build`), Build-Presets `release`/`debug`, Test-Preset `release`.
- [ ] **Step 3:** Smoke-Test schreiben: `TEST_CASE("processor passes audio through")` erzeugt `StrataProcessor`, `prepareToPlay(48000, 128)`, Stereo-Puffer mit Sinus, `processBlock`, `REQUIRE` Ausgabe == Eingabe.
- [ ] **Step 4:** Konfigurieren und bauen: `cmake --preset default` dann `cmake --build --preset release`. Erwartet: `build/Strata_artefacts/Release/VST3/Strata.vst3` und `.../Standalone/Strata.exe` existieren.
- [ ] **Step 5:** `ctest --preset release` → PASS.
- [ ] **Step 6:** In `build/_deps/juce-src/CHANGE_LIST.md` und `docs/CMake API.md` prüfen, ob JUCE 9 abweichende CMake-Optionen oder einen anderen C++-Mindeststandard verlangt; Abweichungen in diesem Plan notieren.
- [ ] **Step 7:** Commit `chore: JUCE-9-Projektgerüst mit VST3, Standalone und Tests`.

### Task 2: Parameter-Tabelle und Presets im Kern

**Files:**
- Create: `Source/core/Params.h/.cpp`, `Source/core/Presets.h/.cpp`
- Test: `tests/ParamsTests.cpp`

**Interfaces:**
- Produces (`namespace strata`):
  - `enum Param : int` mit exakt der Reihenfolge aus `reference/strata-0.2/rig.h` (`Input` … `Decay`, `Count == 55`).
  - `struct Definition { const char* id; const char* name; const char* unit; float min, max, def; int steps; float limit(float) const; float norm(float) const; float plain(float) const; };`
  - `extern const std::array<Definition, Count> defs;` – Bereiche, Defaults, Stufen 1:1 aus dem Prototyp; `id` stabil und klein geschrieben: `input, output, bypass, di_solo, fx1_on, fx2_on, amp_on, cab_on, eq_on, fx3_on, di_pickup, di_tight, di_body, di_resonance, di_attack, di_comp, di_neural, di_mix, gate_on, gate_threshold, gate_release, pedal_on, pedal_drive, pedal_tone, pedal_level, pedal_type, amp_model, amp_gain, amp_bass, amp_mid, amp_treble, amp_presence, amp_master, cab_model, cab_lowcut, cab_highcut, cab_micedge, cab_room, cab_level, cab_mix, eq_80, eq_160, eq_320, eq_640, eq_1k25, eq_2k5, eq_5k, eq_10k, chorus_mix, chorus_rate, delay_mix, delay_time, delay_feedback, reverb_mix, reverb_decay`.
  - `using Values = std::array<float, Count>; Values defaults();`
  - `const char* option(int param, int index); std::string format(int param, float value);` (Verhalten wie Prototyp)
  - `enum class Section { Global, FX1, FX2, Amp, Cab, EQ, FX3 }; Section sectionOf(int param); int sectionSwitch(Section);` (FX1→`Enhance` … FX3→`Post`; Gate-Parameter gehören zu FX2, `Input/Output/Bypass/Solo` zu Global)
  - `constexpr int ProgramCount = 7; const char* programName(int); Values preset(int);` (Werte wie Prototyp)
  - `float db(float); float mix(float, float, float); float sanitize(float);`

- [ ] **Step 1:** Tests schreiben: `defs.size()==55`; jeder Default liegt in `[min,max]` und `limit(def)==def`; `plain(norm(x))≈x` für 11 Stützstellen je Parameter; alle `id` eindeutig; `format(Resonance,3450)=="3.45 kHz"`, `format(Body,1.2f)=="+1.2 dB"`, `format(Pickup,0)=="Ceramic 8"`, `format(Cabinet,3)=="User IR"`; `preset(1)[Tight]==85 && preset(1)[Pickup]==2`; `preset(6)[Solo]==1`; `sectionOf(Gain)==Section::Amp`, `sectionOf(Threshold)==Section::FX2`.
- [ ] **Step 2:** `ctest --preset release -R Params` → FAIL (nicht definiert).
- [ ] **Step 3:** Implementieren durch Übertragen der Tabellen aus `reference/strata-0.2/rig.h`.
- [ ] **Step 4:** Tests → PASS.
- [ ] **Step 5:** Commit `feat(core): Parameter-Tabelle, Sektionen und Werkspresets`.

### Task 3: Prototyp-Referenz einbinden

**Files:**
- Create: `reference/strata-0.2/{rig.h,dsp.h,pitch.h,wave.h,weights.h,cabs.h,README.md}`, `tests/fixtures/phrase.pcm`, `tests/ReferenceTests.cpp`

**Interfaces:**
- Produces: Header-only Prototyp-Kern in `namespace strata_ref` (Namensräume `layer` → `strata_ref_layer`, `cabinets` → `strata_ref_cabinets`), sonst unverändert. Hilfsfunktion in `tests/TestAudio.h`: `std::vector<float> loadPhrase();` (320000 Samples, 48 kHz, int16 → float).

- [ ] **Step 1:** Dateien aus `privat/prototyp-0.2/Strata/src/` kopieren, Namensräume per `sed` umbenennen, `README.md` nennt Herkunft (Strata 0.2.0), Änderung (nur Namensräume) und Airwindows-MIT-Hinweis für `cabs.h`. `phrase.pcm` aus `assets/` nach `tests/fixtures/`.
- [ ] **Step 2:** Test `TEST_CASE("reference engine renders the phrase")`: Referenz-`Engine` + `Rig` mit `preset(0)`, Phrase in 128er-Blöcken → alle Werte endlich, Spitze zwischen 0.005 und 1.
- [ ] **Step 3:** `ctest --preset release -R Reference` → PASS (MSVC kompiliert den Prototyp; bei Compiler-Fehlern nur minimal anpassen und in `README.md` vermerken).
- [ ] **Step 4:** Commit `test: Prototyp 0.2 als Vergleichsreferenz`.

### Task 4: Modul-Kette und Legacy-Port

**Files:**
- Create: `Source/core/Module.h`, `Source/core/Engine.h/.cpp`, `Source/core/IrExchange.h`, `Source/core/Tuner.h`
- Create: `Source/legacy/LegacyDsp.h` (Biquad, Buffer, Fir, DILayer aus dem Prototyp), `Source/legacy/{LegacyDI,LegacyPedals,LegacyAmp,LegacyCab,LegacyEq,LegacyPost}.h/.cpp`, `Source/legacy/IrDecode.h`, `Source/legacy/data/{weights.h,cabs.h}`
- Test: `tests/EngineTests.cpp`, `tests/GoldenTests.cpp`

**Interfaces:**
- Consumes: `Param`, `Values`, `defs`, `db`, `mix`, `sanitize` (Task 2).
- Produces:
  - `struct Chunk { float* ch[2]; const float* detector; int n; };` (n ≤ 16)
  - `class Module { public: virtual ~Module() = default; virtual void prepare(float sampleRate) = 0; virtual void configure(const Values& v) = 0; virtual void process(Chunk& c, const Values& v) = 0; };`
  - `struct Impulse { uint32_t length; std::array<float,2048> data; char name[96]; };` und `class IrExchange { public: void publish(const Impulse&); const Impulse& current() const; uint64_t token() const; /* Triple-Slot wie Rig::publish */ };`
  - `bool decodeIR(const std::vector<uint8_t>& bytes, Impulse& out);` (Prototyp-Verhalten)
  - `struct Tuner` wie `pitch.h` (`prepare`, `feed`, `frequency`, `enabled`).
  - `class Engine { public: Engine(IrExchange&, Tuner&); void prepare(float sampleRate); void process(const Values& target, const float* inL, const float* inR, float* outL, float* outR, int n); float inputPeak() const; float outputPeak() const; Module& slot(Section s); };` – `inR`/`outR` dürfen `nullptr` sein, Ein- und Ausgangspuffer dürfen identisch sein.
- Ablauf in `Engine::process` (muss dem Prototyp folgen, sonst scheitert der Golden-Test): FTZ/DAZ setzen; Tuner füttern; diskrete Parameteränderung bei `tick != 0` → sofort `configure`; dann in Stücken bis zur nächsten 16er-Grenze: bei `tick == 0` geglättetes `configure` (Glättung `1-exp(-16/(0.006*sr))`); pro Stück Eingang sanitisieren, ×Input, Detektor = max(|L|,|R|)·Input, Eingang sichern (für Bypass), FX1, DI kopieren, FX2, Amp, Cab, EQ, Solo-Mix mit DI, FX3 (stereo), Master (Output-Gain, Soft-Clip ab 0.85, Bypass = Roh-Eingang), Ausgabe mono = (L+R)/2; Meter am Ende des Aufrufs.

- [ ] **Step 1:** Golden-Test schreiben: für `k ∈ {-2,-1,0..6}` (wie `tests/test.cpp` im Prototyp: -2 = Bypass, -1 = Preset 0 ohne FX1) Phrase durch Referenz und neue Engine in 128er-Blöcken; `REQUIRE(maxAbsDiff < 1e-5f)`. Zusätzlich Benutzer-IR (2-Sample-WAV aus Prototyp-Test) mit `Cabinet = 3`.
- [ ] **Step 2:** Engine-Tests schreiben (aus Prototyp `tests/test.cpp` und `tests/response.cpp` übertragen): sieben Raten 32–192 kHz; Stille → |y| < 1e-6; Bypass → Ausgabe bit-gleich Eingabe; DI-Null (Solo, Enhance 0 bzw. Blend 0, Output 0 dB → |x−y| < 1e-6); NaN/Inf im Eingang + 110 Zufalls-Parametersätze → endlich und |y| ≤ 1; Tuner auf 46.25/55/82.4/110/329.6/440 Hz < 7 Cent; jeder der 55 Parameter ändert die Ausgabe (RMS-Differenz > 1e-6, Basis wie `response.cpp`); vier Auswahl-Parameter paarweise verschieden; elf inaktive Abhängigkeiten ohne Wirkung (< 1e-6); Presets bei Blockgröße 1 vs. 511 < 1e-6; wechselnde Gain/Body/Amp-Werte bei Blockgrößen 1/7/64/128/511/1024 < 1e-7.
- [ ] **Step 3:** Review-Focus-Tests schreiben: (a) In-place: `process(v, buf, buf, buf, buf, n)` == getrennte Puffer; Mono-Eingang (`inR = nullptr`) mit Stereo-Ausgang endlich und L-Kanal == Referenz; (b) `prepare(48000)`, dann ein Aufruf mit n = 8192, dann `prepare(96000)` und erneut → endlich; (c) `decodeIR` lehnt 45-Byte-Datei, falsche Bit-Tiefe, NaN-Samples und > 32 MB ab, `IrExchange` behält vorherige IR; (d) 1 s Phrase, dann 5 s Stille → kein Ausgabe-Sample ist subnormal (`std::fpclassify != FP_SUBNORMAL`).
- [ ] **Step 4:** `ctest --preset release -R "Golden|Engine"` → FAIL.
- [ ] **Step 5:** Kern und Legacy-Module implementieren: `dsp.h` aufteilen – `Front::di` → `LegacyDI`, `Front::drive` (Gate + Pedal) → `LegacyPedals`, `Front::amp` → `LegacyAmp`, Cab-Teil von `Channel::process` inkl. Room/CabMix/CabLevel und IR-Wechsel aus `Engine::cabinet` → `LegacyCab`, EQ-Bänder → `LegacyEq`, `Engine::fx` → `LegacyPost`. Je Modul zwei Kanalzustände; Kanal 1 nutzt `side = +1`, Kanal 0 `side = -1` wie im Prototyp.
- [ ] **Step 6:** Tests → PASS. Bei Golden-Abweichung: superpowers:systematic-debugging, Stufe für Stufe gegen die Referenz vergleichen.
- [ ] **Step 7:** Commit `feat(core): Modul-Kette mit Legacy-Port des Prototyps`.

### Task 5: Plugin-Prozessor mit Parametern, Zustand, Presets, IR und Demo-Loop

**Files:**
- Modify: `Source/plugin/PluginProcessor.h/.cpp`
- Create: `Source/plugin/ParameterLayout.h/.cpp`, `Source/plugin/StateIO.h/.cpp`, `Source/plugin/DemoLoop.h/.cpp`; BinaryData-Ziel `StrataAssets` (phrase.pcm, PNGs aus `privat/prototyp-0.2/Strata/assets/`, Icon)
- Test: `tests/ProcessorTests.cpp`

**Interfaces:**
- Consumes: `Engine`, `IrExchange`, `Tuner`, `decodeIR`, `defs`, `preset`, `programName`.
- Produces:
  - `juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();` – `steps == 1` → `AudioParameterBool`, `steps > 1` → `AudioParameterChoice` (Optionen aus `option()`), sonst `AudioParameterFloat` mit `NormalisableRange(min,max)`, Default `def`, Text über `format()`; `ParameterID{ defs[i].id, 1 }`; `Bypass` liefert `getBypassParameter()`.
  - `class StrataProcessor : public juce::AudioProcessor` mit `juce::AudioProcessorValueTreeState& parameters();`, `bool loadImpulse(const juce::File&, juce::String& error);`, `juce::String impulseName() const;`, `strata::Tuner& tuner();`, `float inputPeak() const; float outputPeak() const;`, `void setDemoLoop(bool); bool demoLoop() const;`, Programme 0–6.
  - Zustand (`StateIO`): ValueTree `STRATA` mit Attribut `version=1`, `program`, Kind APVTS-State, Kind `Impulse` (`name`, `length`, `data` als Base64 der Float-Werte). `bool restoreState(const void*, int, StrataProcessor&)` lehnt Ungültiges ab, ohne etwas zu ändern.
  - Busse: Eingang Mono oder Stereo, Ausgang Mono oder Stereo (`isBusesLayoutSupported`). Latenz 0, Tail 35 s.
  - Demo-Loop: nur wenn `wrapperType == wrapperType_Standalone`; ersetzt den Eingang durch die Phrase, bei Rate ≠ 48 kHz linear umgerechnet; Startzustand aus.

- [ ] **Step 1:** Tests schreiben: 55 Parameter, IDs == `defs[i].id`; Zustand speichern/laden inkl. IR und Programm ergibt identische Parameterwerte und IR-Daten; zufällige Bytes und abgeschnittener Zustand → `setStateInformation` ändert nichts; `setCurrentProgram(1)` + `processBlock` == `Engine`-Render von `preset(1)` (gleiche Eingabe, < 1e-6); Layouts Mono→Stereo, Stereo→Stereo, Mono→Mono unterstützt, 5.1 abgelehnt; `loadImpulse` mit kaputter Datei → `false`, Fehlermeldung nicht leer, alte IR bleibt.
- [ ] **Step 2:** Tests → FAIL.
- [ ] **Step 3:** Implementieren. `processBlock`: `juce::ScopedNoDenormals`, Rohwerte aller 55 Parameter in ein `Values` (Ablesen der `std::atomic<float>*` aus `getRawParameterValue`, einmal pro Block), dann `Engine::process`. Automation wirkt pro Block mit 16-Sample-Glättung (bewusste Abweichung vom Prototyp, der Blöcke an Ereignissen teilte).
- [ ] **Step 4:** Tests → PASS.
- [ ] **Step 5:** pluginval lokal: `pluginval.exe --strictness-level 5 --validate build/Strata_artefacts/Release/VST3/Strata.vst3` → Exitcode 0. pluginval v1.0.4 vom offiziellen GitHub-Release nach `privat/tools/` laden.
- [ ] **Step 6:** Commit `feat(plugin): Parameter, Zustand, Presets, IR-Laden und Demo-Loop`.

### Task 6: Offline-Renderer `strata-render`

**Files:**
- Create: `tools/strata-render/Main.cpp`, `tools/strata-render/Args.h/.cpp`
- Test: `tests/RenderArgsTests.cpp`, CTest-Eintrag `render_phrase`

**Interfaces:**
- Consumes: `Engine`, `IrExchange`, `Tuner`, `defs`, `preset`, `decodeIR`.
- Produces: Konsolenprogramm `strata-render <in.wav> <out.wav> [--preset N] [--set <id>=<wert>]... [--block N] [--ir <datei.wav>]`. Ausgabe 32-Bit-Float-Stereo-WAV mit der Eingangsrate; Eingang Mono oder Stereo. Fehler → Meldung auf stderr, Exitcode 2. `struct RenderArgs { std::string in, out, ir; int preset = 0; int block = 128; std::vector<std::pair<std::string,float>> sets; }; std::optional<RenderArgs> parseArgs(int argc, const char* const* argv, std::string& error);`

- [ ] **Step 1:** Tests schreiben: gültige Argumente → alle Felder gesetzt; unbekannte `--set`-ID, `--preset 9`, `--block 0`, fehlende Ausgabe → `nullopt` mit Fehlertext.
- [ ] **Step 2:** Tests → FAIL. **Step 3:** Implementieren (`juce_add_console_app`, WAV über `juce::AudioFormatManager`). **Step 4:** Tests → PASS.
- [ ] **Step 5:** CTest `render_phrase`: Phrase als WAV (im Test erzeugt) rendern, Exitcode 0, Ausgabedatei 320000 Frames.
- [ ] **Step 6:** Commit `feat(tools): Offline-Renderer strata-render`.

### Task 7: Oberfläche nach Prototyp-Vorbild in JUCE

Muster-Suche (ui-consistency:finding-patterns, 13.12.2026): Das neue Projekt hat noch keine Oberfläche und kein Theme.
Referenz ist die Oberfläche des Prototyps 0.2 (`privat/prototyp-0.2/Strata/src/editor.cpp`, Screenshots `Pruefung/Ansichten/1–6.png`).
Entscheidung: deren Aufbau und Optik werden 1:1 nach JUCE übertragen; aus dem Petrucci-Aufbau kommt in Phase 0 nur der
Rechtsklick-Bypass auf den Reitern dazu. Gate, Transpose und Doubler wandern erst mit ihren neuen Modulen (Phase 3/4) in die
globale Leiste. Danach ui-consistency:planning, implementing, verifying; vor „fertig“ Impeccable-Kritik und Politur.

Checkliste – Strata-Editor (6 Seiten) gegen „Rig-Seite“ (Kopf, Reiter, Bühne links, Bedienfeld rechts, Fußleiste) – von
Prototyp 0.2, 1 Familie ohne weitere Mitglieder (neues Projekt), gelesen 2026-12-13:

- [x] Seitenhalter – ein Inhalt im Raster 1120 × 686, per Transform skaliert (0.75–2.0, Ziehen an der Ecke; Größe bleibt je Instanz gemerkt), Seitenverhältnis fest – Referenz (Ebene 3); S/M/L-Tasten entfallen (kein Platz im Referenz-Layout)
- [x] Kopfleiste 76 px – Logo; Preset-Leiste mit Pfeilen, Nummer, Name, Änderungs-Stern und Aufklappliste; Laden/Speichern (`.strata`); TUNER; AUDIO SET nur im Standalone (öffnet den JUCE-Audiodialog; im VST3 die Kennung „V S T 3“); BYPASS mit Power-Symbol, aktiv in Ember – Referenz
- [x] Reiterzeile 69 px – 6 gleich breite Reiter mit Symbol und Namen, aktiv: warmer Verlauf und 3 px Ember-Unterstrich; Sektion aus: Symbol durchgestrichen, Name gedimmt; Pfeil zwischen Reitern; Rechtsklick schaltet die Sektion – Referenz, Rechtsklick aus der Spec (Petrucci-Aufbau)
- [x] Bühne links 463 px – Titel 32 px fett, Power-Taste 43 × 40 daneben (an: Ember auf dunklem Rot), Feldlinien-Hintergrund, Blender-Bild 435 × 276, Auswahlfeld 331 × 47 mit Kategorie darüber (FX1–CAB); EQ: Kurve + FLATTEN EQ; FX3: Beschriftung – Referenz
- [x] FX1 ab Phase 1: Bild 287 × 182, darunter zwei Auswahlfelder (YOUR PICKUP bei y 274, TARGET PICKUP bei y 362, Kategorie je 20 px darüber), Entwurfs-Hinweis in noteSize darunter; rechts 4 + 3 Drehregler im Abstand 144 px, Reihen bei y 91 und 260; Profilnamen höchstens 26 Zeichen – Prüfung durch zweiten Agenten, 13.12.2026
- [x] Bedienfeld rechts – 3 × 2 Drehregler-Raster (Abstand 202 / 169 px; Name 15 px fett, Wert 13 px gedimmt), Trennlinie bei y 514, untere Zeile je Seite: DI MIX-Schieber + DI SOLO; GATE/BOOST-Tasten; Modellbeschreibung; LOAD IR + IR-Name; DECAY-Schieber – Referenz
- [x] EQ-Seite – 8 senkrechte Fader im Abstand 73 px mit Skala, Bandname oben, Wert unten – Referenz
- [x] Fußleiste 79 px – INPUT kleiner Regler, Wert, Pegelbalken links; A / B / COPY A > B in der Mitte, bei TUNER stattdessen Note, Hz, Cent; OUTPUT gespiegelt rechts – Referenz
- [x] Bedienung – Regler senkrecht ziehen, Shift fein, Mausrad, Doppelklick = Standardwert, Hover färbt Ember; jede Änderung als Host-Geste über APVTS-Attachments; nur Standalone: DEMO-Schalter in der Fußleiste rechts neben COPY (im Kopf kein Platz) – Referenz-Verhalten (Prototyp-Schnellstart, Teil 03); Demo aus der Spec
- [x] Farben, Schrift und Bereichsmaße nur über `Source/ui/Theme.h` (Feinkoordinaten im Basisraster bleiben Literale aus der Referenz) (neu, einziger Ort, Werte aus `editor.cpp`) – Vorschlag, da kein Theme
- [x] nicht übernommen: GDI+-Zeichenroutinen, Trefferliste, eigene Fenster-/Tastaturbehandlung (JUCE-Komponenten, LookAndFeel und Attachments statt dessen)

**Files:**
- Modify: `Source/plugin/PluginEditor.h/.cpp`, `Source/plugin/PluginProcessor.h/.cpp` (A/B-Speicher)
- Create: `Source/ui/Theme.h`, `Source/ui/StrataLookAndFeel.h/.cpp`, `Source/ui/Header.h/.cpp`, `Source/ui/SectionTabs.h/.cpp`, `Source/ui/Pages.h/.cpp`, `Source/ui/Footer.h/.cpp`
- Test: `tests/EditorTests.cpp`

**Interfaces:**
- Consumes: `StrataProcessor` (Task 5), `Section`, `sectionSwitch`, `format`, `option`, `programName`.
- Produces: `class StrataEditor : public juce::AudioProcessorEditor { public: void showSection(strata::Section); strata::Section currentSection() const; int attachedParameterCount() const; };`
  Prozessor ergänzt: `void selectSlot(int slot); int activeSlot() const; void copyAToB();` (A/B als zwei Zustands-Schnappschüsse).

- [ ] **Step 1:** Tests schreiben (`juce::ScopedJuceInitialiser_GUI`): Editor erzeugen; `attachedParameterCount() == 55`; `showSection(Section::Cab)` → `currentSection() == Section::Cab`; Rechtsklick auf Reiter AMP setzt `amp_on` auf 0; A/B: Wert in A ändern, B wählen, A wählen → Wert wieder da.
- [ ] **Step 2:** Tests → FAIL. **Step 3:** Implementieren. **Step 4:** Tests → PASS.
- [ ] **Step 5:** Standalone starten, alle sechs Seiten per Screenshot gegen die Checkliste prüfen (Überlappungen, abgeschnittene Texte, Skalierung S/M/L). Impeccable-Kritik, Befunde beheben.
- [ ] **Step 6:** Commit `feat(ui): Oberfläche nach Prototyp-Vorbild mit Sektionen, Presets, A/B und Tuner`.

### Task 8: CI, Doku und Phasenabschluss

**Files:**
- Create: `.github/workflows/build.yml`, `docs/Schnellstart.md`
- Modify: `README.md`

- [ ] **Step 1:** Workflow: `windows-latest`, Checkout, `cmake --preset default`, `cmake --build --preset release`, `ctest --preset release --output-on-failure`, pluginval v1.0.4 laden und Stufe 5 laufen lassen, Artefakte `Strata.vst3` und `Strata.exe` hochladen. Bei GUI-Problemen im Runner nur dort `--skip-gui-tests`.
- [ ] **Step 2:** README (Bauen mit Visual Studio Community 2026 + CMake, Tests, Renderer, Lizenz), `docs/Schnellstart.md` (Installation VST3/Standalone, ASIO-Auswahl, Demo-Loop, Grenzen dieses Stands).
- [ ] **Step 3:** superpowers:verification-before-completion: kompletter Build, alle Tests, pluginval, Renderer; Ergebnisse im Bericht.
- [ ] **Step 4:** code-review über den Branch, Befunde beheben.
- [ ] **Step 5:** Prüfung auf private Daten (`git grep` nach Name, E-Mail, `privat`, Pfaden unter `C:\Users`), dann GitHub-Repo `strata` (öffentlich) anlegen, `main` und `phase-0-fundament` pushen, CI grün abwarten.
- [ ] **Step 6:** Prüfliste für den Projektinhaber: VST3 in der eigenen DAW laden, Standalone mit dem eigenen ASIO-Interface, Demo-Loop, Latenzgefühl.
