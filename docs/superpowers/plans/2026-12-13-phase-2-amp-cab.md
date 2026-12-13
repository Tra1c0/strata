# Phase 2 – Amp & Cab Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Der Amp-Slot spielt NAM-Captures (`.nam`), der Cab-Slot faltet zwei lange IRs ohne Latenz, beides
klickfrei austauschbar und im Projekt gespeichert.

**Architecture:** Neue Kernmodule ohne JUCE: `amp::Capture` (NAM-Kern + Resampler + Metadaten),
`amp::AmpSlot` (Prototyp-Amp oder Capture, Klangregelung danach, Überblendung), `cab::CabSlot`
(zwei IR-Slots über FFTConvolver). Übergabe vom Lade-Thread an den Audio-Thread über `core::Handoff<T>`
(zwei Atomics, keine Sperre). Der Prozessor (JUCE) lädt Dateien, baut die Objekte im Hintergrund und
speichert sie im Zustand Version 2.

**Tech Stack:** C++20, CMake ≥ 4.2, NeuralAmpModelerCore v0.6.2 (MIT) mit Eigen und AudioDSPTools in den
vom Tag festgelegten Commits, FFTConvolver `f2cdeb0` (MIT), JUCE 9.0.7, Catch2 3.16.1.

**Spec:** `docs/superpowers/specs/2026-12-13-phase-2-amp-cab-design.md`

## Global Constraints

- Lizenz AGPLv3; neue Bausteine nur MIT/BSD/zlib/MPL-2.0, feste Versionen über FetchContent, Eintrag in `THIRD_PARTY.md`.
- Engine und alle neuen DSP-Dateien ohne JUCE (`strata_core`).
- Kette FX1 → FX2 → Amp → Cab → EQ → FX3, Steuerraster 16 Samples (`ChunkSize`).
- Audio-Thread: kein `new`/`delete`, keine Sperre, kein Datei-Zugriff – auch beim Modell- und IR-Wechsel.
- Latenz bei 48 kHz mit 48-kHz-Capture: 0 Samples.
- Golden-Tests (`tests/GoldenTests.cpp`, Toleranz 1e-5) bleiben unverändert grün: Standardwerte aller neuen Parameter sind klangneutral.
- Fremde Captures und IRs nie ins Repo; Tests nutzen die MIT-Beispielmodelle aus `NeuralAmpModelerCore/example_models` über den FetchContent-Pfad.
- Ausgang normalisiert: Verstärkung = −18 dB − `loudness` (nur wenn das Capture `loudness` trägt).
- Gain-Regler im Capture-Modus: (amp_gain − 50) / 50 · 20 dB, also ±20 dB, 50 % = 0 dB.
- Klangregelung nach dem Capture: Bass Low-Shelf 150 Hz, Mid Peak 425 Hz (Q 0,7 bei Anhebung, 1,5 bei Absenkung), Treble High-Shelf 1,8 kHz, Presence High-Shelf 4 kHz, Master = Ausgangspegel.
- Box im Capture: `gear_type` ∈ {`full-rig`, `amp-cab`, `amp_cab`, `amp_pedal_cab`} überspringt die Cab-Stufe, außer „Box trotzdem nutzen“ ist an.
- Überblendung beim Modell- und IR-Wechsel: 20 ms.
- IR-Dateien: WAV beliebiger Rate, mono/stereo (→ Mitte), auf Host-Rate umgerechnet, auf 1 s gekürzt mit 10 ms Ausblendung, Pegel wie `decodeIR` normalisiert.
- UI-Texte Englisch (wie die bestehende Oberfläche), Doku Deutsch.

## Review Focus

- Capture mit 44,1 kHz Trainingsrate bei 48 kHz Host (oder umgekehrt): muss umgerechnet klingen und die Latenz melden. Test in Task 2.
- Kaputte, leere oder zu neue `.nam`-Datei (Version > 0.7.0, fehlende Gewichte): Fehlermeldung, altes Capture spielt weiter, kein Absturz. Test in Task 2.
- Capture laden, während der Host die Abtastrate wechselt: das neue Objekt passt nicht zur Rate und darf nicht gespielt werden. Test in Task 3.
- Projekt mit Capture öffnen, dessen Originaldatei gelöscht ist: klingt gleich, weil der Inhalt eingebettet ist. Test in Task 5.
- Host-Blockgröße größer als beim Laden angenommen (z. B. 2048 nach 128): kein Überlauf, weil die Engine nur 16er-Häppchen übergibt. Test in Task 3.

---

### Task 1: Abhängigkeiten einbinden

**Files:**
- Modify: `cmake/Dependencies.cmake`, `CMakeLists.txt`, `THIRD_PARTY.md`
- Test: `tests/CaptureTests.cpp` (neu, in `StrataTests` aufnehmen)

