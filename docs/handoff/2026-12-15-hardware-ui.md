# Strata 0.4.5 · Hardware-Oberfläche

Basis 2721cb5 auf phase-2-amp-gen2. Die Änderung betrifft die Oberfläche der Gen-2-Version. Der Capture-Lab-Zweig ist getrennt. Es kommen keine Geräte, Audioroutings, Parameter oder Presets hinzu. Die drei direkten Amp-Tasten schreiben genau denselben Parameter wie das bisherige Auswahlfeld. Der Parameter amp_gen2 bleibt beim Modellwechsel unverändert. Für die neuen Amps die G2-Werksklänge oder GEN 2 wählen.

## Wo die Änderungen liegen

- Source/ui/DeviceArt.h zeichnet Gehäuse, Patina, Zeigerinstrument und die äußeren Boxen. AmplifierArt.h enthält Stahlgitter, Kupfer und Rauchglas. PedalArt.h zeichnet die sieben vorhandenen Pedale. Hardware.h enthält die gemeinsamen Werkzeuge. Die Grafik wird direkt in JUCE erzeugt. Es gibt keine eingebetteten Referenzbilder.
- Source/ui/Pages.cpp und Pages.h trennen die pro Auflösung zwischengespeicherten Flächen von den bewegten Teilen. Die Pegel kommen aus inputPeak und outputPeak. Die Zeiger sind dBFS-Spitzenanzeigen. Der Kompressor zeigt den Eingang der Kette, keine Gain Reduction. Die aufgedruckten Wellenformen sind dekorativ.
- Unter CAB zeigt MIC die Quellen A und B an den Seiten. Ein Klick öffnet den Mixer. Beide Ansichten lassen das gemeinsame Mikrofon in der Mitte bedienbar. Die Außenbilder bewegen sich entsprechend dem gemeinsamen Parameter cab_micedge. Die Ansicht ändert keine Routingwerte.
- Source/ui/StrataLookAndFeel.cpp zeichnet die Metallkappen, Zeiger, Fußtaster und den Netzschalter. Die vorhandenen Slider, Buttons und Attachments bleiben für die Bedienung zuständig.
- Source/ui/EqualizerPanel.h und Pages.cpp beschriften die bestehenden Link-Gruppen und zeigen den statischen Frequenzgang farbig. Dynamisches CHUG bleibt außerhalb der Kurve. Keine Änderung der Filter.
- docs/Schnellstart.md beschreibt die Bedienung. Die kurze Hilfe in tools/strata-render/Args.h berücksichtigt nun alle zehn Werksklänge.

## Prüfung und Grenzen

Die regulären EditorTests prüfen die direkte Modellwahl, beide Cab-Ansichten, Parameter, Gesten und Treffer in drei Größen. Der separate Screenshot-Test lässt sich auf dem Windows-Build mit folgendem Befehl erzeugen.

```powershell
build/Release/StrataTests.exe "render editor pages to images"
```

Die PNGs liegen in %TEMP%/strata-snapshots. Für die Sichtprüfung zusätzlich Plug-in und Standalone bei hoher Windows-Skalierung und in einem Projekt mit Automation durchgehen. Die Illustrationen sind eine eigenständige Annäherung an die Vorlagen. Zusätzliche Amps, weitere Effekte, getrennte Mikrofonachsen und zusätzliche Regler ohne DSP-Gegenstück wurden ausgelassen.
