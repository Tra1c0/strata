# Third-party components

| Component | Use | License | Source |
|---|---|---|---|
| JUCE 9.0.7 | Plugin framework, UI, audio I/O | AGPLv3 | https://github.com/juce-framework/JUCE |
| Steinberg ASIO SDK (bundled with JUCE) | ASIO in the standalone app | GPLv3 | https://www.steinberg.net/asiosdk |
| Steinberg VST3 SDK (bundled with JUCE) | VST3 format | MIT | https://github.com/steinbergmedia/vst3sdk |
| NeuralAmpModelerCore v0.6.2 | Runtime for `.nam` amp captures; its MIT example models are used in tests only (not shipped) | MIT | https://github.com/sdatkinson/NeuralAmpModelerCore |
| Eigen (commit bc3b398, pinned by NeuralAmpModelerCore v0.6.2) | Linear algebra for the NAM runtime | MPL-2.0 | https://gitlab.com/libeigen/eigen |
| AudioDSPTools (commit 0827c6c) | Lanczos resampler for captures trained at another sample rate (contains code from iPlug2 and Cockos WDL) | MIT; resampler files zlib-style iPlug2 license | https://github.com/sdatkinson/AudioDSPTools |
| FFTConvolver (commit f2cdeb0) | Zero-latency convolution of cabinet impulse responses | MIT | https://github.com/HiFi-LoFi/FFTConvolver |
| Catch2 v3.16.1 | Tests only | BSL-1.0 | https://github.com/catchorg/Catch2 |
| Airwindows (GrindAmp, FireAmp, LeadAmp) | Linear FIR terms of the legacy cabinets | MIT | https://github.com/airwindows/airwindows |
| Karoryfer Emilyguitar | Demo phrase and test fixture | CC0 1.0 | https://github.com/sfzinstruments/karoryfer.emilyguitar |

VST is a trademark of Steinberg Media Technologies GmbH. ASIO is a trademark of Steinberg Media Technologies GmbH.
Product names mentioned in documentation (for example pickup or plugin names) belong to their owners and
are used only to describe sound references. Strata contains no models, impulse responses or artwork from them.