**Interfaces:**
- Produces: CMake-Ziel `strata_nam` (statische Bibliothek mit `NAM/*.cpp`, Include-Pfade NAM-Wurzel, Eigen, AudioDSPTools), CMake-Ziel `strata_fftconv`; Compile-Definition `STRATA_NAM_EXAMPLES="<nam_SOURCE_DIR>/example_models"` für die Tests.

- [ ] Step 1: Test `TEST_CASE ("NAM core loads the example LSTM", "[capture]")`: `nam::get_dsp (path (STRATA_NAM_EXAMPLES) / "lstm.nam")` ist nicht null, `GetExpectedSampleRate()` > 0.
- [ ] Step 2: Build schlägt fehl (Header fehlt).
- [ ] Step 3: FetchContent: NeuralAmpModelerCore `v0.6.2` (ohne Submodule), Eigen `bc3b39870ecb690a623a3f49149a358b95c5781d` (gitlab), AudioDSPTools `0827c6c2fc0deced568536142ea86f189e0b98a1`, FFTConvolver `f2cdeb0`. Eigene Ziele statt deren CMakeLists (die bauen Tools). `NAM_ENABLE_A2_FAST` definieren. MSVC: `/bigobj`, Warnungen der Fremdquellen aus.
- [ ] Step 4: Test grün, alle bisherigen Tests grün.
- [ ] Step 5: Commit.

### Task 2: `amp::Capture` – laden, Metadaten, Umrechnung

**Files:**
- Create: `Source/amp/Capture.h`, `Source/amp/Capture.cpp`
- Test: `tests/CaptureTests.cpp`

**Interfaces:**
- Produces:
  ```cpp
  namespace strata::amp {
  enum class Quality { Full, Lite };
  struct CaptureInfo { std::string name; double modelRate; bool cabIncluded; bool hasLoudness; double loudness;
                       bool hasInputLevel; double inputLevelDbu; bool slimmable; };
  class Capture {
  public:
      // Builds, resets and prewarms; may allocate and throw nothing. nullptr + error on failure.
      static std::unique_ptr<Capture> load (const std::string& json, double hostRate, Quality quality,
                                            double inputTrimDb, std::string& error);
      void process (const float* in, float* out, int n); // n <= ChunkSize, audio thread
      void reset();                                       // audio thread, clears state
      int latency() const;                                // host samples, 0 without resampling
      double hostRate() const;
      const CaptureInfo& info() const;
      float outputGain() const;                           // linear: db(-18 - loudness) or 1
      float inputGain() const;                            // linear: db(inputTrimDb)
  };
  float calibrationDb (const CaptureInfo&, bool enabled, double interfaceDbu); // interfaceDbu - inputLevelDbu
  bool isCabIncluded (const std::string& gearType);
  }
  ```
- [ ] Step 1: Tests:
  - `"capture matches the NAM reference runtime"`: `wavenet.nam` und `lstm.nam` bei Host = Modellrate, Rauschen 0,1 Effektivwert, 48000 Samples in 16er-Häppchen durch `Capture::process` vs. `nam::get_dsp` + `ResetAndPrewarm` + ein Block: Differenz < −80 dB relativ zum Referenzpegel.
  - `"capture reports metadata"`: `info().name` aus `metadata.name` (sonst leer), `hasLoudness` / `outputGain()` = `db(-18 - loudness)`.
  - `"gear type decides about the cab"`: `isCabIncluded` true für die vier Werte, false für `amp`, `pedal`, leer.
  - `"capture resamples a foreign rate"`: `lstm.nam` mit Host 44100 (Modellrate ≠ Host): `latency() > 0`, Ausgang endlich, 1-kHz-Sinus bleibt bei 1 kHz (Nulldurchgänge ± 1 %).
  - `"broken captures are rejected"`: `""`, `"{}"`, `{"version":"9.0.0",...}`, abgeschnittene Gewichte → nullptr, `error` nicht leer.
  - `"slimmable capture switches quality"`: `slimmable_container.nam` lädt mit Full und Lite, `info().slimmable` true, Ausgänge unterscheiden sich.
  - `"calibration offsets the input"`: `calibrationDb` = 12 − inputLevelDbu bei enabled, 0 sonst oder ohne `input_level_dbu`.
- [ ] Step 2: Tests rot.
- [ ] Step 3: Implementieren. JSON mit `nlohmann::json::parse` (ohne Ausnahme nach außen; alles in `try`). `nam::get_dsp(json)`; `SlimmableModel` per `dynamic_cast`, Full = 1.0, Lite = 0.0. Resampling nur wenn Modellrate bekannt, |Δ| > 0,5 Hz und `!SupportsArbitrarySampleRate()`: `dsp::ResamplingContainer<float, 1, 12>`, `Reset (hostRate, ChunkSize)`, Lambda als Member-`std::function` einmal gebaut. Sonst `ResetAndPrewarm (hostRate, ChunkSize)`.
- [ ] Step 4: Tests grün.
- [ ] Step 5: Commit.

