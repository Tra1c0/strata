# Capture Lab · Erste Dateivorschau

Basis a2705fd auf phase-2-amp-z0ovvx · [Auftrag](../capture-lab/Bauauftrag.md) · [Bedienung, Build und Tests](../../tools/capturelab/README.md)

## Was ist neu?

Ein separates Konsolenprogramm mit Windows-Dateidialogen und lokalem Browser-Vergleich. Der normale Amp, seine Parameter und der Installer bleiben unverändert. CMakeLists.txt und cmake/Dependencies.cmake enthalten den optionalen Build STRATA_LAB_ONLY. Der C++-Kern ruft Engine direkt auf. Damit benötigen Spieler keine Python-Installation. Die optionale Python-Schnittstelle in tools/capturelab/__main__.py übernimmt stage, reference, pair und replay.

| Datei in tools/capturelab | Verantwortung |
| --- | --- |
| Lab.cpp | WAV-Import, DSP, Kandidaten, Vergleich, Preset v3, SHA-256 und Berichte |
| Signal.h | Offline-Umrechnung auf 48 kHz, vierfache Spitzenabschätzung |
| Timing.h | Drei lokale Korrelationen der Wellenform, Polarität, Konflikte und grobe Prüfung bei Verzerrung |
| Measures.h | Pegel, Spitzenfaktor, 10-ms-Dynamik, geschätzte Anschläge und Bassausklang |
| result.html | Eingebettete Mono-Hörproben, Blindumschaltung und manueller Export der Wahl |
| test_lab.py | Synthetische Timing- und Integrationstests ohne private Aufnahme |

## Interpretation

Der Vergleich verwendet je Durchlauf sechs Sekunden. Die Wellenformprüfung sucht bis ±150 ms in drei Teilfenstern. Bei eindeutiger hoher Übereinstimmung sind Versatz und Polarität messbar. Widersprüche oder nur teilweise starke Treffer sperren die Paarwertung. Bei verzerrtem Material wird ersatzweise die logarithmische Hüllkurve im 10-ms-Raster geprüft. Mehrdeutige Maxima führen zur reinen Klangfarbenwertung. Bei Versatz werden Randbereiche in beiden Hörsignalen ausgeblendet. Es gibt keine automatische Freigabe für Training.

Precision verwendet den vorhandenen DSP. Obsidian-II und Alloy verwenden die zwei bereits in gen2.json spezifizierten Amp-Captures mit nachgeschalteter Strata-Box. Die Suche vergleicht drei Familien, bei plausiblen Paaren zusätzlich Touch 100 bei Obsidian-II und gegebenenfalls Gain ±7 Punkte, dann eine andere Box und einen geglätteten EQ-Schritt bis ±2 dB. Der Input-Trim bleibt pro Lauf fest. Alle Versuche stehen in trials. Ein eingefrorener Lauf übernimmt die drei gespeicherten Zustände und bewertet sie erneut. Die Kandidaten werden separat pro Familie optimiert.

Die Reihenfolge beruht auf dem gewichteten mittleren absoluten Abstand von 19 Terzbändern zwischen 125 Hz und 8 kHz, bezogen auf die mittleren Bänder von 400 Hz bis 2,5 kHz. Bei plausiblem Timing kommen viermal eins minus Hüllkurvenkorrelation hinzu. Die Grenzwerte für schwache und ähnlich platzierte Kandidaten sind Heuristiken. Das Ergebnis ist keine kalibrierte Wahrscheinlichkeit. Merkmale in stats werden separat protokolliert. Weniger als drei erkannte Ereignisse bleiben für Median und Streuung unbestimmt. Das leise Perzentil ist kein Nachweis von Rauschen. Detailbericht und Blindschlüssel bleiben lokal.

## Prüfung und offene Grenzen

- Linux-CMake-Build und Windows-x64-Build mit MinGW. Windows-Kommandozeile unter Wine geprüft. Die Dateidialoge und Cubase unter echtem Windows mit Hardware stehen aus.
- Synthetische Verzögerungen einschließlich negativer Lags und Polaritätswechsel, Versatzsprung, fremdes Signal, periodisches Signal, Stille, Stereo-Kanalwahl bei 44,1 kHz, bestehender Ausgabeordner, XML-Import und unveränderte Presets im Wiederholungslauf. Zusätzliche lokale Kontrolle über StrataProcessor mit allen 113 Parametern. Offline-Browserprüfung von Start, Umschalten, Wahl, Auflösung und Export.
- Die bekannte Kette lässt sich im eigenen Suchraum wiederfinden. Ein zweiter Ausschnitt kann wegen mehrdeutiger Anschläge trotz hoher Korrelation auf die reine Klangfarbe zurückfallen. Der Hörvergleich dient der eigenen Bewertung. Ein Hörurteil und ein Nachweis für unbekannte Fremdamps stehen aus.
- AP1 ist teilweise umgesetzt. Offen bleiben umfangreichere Suche, irreguläre Drift, Wahl mehrerer Stellen, robustere Messung von Stops, Stereo und Effekten, Cache und Fortsetzung, komplette Dateihashes, Rechte- und Routingeingabe, präzisere Fehlerkarten und Tests mit unabhängigen Quellen. Die anfängliche WAV-Vorschau verarbeitet eine isolierte Spur. Eine gemischte Produktion erfordert weitere Prüfung.
- Nächste Probe mit unabhängigen freigegebenen DIs durchführen. Regler beim zweiten Durchlauf einfrieren. Treffer, Enthaltungen und falsche Zuordnungen getrennt ausweisen. Besonders Touch gegen einfache Gain-Reduktion vergleichen. Bei Mehrdeutigkeit den Befund offen halten. Vor einer DSP-Änderung [Lückenprotokoll](../capture-lab/Lueckenprotokoll.md) anwenden.
- AP2 Strata Tap, AP3 VST3-Host, AP4 Präferenzlernen und AP5 Training bleiben offen. Bei parallelen Arbeiten zuerst die beiden CMake-Dateien und CLAUDE.md zusammenführen. Private Ergebnisse, Gewichtedateien, individuelle Presets und Audiomaterial außerhalb der Versionsverwaltung aufbewahren.
