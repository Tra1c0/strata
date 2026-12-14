# Strata Capture Lab · Dateivorschau 01

Das Lab sucht spielbare Strata-Presets anhand eines isolierten Gitarrensignals. Es verwendet den DSP-Kern von 0.4.3 offline. Cubase kann ASIO behalten. Für das Abhören im Browser muss Windows einen verfügbaren Ausgang haben. Bei exklusiv gesperrtem Ausgang die Wiedergabe in der DAW beenden und den Treiber dort freigeben.

## Windows

1. Das vollständige Paket in einen beschreibbaren Ordner entpacken. Strata-Lab.exe neben dem Ordner data starten. Das Konsolenfenster führt durch den Import.
2. **1** vergleicht eine produzierte Gitarrenspur mit Kandidaten auf der Strata-Demo. **2** verwendet dafür eine eigene trockene DI als unabhängige Probe. **3** erwartet den Ausgang einer Amp-Kette und exakt denselben Take vor dieser Kette.
3. Zuerst das Ziel öffnen. Eine Stelle mit sechs Sekunden Spielzeit und unterschiedlichen Anschlägen wählen. Bei Stereo jeweils einen Kanal wählen. Bei 2 und 3 folgt die DI. Bei 3 müssen beide Exporte dieselbe Rate und denselben Start haben. Eine separat eingespielte Wiederholung zählt als Modus 2.
4. Zum Suchen die Frage nach festen Reglern mit 0 beantworten. Der Trim-Vorschlag für eine eigene DI ist eine grobe Spitzenschätzung. Den korrekten bekannten Strata-Input bevorzugen. 0 dB entspricht einer unveränderten Übergabe an Strata. Die WAV bleibt unverändert.
5. Die Ausgabe erscheint in einem neuen Unterordner von Ergebnisse. Start.html öffnet den Blindvergleich. Die Tasten 0 bis 3 wechseln zwischen Ziel und drei Varianten. Ähnlichkeit und Vorliebe getrennt angeben, dann auflösen. „Befund mit Wahl speichern“ schreibt die Entscheidung über die Downloadfunktion des Browsers. Ohne Export wird die Wahl verworfen.
6. Zum Gegenhören ein weiteres Riff mit identischem Signalweg wählen, die Frage nach festen Reglern mit 1 beantworten und die bisherige manifest.json öffnen. Die drei Reglerstände einschließlich Input bleiben gleich. Die Buchstaben werden neu ausgelost. Gleiche Fenster sind eine Wiederholung. Andere Fenster garantieren keine unabhängige Aufnahme.
7. Gewünschte .strata-Datei in Strata 0.4.3 öffnen. Vorher ungesicherte Einstellungen speichern, Abhörlautstärke reduzieren und Input für die Live-DI kontrollieren. Der Lautheitsabgleich betrifft ausschließlich die Hörproben.

Die Eingaben müssen RIFF-WAV mit 44,1, 48, 88,2 oder 96 kHz sein. Mono und Stereo, PCM 16/24/32 sowie Float 32/64 sind vorgesehen. Die Analyse arbeitet bei 48 kHz mit bis zu einer halben Sekunde Vorlauf. Stereo wird kanalweise verarbeitet. Bei einem ganzen Mix oder einer gedoppelten Gitarre können Bass, zweite Gitarre, Raum und Mastering das Ergebnis bestimmen. Ein unbekannter Amp lässt sich aus einem fertigen Track nicht eindeutig rekonstruieren.

**Lokal halten** – Start.html enthält Audio. Presets können NAM-Modelle enthalten. manifest.json enthält Parameter, Prüfsummen der dekodierten Fenster, Messwerte und den Blindschlüssel. Zum Weitergeben zuerst FUER-CLAUDE.md und gaps.json prüfen. Es gibt keinen Upload und kein automatisches Training. Zum Löschen den Ergebnisordner und ggf. den separaten Browser-Download entfernen.

## Bauen

CMake ab 4.2, C++20, Git und die in cmake/Dependencies.cmake fixierten Quellen. Unter Windows zum Beispiel Visual Studio 2022 x64 mit C++ und aktuellem Windows-SDK verwenden. Linux benötigt OpenSSL-Entwicklungsdateien. Ein eigenes Build-Verzeichnis reservieren.

```sh
cmake -S . -B build/lab -DSTRATA_LAB_ONLY=ON
cmake --build build/lab --config Release --target StrataLab
```

Der Schalter ist standardmäßig aus. Der Lab-Build überspringt JUCE und Catch2. Die EXE befindet sich bei Visual Studio typischerweise unter build/lab/tools/capturelab/Release. Für den portablen Ordner die EXE nach privat/Lab/ kopieren und den folgenden Befehl im Repo ausführen.

```sh
python -m tools.capturelab stage --models privat/Models --out privat/Lab/data
```

Die beiden Amp-only-Captures aus [NAM_models](https://github.com/pelennor2170/NAM_models/tree/944ca6718581c60cc5365586d2f378d740e181f3) lokal mit den in [gen2.json](../rigmatch/gen2.json) genannten Originalnamen bereitstellen. Die Zuordnung ist Helga B 6505+ Red ch - NoBoost für Obsidian-II und Helga B 5150 BlockLetter - Boosted für Alloy. Lizenz GPLv3 gemäß README und COPYING dieser Quelle. Beide Hinweise mitführen. Das Skript prüft SHA-256 und kopiert lokal. Es lädt keine Gewichte herunter.

## CLI und Prüfungen

Python 3.10+ ist optional. Der Wrapper ruft Strata-Lab mit eingebettetem Engine-Renderer auf. Die Eingabepfade werden bei Wiederholung erneut übergeben, weil das Manifest keine privaten Dateipfade speichert.

```sh
python -m tools.capturelab reference --engine privat/Lab/Strata-Lab.exe --target privat/guitar.wav --out privat/r1
python -m tools.capturelab pair --engine privat/Lab/Strata-Lab.exe --dry privat/in.wav --wet privat/out.wav --out privat/p1 --start 2 --trim 0
python -m tools.capturelab replay --engine privat/Lab/Strata-Lab.exe --run privat/p1 --dry privat/in2.wav --wet privat/out2.wav --out privat/p2
python tools/capturelab/test_lab.py privat/Lab/Strata-Lab.exe privat/Lab/data
```

Bei reference sind --probe und --probe-start optional. Die Schalter --target-channel und --dry-channel sind einsbasiert. Beim synthetischen Test ohne Datenordner läuft nur die Timingprüfung. Für die native CLI gelten folgende Positionsargumente.

```text
Strata-Lab DATA ZIEL.wav DI.wav|demo NEUER_ORDNER START_S DI_START_S|pair TRIM_DB [ZIEL_KANAL DI_KANAL [manifest.json]]
Strata-Lab --timing DI.wav ZIEL.wav
```

Die [Übergabe](../../docs/handoff/2026-12-14-capture-lab.md) beschreibt Messverfahren, Einschränkungen und die nächsten Entwicklungsschritte.