### Task 3: `Handoff<T>` und `amp::AmpSlot`

**Files:**
- Create: `Source/core/Handoff.h`, `Source/amp/AmpSlot.h`, `Source/amp/AmpSlot.cpp`
- Modify: `Source/core/Params.h/.cpp` (amp_model 0…3, Eintrag 3 = „Capture“; neuer Schalter `cab_with_capture`), `Source/core/Engine.h/.cpp`
- Test: `tests/AmpSlotTests.cpp`

**Interfaces:**
- Consumes: `amp::Capture` (Task 2).
- Produces:
  ```cpp
  template <class T> class Handoff {          // one writer thread, the audio thread as reader
  public:
      void post (std::unique_ptr<T> next);    // writer; replaces an unclaimed pending object
      T* take();                              // audio; nullptr if nothing new or trash still full
      void retire (T* old);                   // audio; old object goes to the trash slot
      void collect();                         // writer; deletes the trash
      ~Handoff();                             // deletes pending and trash
  };
  namespace strata::amp {
  inline constexpr int CaptureModel = 3;      // amp_model value of the capture entry
  class AmpSlot final : public Module {
  public:
      Handoff<Capture>& captures();
      bool cabIncluded() const;               // audio thread: current capture carries a cab
      int latency() const;                    // current capture's latency
  };
  }
  // Engine: amp::AmpSlot& amp(); int latency() const;
  ```
- [ ] Step 1: Tests:
  - `"handoff passes objects without losing any"`: 1000 Posts aus einem Thread, Audio-Thread nimmt/retired, am Ende `collect()`; Zähler der Destruktoren = 1000.
  - `"amp slot plays the capture in capture mode"`: amp_model 3, Capture `wavenet.nam` gepostet, Bass/Mid/Treble/Presence 0 dB, Gain 50 %, Master 0 dB → Ausgang = Capture-Referenz · outputGain (< −80 dB Abweichung nach der Überblendung).
  - `"amp slot without capture passes the signal"`: amp_model 3 ohne Capture → Ausgang = Eingang.
  - `"switching captures does not click"`: zwei Captures, Wechsel mitten im Sinus; max. Sprung zwischen Nachbarsamples nicht größer als 2× der größte Sprung vor dem Wechsel; keine NaN.
  - `"no allocation on the audio thread"`: globaler `operator new`-Zähler im Test; während `Engine::process` inkl. `take()`-Wechsel bleibt er unverändert.
  - `"capture for another rate is ignored"`: Capture mit hostRate 44100 gepostet, Engine bei 48000 → wird retired, nicht gespielt.
  - `"full-rig capture bypasses the cab"`: Capture mit `cabIncluded`; Cab-Stufe beeinflusst den Ausgang nicht; mit `cab_with_capture` = 1 schon.
  - `"large host blocks"`: Engine mit 2048er Blöcken nach `prepare` → endlich, gleich wie 128er Blöcke.
- [ ] Step 2: Tests rot.
- [ ] Step 3: Implementieren. AmpSlot hält `legacy::LegacyAmp`; amp_model < 3 → Prototyp unverändert (Golden). Capture-Pfad Kanal 0, Kanal 1 = Kopie. Überblendung 20 ms linear zwischen altem und neuem Capture, danach `retire`. Tone-Stack-Biquads (`fx1/Biquad.h`) in `configure`. Engine fragt vor Slot 3 `amp().cabIncluded() && !v[CabWithCapture]` ab und überspringt dann den Cab.
- [ ] Step 4: Tests und Golden grün.
- [ ] Step 5: Commit.

### Task 4: Prozessor – Capture laden, Latenz, Einstellungen

**Files:**
- Modify: `Source/plugin/PluginProcessor.h/.cpp`
- Test: `tests/ProcessorTests.cpp`

**Interfaces:**
- Consumes: `Engine::amp()`, `Capture::load`.
- Produces: `bool loadCapture (const juce::File&, juce::String& error)` (message thread; liest Datei ≤ 16 MB, baut im Hintergrund über `juce::ThreadPool`, Ergebnis per Callback), `bool loadCaptureText (const juce::String& json, const juce::String& fileName, juce::String& error)` (synchron, für Zustand und Tests), `juce::String captureName() const`, `amp::CaptureInfo captureInfo() const`, `void setCaptureQuality (amp::Quality)`, `void setCalibration (bool enabled, double interfaceDbu)`; `setLatencySamples` nach jedem Wechsel; bei `prepareToPlay` mit neuer Rate wird das Capture aus dem gespeicherten Text neu gebaut.
- [ ] Step 1: Tests: `"processor loads a capture and switches to it"` (amp_model wird 3, Name gesetzt), `"processor reports resampling latency"`, `"processor rejects a broken capture and keeps the old one"`.
- [ ] Step 2–4: rot, implementieren, grün.
- [ ] Step 5: Commit.

