# Strata

Guitar amp and effects suite for Windows (VST3 and standalone with ASIO), focused on djent.
Fixed signal chain: **FX1 → FX2 → Amp → Cab → EQ → FX3**. FX1 holds a DI enhancer that moves
average pickups and old strings towards the sound of professional pickups.

Status: rebuild on JUCE 9 in progress (phase 0). The previous prototype 0.2.0 lives on as
reference code in `reference/strata-0.2/`.

- Design: [docs/superpowers/specs/2026-12-13-strata-1.0-design.md](docs/superpowers/specs/2026-12-13-strata-1.0-design.md)
- Current plan: [docs/superpowers/plans/2026-12-13-phase-0-fundament.md](docs/superpowers/plans/2026-12-13-phase-0-fundament.md)

## Build (Windows x64)

Needs Visual Studio 2022 or 2026 with the C++ desktop workload, CMake 4.2 or newer and Git.
JUCE 9.0.7 and Catch2 are fetched by CMake.

```powershell
cmake --preset default
cmake --build --preset release --parallel
ctest --preset release
```

Outputs: `build/Strata_artefacts/Release/VST3/Strata.vst3`, `build/Strata_artefacts/Release/Standalone/Strata.exe`
and the offline renderer `build/strata-render_artefacts/Release/strata-render.exe`:

```powershell
strata-render in.wav out.wav --preset 1 --set amp_gain=70
```

Page renders for visual review: `build/Release/StrataTests.exe "[.snapshot]"` writes PNGs to `%TEMP%/strata-snapshots`.

User guide (German): [docs/Schnellstart.md](docs/Schnellstart.md).

## License

AGPL-3.0-only, see [LICENSE](LICENSE). Third-party components: [THIRD_PARTY.md](THIRD_PARTY.md).
