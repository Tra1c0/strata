# Bauauftrag an Claude · Strata Capture Lab

**Status** Entwurf zur Umsetzung · Basis [Strata 0.4.3 / 588a3be](https://github.com/Tra1c0/strata/commit/588a3be4fd9d3655be7126ea2246ab75fac7c7a4) · Windows x64, JUCE 9, Cubase, VST3 und ASIO

## Auftrag

Baue ein lokales Werkzeug, mit dem ich beim Spielen verschiedene Amps vergleichen, Lieblingssounds markieren und in Strata wiederfinden kann. Ich will ein Riff einmal einspielen, durch mehrere Amps schicken und blind entscheiden, was sich besser durchsetzt. Das System soll dieselbe Performance, den Signalweg, verfügbare Reglerwerte und meine Entscheidungen nachvollziehbar sichern. Es soll auch mit einer gewöhnlichen Siebensaiter und nur einem Interface funktionieren.

**Beginne mit Arbeitspaket 1.** Liefere zwei ausführbare lokale Durchläufe. Eine einzelne produzierte Gitarrenspur startet die Referenzsuche. Eine DI und ihr tatsächlicher Amp-Ausgang starten die präzisere Paaranalyse. Beide liefern hörbare Kandidaten und ein [Entwicklungsprotokoll](Lueckenprotokoll.md). Danach folgen die automatisch gepaarten Aufnahmen aus Cubase. Ein erster Erfolg ist erreicht, wenn ich den Vorschlag nach einem Projektneustart auf einem anderen Riff beurteilen und Claude die verbleibenden Unterschiede zeigen kann. Halte pro Schritt in `docs/handoff/` fest, was implementiert wurde, wie es geprüft wurde und wo der erste hörbare Fehler bleibt. Aktualisiere den Verweis in `CLAUDE.md`.

## Was das Programm liefern muss

| Was ich anklicke | Was passiert | Voraussetzung |
| --- | --- | --- |
| **Sound merken** | Ein lokaler Eintrag mit abspielbarer Referenz, Notiz, Pegel, Amp, Box, Zeitmarken und optionalem Zustand. | Auch mit dem Ausgang allein möglich. |
| **Track als Ziel** | Importiere einen fertigen Gitarrenpart. Schätze geeignete Merkmale und suche ähnliche Strata-Rigs auf einer unabhängigen trockenen Probe. | Eine Referenzdatei genügt. Die Herkunft der Reglerwerte bleibt unbekannt. |
| **In Strata annähern** | Dieselbe DI wird durch verfügbare Strata-Rigs geschickt. Zeige die drei besten Kandidaten mit Blindvergleich und exportierbarem Preset. | Ein verifiziert zusammengehöriges Paar aus Eingang und Ausgang. |
| **Auswahl lernen** | Speichere pro Riff, ob ich A, B oder keinen Favoriten gewählt habe. Nutze das künftig zur Sortierung. | Explizite Bewertungen. Häufiges Spielen ist kein positives Label. |
| **Was fehlt?** | Pro Ziel das beste Ergebnis, die verbleibenden Unterschiede und den nächsten überprüfbaren Entwicklungsschritt zeigen. Auch „noch nicht bestimmbar“ ist ein Ergebnis. | Jeder Suchlauf, einschließlich Abbrüchen und schlechten Treffern. |

Ein **neues neuronales Capture** ist ein separater, bewusst gestarteter Vorgang in Arbeitspaket 5. Kein heimliches Training im Hintergrund. Ein Sound, eine exakte Plugin-Sicherung, ein Strata-Näherungspreset und ein neu trainiertes Modell müssen unterschiedliche Symbole und Dateitypen behalten.

## Entscheidung zur Architektur

Ein gemeinsames Aufnahme- und Analysemodul, ein schlankes Begleitprogramm **Strata Capture Lab** und **ein** zusätzliches Durchgangs-VST3 **Strata Tap** mit den Rollen IN und OUT. Das bisherige Strata bleibt als Amp benutzbar. Ein späterer Button in Strata öffnet das Lab oder lädt den gewählten Kandidaten. Keinen weiteren ASIO-Treiber entwickeln. Die Fenster des Lab müssen auch bei geschlossenem Editor korrekt weiter aufzeichnen können, solange die Instanzen aktiv und die Aufnahme freigegeben sind.

### Fall A · Ein fremder Amp als Insert in Cubase

```text
Hi-Z → Interface → ASIO → Cubase-Gitarrenspur
                           │
                           ├─ 1. Strata Tap / IN   → dry.wav
                           ├─ 2. gewählter Amp, optional Cab
                           ├─ 3. Strata Tap / OUT  → wet.wav
                           └─ übrige Inserts → Kanalfader → Monitor

Lab liest das abgeschlossene Paar. Cubase bleibt alleiniger ASIO-Client.
```

IN direkt vor den gewünschten Signalweg setzen und OUT direkt dahinter. Bei einem komprimierten oder angehobenen Event ist IN bereits bearbeitet. Es ist genau der Amp-Eingang. Optional zusätzlich die ursprüngliche Instrumenten-DI als dritte Datei verknüpfen. Wird nur die Amp-Stufe gesucht, Cab, Gate, Boost, Modulation und Raum während des Takes abschalten oder die Stufen einzeln erfassen. Bei fest eingebauter Box als Full Rig kennzeichnen. Bei unbekannter Box die Entscheidung offen lassen.

**Sofortversuch ohne neue Software:** In Cubase dasselbe Ereignis zweimal über denselben Zeitbereich exportieren, einmal vor dem Effektweg und einmal mit dem Amp. Gleicher Start, gleicher Vorlauf und genügend Nachlauf. 48 kHz, WAV Float32, ohne Normalisierung, Dither, Masterbearbeitung oder weitere Spuren. Clip-Gain, Fader, Pan-Law und mono/stereo beachten. Bei Bedarf Mono-Datei und isolierten Stereo-Return getrennt exportieren. Durch einen Bypass-Test prüfen, ob der erste Export den tatsächlichen Amp-Eingang in Pegel und Zeit trifft. Bei Unsicherheit nur als Referenz verwenden. Ein zweites Einspielen desselben Riffs eignet sich nicht als gepaarter Ausgang.

### Fall B · VST3 direkt im Lab

```text
Interface → ASIO → Lab-Eingang → IN → geladenes Amp-VST3 → OUT → Monitor
                         gespeicherte DI ↗
```

Das Lab ist hier der Host. Bei exklusivem Treiber Cubase vorher schließen oder Gerät freigeben. Für gespeicherte DIs ist ein Offline-Durchlauf ohne Echtzeit-ASIO möglich, sofern das Plugin Offline-Verarbeitung unterstützt. Der Host kann die vom Plugin veröffentlichten Parameter, Einheiten und den angebotenen Zustandsblock sichern. So lässt sich ein Original mit installiertem, lizenziertem Amp wieder laden. Ein undurchsichtiger State bleibt beim zugehörigen Plugin. Ein angezeigter normierter Wert von 0,7 beweist weder Gain 7 noch +7 dB.

### Fall C · Nur Standalone verfügbar

1. Zuerst nach einer VST3-Version oder einer eingebauten Dry/Wet-Exportfunktion suchen.
2. Falls das Interface gleichzeitig einen separaten Instrumenteneingang und einen isolierten Loopback-Rückweg bereitstellt, prüfen, ob Treiber und Anwendungen diese Kanäle gleichzeitig nutzen können. Nur den gewünschten Amp-Bus aufnehmen. Systemklänge, Click, Playback und DI dürfen im Return nicht mitlaufen.
3. Ein ASIO-Treiber kann exklusiv sein. Windows-Desktopaufnahme über WASAPI liefert dann oft kein ASIO-Signal. Niemals einen zweiten Zugriff erzwingen. Falls kein sauberer Rückweg existiert, auf WAV-Import oder erneute Wiedergabe der DI über eine unterstützte Route ausweichen. Bei reinem Wet-Material bleibt „Sound merken“ nutzbar.
4. Bei einer physischen Referenz nur geeignete Instrumenten-, Line-, Mikrofon-, Reamp- oder spezifizierte Loadbox-Wege benutzen. Keinen Lautsprecherausgang an das Interface anschließen. Für einen Rückweg das Monitoring zunächst stummschalten und Rückkopplungen durch getrenntes Routing verhindern.

### Fall D · Eine fertige Spur oder ein Song

Eine lokale WAV, AIFF, FLAC oder unterstützte komprimierte Datei ins Fenster ziehen. Verfügbare Decoder anzeigen. Audioqualität, Kanalzahl und Abtastrate prüfen. Die Originaldatei bleibt unverändert. Drei Modi anbieten.

- **Isolierte Gitarre:** Nutzer markiert zwei bis vier möglichst unterschiedliche Stellen. Mit einem Abschnitt anfangen, bei geringer Vielfalt die Aussagekraft begrenzen. Lautheit, robuste spektrale Hüllkurve, Bassausklang, Präsenz, Rauschanteile, Stereobreite und Transientenstatistik getrennt zeigen. Keine absoluten Aussagen über die Anschlagsstärke ohne DI.
- **Gedoppelt oder stark produziert:** Links, rechts und bei Bedarf Mitte und Seite getrennt untersuchen. Nicht blind auf mono summieren. Zweite Einspielung, Raum, Delay, Multibandkompression und Mastering als mögliche Ursachen benennen. Eine gedoppelte Spur mit zwei echten DI-Takes nachstellen, sofern vorhanden. Andernfalls nur den Einzelton vergleichen. Räumliche Eigenschaften separat bewerten.
- **Ganzer Mix:** Nutzer kann eine Stelle mit möglichst freier Gitarre auswählen. Optionale lokale Quellentrennung nur mit geprüftem Modell und nachvollziehbaren Nutzungsrechten. Bei Bass, Becken, Stimme oder Trennartefakten Zuverlässigkeit je Merkmal herabsetzen. Die App darf sich enthalten. Keine Bassanhebung aus der Kick ableiten und keine „Pickup-Fehler“ aus Becken oder einem Bus-Limiter melden.

Im unpaarigen Modus keinesfalls den fertigen verzerrten Track in den Eingang des Kandidaten-Amps schicken. Der Track ist das **Ziel**. Die Quelle für den Kandidaten ist die eigene unabhängige DI oder eine ausdrücklich passende, freigegebene trockene Bibliothek. Passagen nach Lage, Anschlagsart, Einzelton/Akkord, Tempo und Dämpfung gruppieren. Nur überlappende Gruppen vergleichen. Die mitgelieferte Demo kann eine Suchprobe liefern, wenn keine eigene DI vorliegt. Eine Standardprobe ersetzt keinen echten tiefen Siebensaiter-Take.

Das Ergebnis ist ein auf dem eigenen Instrument spielbarer Vorschlag. Dem Nutzer stets zwei Hörarten geben. „Ähnlichkeit“ spielt die fremde Referenz und die eigene, musikalisch möglichst ähnliche Passage ab. „Welche Variante klingt besser?“ wechselt Kandidaten auf exakt derselben eigenen Performance. Nur für identische Eingangssignale sind sampleweise Fehlermaße sinnvoll.

### Was ist wirklich bekannt?

| Quelle | Signal | Welche Werte sind belastbar? |
| --- | --- | --- |
| Strata selbst | Interne Messpunkte, DI und Ausgang | Eigene Parameter, Cab-Auswahl, Trim, Modell- und IR-Hashes, sofern bekannt |
| Fremdes VST3 in Cubase mit zwei Taps | Eingang und Ausgang der eingeschlossenen Kette | Manuelle Bezeichnung und gemessene Eigenschaften. Andere Inserts veröffentlichen ihre Parameter nicht automatisch an Nachbarn. |
| Fremdes VST3 im Lab | Eingang und Ausgang | Vom Host lesbare Parameter, optionale Programmnamen und State. Versteckte Regler als unbekannt behandeln. |
| Nur verarbeitete Aufnahme | Ausgang | Klangbeschreibung, grobe Ähnlichkeit, Notiz. Keine eindeutige Rückrechnung von Gain, Pickup oder Schaltung. |
| Nur trockene DI | Eingang | Spielprofil, Pegel und wiederverwendbare Testquelle. Kein Zielamp. |

Kennzeichne jede Information als **vom Plugin gelesen**, **manuell**, **gemessen**, **geschätzt** oder **unbekannt**. Ein mit Strata gefundener Gain-Wert steht ausschließlich beim Strata-Kandidaten.

## Bedienablauf

1. Quelle wählen. Das Lab zeigt „Fertiger Track“, „WAV-Paar“, „Cubase / Tap“ oder „Amp im Lab“. Bei Auswahl einer noch fehlenden Funktion einen konkreten Ausweichweg anzeigen.
2. „Projekt“ anlegen. Den Eingangskanal auswählen, einzeln abhören und Peak-Meter für IN und OUT anzeigen. Bei identischen Stereokanälen Mono vorschlagen. Rohdaten behalten.
3. „Aufnahme scharf“ startet den sichtbaren Bereitschaftszustand. „Aufnehmen“ oder DAW-Transport startet einen Take. „Merken“ setzt eine Marke. Optionaler Rückblick über 15 Sekunden nur während ausdrücklich aktivierter Bereitschaft. Aufnahmeende und Dateigröße anzeigen.
4. Eine Amp-Einstellung pro Abschnitt. Bei Amp-, Preset-, Routing- oder Sample-Rate-Wechsel den Take trennen. Im Tap-Modus sind Änderungen an Fremdreglern oft unsichtbar. „Neue Einstellung“ setzt dann eine manuelle Grenze. Bei Sweeps „Regler bewegt“ wählen und den Abschnitt vom statischen Training ausschließen.
5. „Prüfen“ zeigt die beiden Wellenformen, Versatz, Pegel, Fehler und die erlaubten nächsten Schritte. Keine stille automatische Korrektur der Rohdaten.
6. „Vergleichen“ rendert Kandidaten. Bei gleichem Riff direkt zwischen Referenz und Kandidaten umschalten. Für Präferenz zufällige Reihenfolge, für Diagnose sichtbare Namen. Wahlmöglichkeit „kein Favorit“. „Übernehmen“ öffnet eine Kopie im A/B-Slot und speichert erst auf Wunsch ein neues Preset.

## Arbeitspaket 1 · Dateien rein, Hörvergleich und Fehlerbericht raus

Setze zuerst die Analyse mit Python unter `tools/capturelab/` und einen kleinen Importdialog um. Verwende den vorhandenen Renderer. Die folgenden Befehle definieren die zu implementierende Schnittstelle. Sie sind noch keine existierenden Strata-Kommandos.

```sh
python -m tools.capturelab reference --target privat/guitar.wav --probe privat/my-riff.wav --out privat/lab/run-01
python -m tools.capturelab pair --dry privat/in.wav --wet privat/out.wav --out privat/lab/run-02
python -m tools.capturelab replay --run privat/lab/run-02 --engine build/strata-render_artefacts/Release/strata-render.exe --out privat/lab/run-03
```

- **Import:** Originale schreibgeschützt behandeln. Neues Verzeichnis pro Lauf. JSON-Manifest mit Schema-Version, zufälliger Session-ID, Modus, Dateihashes, Rate, Kanal, Zeitbereich, Eingangspegel, dBu-Kalibrierung oder null, Cab-Status, FX, Quelle der Angaben, Rechtevermerk, Probe- und Prüftakes. Native Abtastrate behalten. Für Analyse getrennte, dokumentierte Arbeitskopie erstellen. Nur gemeinsam skalieren, wenn das Verhältnis relevant ist. Kein unabhängiges Peak-Normalisieren von DI und Wet.
- **Paarprüfung:** Gleicher Take ist Pflicht. Anfang, Mitte und Ende über breitbandige Zeitmarken oder markante Anschläge prüfen. Zuerst grob über Hüllkurven, dann lokale Feinausrichtung etwa über bandbegrenzte Korrelation. Offset, Polarität, Drift, Vertrauensmaß und Restfehler speichern. Bei starker Verzerrung, periodischen Tönen oder bereits kompensierter Latenz nicht blind auf das größte Korrelationsmaximum schieben. Die Hostlatenz ist ein Hinweis. Keine doppelte Kompensation. Unklare Paare bleiben für Referenzsuche verwendbar. Fehlerhafte Segmente nie stillschweigend mit Nullen reparieren.
- **Suchraum inventarisieren:** `Source/core/Params.h`, `Source/core/Params.cpp` und die tatsächlichen Renderer-Parameter verwenden. Je aktiver Topologie wirksame Regler, Grenzen, diskrete Werte, Bypass, Modell- und IR-Verfügbarkeit erfassen. Nur tatsächlich vorhandene oder freigegebene Assets nutzen. Keine Box hinter einem Full Rig, außer als ausdrücklich markierte Gegenprobe.
- **Suche:** Grob nach Amp, Cab und Drive auswählen. Zuerst Eingangspegel, Sättigung und Vorfilter abstimmen. Danach Cab und Mikrofonierung, zuletzt begrenztes EQ-Matching. FX1 Touch, Kompression und Gate separat prüfen. Bei unbearbeiteter Dynamik erst Touch aus. Für den ersten Lauf maximal 64 verschiedene grobe Ketten auf kurzen Ausschnitten, anschließend die besten fünf lokal verfeinern. Seed, Zeitbudget, Suchgrenzen und alle Parameter festhalten. Vorschau, Abbruch, Wiederaufnahme und Cache vorsehen. Der Cache-Schlüssel umfasst Engine, Eingangsdatei, Ausschnitt, Modell, IR, Trims, Parameter und Rate.
- **Bewertung:** Einen Vektor anstelle einer einzigen Prozentzahl ausgeben. Klangfarbe in robust gemittelten Terzbändern, Attack gegen Tonkörper, Dynamik über mehrere Anschlagsstärken, Bassüberhang nach Stops, Nebengeräusche, Schärfe und zeitliche Effekte einzeln protokollieren. Nur gültige Merkmale werten. Bewerte auf anderen Passagen als beim Suchen. Bei nur einer Passage „nicht unabhängig validiert“ anzeigen. Bei fehlender Übereinstimmung keine Prozentgenauigkeit erfinden.
- **Ergebnis:** Bis zu drei unterschiedliche Kandidaten, zugehörige Rezepte, lautheitsangepasste Hörproben, Blindschlüssel und Bericht. Pro zusammenhängendem Hörbeispiel einen konstanten Ausgangsfaktor nutzen. Lautheit innerhalb 0,2 LU, Spitzen aller Varianten unter −1 dBTP. Bei Bedarf alle gemeinsam leiser stellen. Die Rohpegel für Dynamikmessungen separat behalten. Unzureichende oder fehlende Kandidaten erklären.
- **Pflichtausgabe:** `gaps.json` und `FUER-CLAUDE.md` nach [Lückenprotokoll](Lueckenprotokoll.md). Keine automatische Veröffentlichung. Eine lokale Detailansicht enthält private Hörfenster. Eine getrennte, überprüfbare Textausgabe ist für Entwickler bestimmt.

## Arbeitspaket 2 · Cubase live

Neues JUCE-Ziel `StrataTap` als transparentes VST3 mit eigener stabiler ID und Mono→Mono sowie Stereo→Stereo. In beiden Rollen das Audio unverändert durchreichen, keine eigene Latenz und keine Audiogeräte öffnen. Keine Datei schreiben, wenn nicht bewusst scharfgeschaltet. Kein Rückgriff auf Stratas Amp-Pfad im Tap.

1. Das Lab vergibt eine zufällige Paar-ID und je Take eine eigene ID. Der Nutzer ordnet die Instanzen IN und OUT zu. Doppelte Rollen, geklonte Spuren, unvollständige Paare und geschlossene Instanzen als sichtbaren Fehler behandeln. Bei Projektstart standardmäßig unscharf bleiben.
2. Pro Instanz ein vorreservierter SPSC-Puffer, etwa `juce::AbstractFifo` mit eigenem Speicher. Audio-Callback kopiert Samples und fest große Metadaten. Keine Locks, Heap-Allokationen, Dateizugriffe, Netzwerkaufrufe, UI oder Modellberechnung im Callback. Nullblöcke, variable Blockgrößen, Float/Double, Host-Bypass und Suspend explizit testen. Host-Puffer unverändert lassen.
3. Separater Writer je Instanz schreibt lokale Float32-Rohdaten, bei Double eine markierte Kopie. Metadaten pro Block enthalten Sequenz, Framezahl, eigenen 64-Bit-Samplezähler, optionale Host-Sampleposition, Rate, Transport und Diskontinuitäten. Hostzeit über `getPlayHead()->getPosition()` nur im Callback lesen. Ohne gültige Hostzeit niemals präzise Synchronität behaupten.
4. Steuerkommunikation lokal außerhalb des Audio-Callbacks, etwa benutzerbeschränkte Named Pipes. Die Instanzen dürfen in getrennten Prozessen laufen. Keine gemeinsame statische C++-Variable als einzige Kopplung. Gemeinsamen Start bevorzugt auf zukünftige Transportposition legen. Writer starten vor, beschneiden später offline. Keine Annahme gleichzeitiger Callback-Aufrufe oder strikt gleicher Blockgrößen.
5. Seek, Loop, Stop, Bufferverlust, Offline-Bounce, geänderte Latenz und Ratewechsel markieren. Offline-Export nur ausdrücklich aktivieren. Schleifendurchläufe selbst bei identischer Projektzeit trennen. Monitoreingang bei stehendem Transport als eigene freie Aufnahme kennzeichnen. Bei Überlauf weiter durchreichen, verlorene Frames zählen, den betroffenen Bereich sperren.
6. Audio- und Sitzungsdateien zunächst temporär schreiben, bei Abschluss flushen und atomar finalisieren. Nach Absturz fragmentierte Takes retten und als unvollständig markieren. Dateien bei langen Takes vor Größenlimits segmentieren. Kein Audio im DAW-Projektzustand einbetten. Rohdaten außerhalb des Repos, zum Beispiel unter einem frei wählbaren lokalen Projektordner.

## Arbeitspaket 3 · Eigener VST3-Host im Lab

JUCE-Standalone mit genau einem AudioDeviceManager für Live-ASIO. VST3-Hosting über `AudioPluginFormatManager` und `AudioPluginInstance`. Scannen und Instanziieren fremder Plugins isolieren, Scan-Abstürze protokollieren, fehlende Lizenzen und nicht unterstützte Buslayouts sauber behandeln. Das Amp-Fenster muss bedienbar bleiben. Bei Offline-Reamping eine gespeicherte DI ohne weiteren Gerätetreiber durch mehrere statische Zustände rendern.

Für jeden Snapshot Plugin-ID, Hersteller, Version, Buslayout, publizierte Parameter-ID, Anzeigename, normalisierten Wert und lesbaren Wert mit Einheit sichern. Optional vom Plugin angebotenen State separat lokal speichern. Parameter- und State-Lesezugriffe nach Host-/Plugin-Vertrag außerhalb des Echtzeitpfads. Zustand in einer zweiten Instanz wiederherstellen und mit derselben DI vergleichen. Nicht reproduzierbare Zustände, Zufallsanteile, nicht gemeldete Automation und fehlende Assets anzeigen. Bei internen Strata-Sounds stattdessen die bekannten IDs, `.strata`-Serialisierung und vorhandenen Messpunkte verwenden.

## Arbeitspaket 4 · Aus Entscheidungen lernen

Klangähnlichkeit und persönliche Vorliebe getrennt anzeigen. Speichere pro Wahl anonyme Kandidaten-IDs, Szene, Riff-ID, gespielte Dauer, Pegelabgleich, Reihenfolge, Wiederholung, Kontext und A/B/gleich/unsicher. Zu Beginn nur eine einsehbare Historie. Später einen einfachen regularisierten paarweisen Ranglerner gegen eine feste Sortierung testen. Getrennte Riffs und Sessions für Prüfung zurückhalten. Keine Auswahl aus Abhördauer ableiten. Kein automatisches Überschreiben des Presets. Rückgängig, Löschen, Zurücksetzen und erneute Auswertung ermöglichen. Wird die Vorhersage auf neuen Präferenzen schlechter, bleibt die Basissortierung aktiv.

## Arbeitspaket 5 · Optionales neuronales Modell

Nur für eigene oder entsprechend erlaubte Quellen. Lizenzbedingungen des jeweiligen Amps, der IR und des Trainingsmaterials beachten. Kein fremder Plugin-State im öffentlichen Repo. Daten lokal halten. Die Wiedergabe einer Lizenz und die Erlaubnis zur Modellierung oder Weitergabe separat dokumentieren.

- Für ein statisches Modell eine feste Kette, festen Gain, dokumentierte Pegel und ein reproduzierbares, zur gewählten Trainer-Version passendes Anregungssignal verwenden. Das tatsächliche Eingangssignal und die zeitlich zugehörige Antwort aufzeichnen. Unkontrollierte Musik oder Wet-only-Dateien gelangen nie automatisch in diesen Trainingsweg.
- Dry/Wet-Aufnahmen vom freien Spielen sind für Hörtests wertvoll. Ob sie für ein eigenes Trainingsverfahren reichen, muss über Pegelabdeckung, Bandbreite, Timing und unabhängige Validierung geprüft werden. Keine beliebige WAV-Paarung als fertiges NAM-Trainingsset deklarieren.
- Reverb, Delay, bewegte Modulation, Noise Gate, wechselnde Presets und Stereo-Layer für den ersten statischen Mono-Versuch entfernen. Full Rig und Amp-only getrennt speichern. Unbekannte Kalibrierung bleibt unbekannt.
- Training als eigener lokaler Prozess mit Abbruch, Log, validierter Ausgabe und Versionsbindung. `NeuralAmpModelerCore` in Strata ist die Wiedergabelaufzeit. Das Training braucht einen separaten Trainer. Den Export mit `Capture::load` prüfen und im echten Strata erneut rendern. Erst nach unabhängiger Prüfung manuell importieren.
- Eine Aufnahme einer Reglerstellung ergibt zunächst eine feste Einstellung. Für ein kontinuierliches Modell mehrere kontrolliert dokumentierte Reglerstellungen erfassen und ein geeignetes konditioniertes Modell trainieren. Zwischenstellungen gezielt zurückhalten. Kein frei drehbarer „Original-Gain“ aus einem einzigen Snapshot versprechen.

## Vorgeschlagene Zuordnung im Repo

| Ort | Aufgabe |
| --- | --- |
| `tools/capturelab/` | Neu. Import, Paarprüfung, Referenzsuche, Messung, Vergleiche, Berichte und Wiederholung alter Fälle. |
| `tools/rigmatch/compare.py`, `touch.py`, `gen2.py` | Vorhandene Lautheits- und Dynamikmessung, feste Vergleichsbedingungen und lokale Preset-Erzeugung weiterverwenden. Vor Handhabung variabler Formate die 48-kHz-Annahme des Touch-Versuchs prüfen. |
| `tools/strata-render/` | Echte Kandidaten über `--set`, `--capture`, `--taps` und `--log` rendern. Mit `--ir` den tatsächlich aktiven Cab-Slot prüfen. Der Renderer allein lädt keine beliebige Projektdatei eines fremden Amps. |
| `Source/capturelab/`, `Source/tap/` | Neu. Aufnahme, Session-Protokoll, Hintergrund-Writer, VST3-Tap. Eigene CMake-Ziele und getrennte Plugin-IDs, damit vorhandene Sessions weiter laden. |
| `Source/core/Engine.{h,cpp}` | Vorhandene Diagnosetaps für Offline-Messungen nutzen. Der Punkt Di ist nach FX1. Für rohe Instrumenten-DI gesonderten Abgriff vor Transpose und Trim vorsehen. |
| `Source/plugin/PluginProcessor.cpp` und `Source/amp/Capture.cpp` | Bestehende State-Migration, Capture-Prüfung, Kalibrierung, Cab-Override und Import beibehalten. Modell- oder IR-Dateien nie im Audiothread parsen. |
| `tests/python/`, `tests/` | Synthetische und rechtlich freigegebene Fixtures. Lokale Hörtests mit privaten Aufnahmen getrennt halten. |

## Abnahmekriterien für Claude

| Fall | Nachweis |
| --- | --- |
| Bekannte Kette und absichtlich falsche Referenz | Exakter Kandidat wird erkannt oder als gleichwertig gruppiert. Unpassendes Material darf nicht als sicherer Treffer durchgehen. |
| Wet-only, DI-only und fertiger Mix | Keine erfundenen Regler oder dBu-Daten, kein gepaartes Training. Eingeschränkte Ergebnisse und nächste Schritte sichtbar. |
| Versatz und falsches Paar | Synthetische Identität und bekannte Verzögerungen einschließlich Polaritätswechsel bei gutem Prüfsignal bis auf ein Sample korrekt. Fremdes Riff, Drift, Stille und unklare Periodizität lösen keine automatische Trainingsfreigabe aus. |
| Transparenz | Tap-Ausgang bei 44,1/48/96 kHz, Mono/Stereo, Float/Double, 32/64/128/512 und wechselnden Blockgrößen bitidentisch zum Eingang. Gemeldete Zusatzlatenz null. Keine Allokation und kein Warten im Callback. |
| Host-Verhalten | Transportstart mitten im Projekt, Stopp, Seek, Loop, fehlender Timecode, DAW-Bypass, Export, doppelter Tap, zwei Projekte, Plugin-Absturz, volle Platte und Writer-Stau geprüft. Defekte Paare klar markiert. |
| Echtes ASIO | Windows mit einem exklusiven Treiber, Cubase als einzigem Gerätebesitzer und aktivem Monitoring testen. Festhalten, welche Fälle tatsächlich mit Hardware geprüft wurden. Standalone separat testen. |
| Hören | Auf unabhängigen Riffs Referenz, bisherigen besten Kandidaten, neuen Kandidaten und mindestens eine einfache Kontrollvariante vergleichen. Lautheit, True Peak, Anschlag, Stops, Ausklingen, Nebengeräusche, Wahl und Unsicherheit protokollieren. |
| Wiederholung | Ein neuer Lauf mit älterem Manifest liefert eine verständliche Differenz. Fehlende Assets melden. Rohdaten, Presets und ältere Resultate bleiben erhalten. |
| Datenschutz | Nur scharfgeschaltete Eingänge speichern. Aufnahme sichtbar, Löschfunktion vorhanden. Keine Audioübertragung, kein Tracking. Freigabedatei vor Ausgabe auf private Inhalte prüfen, auch in Freitextfeldern. |

**Erste Lieferung:** Ein lokaler Durchlauf beider Importmodi mit je drei Kandidaten, soweit vorhanden, einem absichtlich nicht lösbaren Fall, mindestens einem verständlichen Befund und einem Blindvergleich. Dazu Build-Anleitung, getestete und offene Plattformen und ein kurzer Hörbericht. Liefere den Dateimodus vor dem ASIO-Live-Modus, sodass man den Nutzen ohne Treiberwechsel beurteilen kann.

## Referenzen

- [JUCE AudioPlayHead und optionale Positionswerte](https://docs.juce.com/master/classjuce_1_1AudioPlayHead_1_1PositionInfo.html)
- [JUCE AudioProcessor](https://docs.juce.com/master/classjuce_1_1AudioProcessor.html) und [AbstractFifo](https://docs.juce.com/master/classjuce_1_1AbstractFifo.html)
- [JUCE AudioPluginInstance](https://docs.juce.com/master/classjuce_1_1AudioPluginInstance.html) und [AudioPluginFormatManager](https://docs.juce.com/master/classjuce_1_1AudioPluginFormatManager.html)
- [NAM-Training](https://github.com/sdatkinson/neural-amp-modeler) und [NAM-Laufzeit](https://github.com/sdatkinson/NeuralAmpModelerCore)
- [Strata-Architektur](../superpowers/specs/2026-12-13-strata-1.0-design.md) und [Touch-Versuch](../handoff/2026-12-14-touch.md)