### Task 5: Zustand Version 2

**Files:**
- Modify: `Source/plugin/PluginProcessor.cpp`
- Test: `tests/ProcessorTests.cpp`

- Zustand: `version` 2; Kind `Capture` mit `json` (Text), `file`, `quality`, `calibrated`, `interfaceDbu`; `Impulse`-Kinder für die IR-Slots (Task 7). Version 1 lädt weiter (kein Capture).
- [ ] Step 1: Tests `"capture survives save and load"` (Datei danach gelöscht, Klang gleich < −80 dB), `"version 1 state still loads"`.
- [ ] Step 2–4: rot, implementieren, grün.
- [ ] Step 5: Commit.

### Task 6: Amp-Seite und Einstellungen

**Files:**
- Modify: `Source/ui/Pages.cpp/.h`, `Source/ui/Footer.cpp` (Einstellungen), `Source/ui/Tooltips.h`
- Test: `tests/EditorTests.cpp`

- Amp-Seite: Auswahlfeld zeigt „Capture“ als Eintrag; Knopf „LOAD CAPTURE“ (`*.nam`), Zeile „Name · Amp / Amp + Cab“, Umschalter Full/Lite (nur bei slimmable sichtbar); Hinweis „Tone controls act after the amp“ in Capture-Modus. Cab-Seite zeigt bei Box im Capture „Cab included in capture“ und den Schalter „Use cab anyway“. Ohne Capture: „No capture loaded“.
- Einstellungen: „Calibrate input“ + „Interface level at 0 dBFS (dBu)“, Standard 12.
- ui-consistency: finding-patterns → adjusting → verifying für Amp- und Cab-Seite.
- [ ] Step 1: Test `"amp page offers capture loading"` (Knopf vorhanden, Label folgt `captureName()`).
- [ ] Step 2–4: rot, implementieren, grün.
- [ ] Step 5: Commit.

### Task 7: Cab mit zwei IR-Slots (FFTConvolver)

**Files:**
- Create: `Source/cab/ImpulseFile.h/.cpp` (WAV beliebiger Rate dekodieren, umrechnen, kürzen, normalisieren), `Source/cab/CabSlot.h/.cpp`
- Modify: `Source/core/Params.h/.cpp` (Slot-Parameter), `Source/core/Engine.cpp`, `Source/plugin/PluginProcessor.*`, `Source/ui/Pages.cpp`
- Test: `tests/CabTests.cpp`

- Parameter: `cab_a_on` (1), `cab_a_level` (dB −18…12, 0), `cab_a_pan` (−100…100, 0), `cab_a_delay` (ms 0…1, 0), `cab_a_phase` (0); `cab_b_on` (0), `cab_b_model` (0…3, 0), `cab_b_level`, `cab_b_pan`, `cab_b_delay`, `cab_b_phase`. Slot A Quelle = bestehendes `cab_model`. Pan als Balance (Mitte = beide 1,0), damit Golden gleich bleibt.
- Werkskurven laufen über den bisherigen `Fir` (Golden); eigene IR-Dateien über `TwoStageFFTConvolver` (Kopf 64, Schwanz 1024), im Hintergrund `init()`iert, per `Handoff` übergeben, 20 ms Überblendung.
- [ ] Step 1: Tests: `"long impulse convolves like direct convolution"` (1 s Rausch-IR, < −90 dB), `"impulse files are resampled and trimmed"` (44,1-kHz-Datei 2 s → 48000 Samples, Ausblendung), `"two slots mix with level, pan, delay and phase"`, `"centered slot A renders like the legacy cab"`, `"no allocation while swapping impulses"`.
- [ ] Step 2–4: rot, implementieren, grün.
- [ ] Step 5: Commit.

### Task 8: Messungen und Abschluss

- Bench `strata-render`-Option oder Test `[.bench]`: NAM in 16er-Häppchen vs. ganzer Block (A2.nam, wavenet_a1_standard.nam). Ergebnis in den Bericht; > 25 % Mehraufwand → eigener Folgeschritt „Engine stufenweise“.
- FX1-Hörbarkeit: Ziel-Pickup 1 gegen 6 durch Capture `wavenet_a1_standard.nam` (ohne Box) + Werkskurve, Differenz wie im Fehlerbefund.
- `THIRD_PARTY.md`, `README.md`, `docs/Schnellstart.md` (Capture laden, Lizenzhinweis TONE3000).
- CI grün (Windows, pluginval 5). Code-Review vor Push.
