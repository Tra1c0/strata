# Was Strata noch fehlt · verbindlicher Teil des Bauauftrags

**Produktregel:** Das Lab darf eine schlechte Annäherung offen lassen. Die wertvollste Ausgabe eines fehlgeschlagenen Versuchs ist eine präzise, wiederholbare Frage an die Entwicklung.

Eine Referenz kann außerhalb der Möglichkeiten des aktuellen Strata liegen. Andere Ursachen sind genauso prüfenswert. Unbekannte Originalparameter, ein fehlerhafter Vergleich, ein unzureichender Suchalgorithmus und eine echte klangliche Grenze sind verschiedene Sachverhalte. Mehrere Reglerkombinationen können gleich klingen. Ein perfekter Klangtreffer beweist daher keine Wiederherstellung der Originalwerte.

## Aus jeder Suche wird ein Fall

Lege für jeden Lauf ein unveränderliches lokales Protokoll an. Ein erneuter Versuch bekommt eine neue Lauf-ID und verweist auf den vorherigen Lauf. Überschreibe weder Originale noch gescheiterte Versuche. „Kein belastbarer Befund“ ist ein zulässiger Endzustand.

1. **Was war das Ziel?** Zielmodus, Instrument und Musikstelle soweit bekannt, getrennte Eingangs-/Ausgangskette, aktive Effekte, Abtastrate, Pegelbezug, verfügbare und fehlende Messwerte. Fehlende Werte mit Grund speichern, nicht durch Null oder Standardwerte ersetzen.
2. **Was kann diese Version?** Git-Revision, Renderer-Hash, Parameter-IDs, Grenzen, Schritte, Einheit, Reglerwirkung im aktiven Modus, aktivierte Module, vorhandene Captures, IRs und Routing. Parameter aus dem tatsächlichen Build auslesen. Prüfe mit kleinem Eingriff, ob sich das Ausgangssignal überhaupt ändert.
3. **Was wurde ausprobiert?** Vergleichsbasis, wirksame Kombinationen, Suchbudget, Seed, Zweitstart, bestes Ergebnis, nächstbeste Alternativen, Aufwand, Abbruchgrund und Grenzen der Suche. Wenn der gewünschte Cap fehlt, melde zuerst eine Lücke in der lokalen Bibliothek.
4. **Was bleibt hörbar?** Pro Szene eine Abweichung mit Einheit, Richtung, Zeitbereich, Anzahl gültiger Ereignisse und Streuung. Zeige Ziel, Kandidat und Differenz nebeneinander. Wo die Daten fehlen, steht „nicht bestimmbar“. Keine erfundene Reglerposition hinter einer Schätzung verstecken.
5. **Was würde die Vermutung widerlegen?** Ein ausschlaggebender Kontrollversuch, ein Gegenbeispiel und eine reproduzierbare Folgeaufgabe. Das Lab darf keine unbeobachtete Ursache als Fakt in den Bericht schreiben.

## Den Fehler lokalisieren

| Klasse im Protokoll | Wann sie passt | Nächster Versuch |
| --- | --- | --- |
| `measurement` | Aufnahme, Sync, Kanal, Clipping oder Signalweg sind unklar. | Bypass und Pegel rückprüfen, neu aufnehmen. |
| `unidentifiable` | Aus dem Material lassen sich mehrere Ursachen nicht auseinanderhalten. | Zweite Referenz, trockene DI oder offizielle Host-Werte anfordern. Bei Wet-only bleibt eine echte Eingangskennlinie unbekannt. |
| `search` | Andere Seeds oder höheres Budget verbessern den Kandidaten weiter. | Suchraum und Initialisierung prüfen. Keine DSP-Forderung. |
| `asset` | Ein anderer erlaubter Amp oder eine andere Box behebt den Fehler. | Asset-Lücke dokumentieren, Ladeweg und Cab-Zuordnung prüfen. |
| `routing` | Gegensignal, Doppelbox, falscher Trim oder unbekannte Effektposition erklären die Differenz. | Signalweg korrigieren, Referenz erneut vergleichen. |
| `range` | Ein wirksamer Regler liegt reproduzierbar am Rand und eine abgesicherte erweiterte Offline-Variante hilft auch auf einem zweiten Take. | Getesteten Bereich und Nebenwirkungen protokollieren. Kein automatischer Eingriff in die Host-Normalisierung. |
| `coupling` | Zwei Eigenschaften sind einzeln erreichbar, gemeinsam verschlechtert eine die andere. | Beide Zielbereiche getrennt variieren, Pareto-Kandidaten auf neuem Material vergleichen. |
| `missing_behavior` | Ein kontrollierter Zusatzversuch mit einer neuen Verarbeitung reduziert den Restfehler auf unabhängigen Takes, vorhandene Varianten schaffen es im dokumentierten Suchraum nicht. | Kleinsten neuen DSP-Versuch mit Bypass, Nulltest und Hörvergleich bauen. |
| `metric` | Die Bewertung verwechselt bekannte Fälle oder steht wiederholt im Widerspruch zu verblindeten Entscheidungen. | Merkmale, zeitliche Auflösung und Gewichtung ändern, erneut auf zurückgehaltenen Daten prüfen. |
| `preference` | Ein messbar ähnlicherer Klang wird wiederholt abgewählt. | Persönlichen Geschmack getrennt lernen. Keine automatische Änderung des Referenzziels. |
| `regression` | Derselbe freigegebene Fall wird bei neuer Revision mit identischen Daten hörbar oder technisch schlechter. | Alte und neue Revision auf denselben Eingaben rendern, Änderung eingrenzen. |

Ein Fall kann mehrere Hypothesen mit unterschiedlichem Status haben. Statusfolge „offen“, „in Prüfung“, „gestützt“, „widerlegt“ oder „behoben“. „Gestützt“ ist kontextgebunden und kein Beweis, dass kein anderer Parametervektor auf der Welt das Ziel erreicht. Erst ein neuer, erfolgreicher Wiederholungslauf kann „behoben“ setzen.

## Praktisches Prüfverfahren

**0 · Vorbedingungen.** Für zeitbezogene Größen nur sauber gepaarte Daten verwenden. Trockene und verzerrte Aufnahme auf derselben Zeitachse behalten. Bei unabhängigen Riffs ausschließlich vergleichbare statistische Merkmale mit ausgewiesener Streuung verwenden. Ein Full-Mix darf ohne Nachweis der Isolation keine Grenze des DI-Enhancers begründen.

**1 · Positiv- und Negativkontrolle.** Rendere ein bekanntes Strata-Preset als künstliches Ziel. Füge das exakte Rezept zunächst in die Kandidatenliste ein. Es muss sich selbst klanglich treffen. Entferne es im zweiten Durchgang. Miss jetzt die Suche getrennt vom Renderer. Teste eine absichtlich unpassende Kombination und erwarte eine unsichere Zuordnung. Gleich gute Parameterkombinationen gelten als plausible Lösungen.

**2 · Gegenprobe am Rand.** Bei beispielsweise 100 % Touch erst prüfen, ob FX1, DI-Mix und der verwendete Pfad aktiv sind. Pro interessanter kontinuierlicher Achse zwei kleinere und zwei größere zulässige Schritte testen. An Grenzen einseitig arbeiten. Für Schalter und Topologien alle wenigen Alternativen prüfen. Andere Werte zuerst konstant halten, dann die übrigen Regler neu optimieren. Ein einzelner erfolgloser lokaler Schritt ist keine globale Grenze.

**3 · Welche Stufe?** In Strata gibt es `Engine::Tap::Di` erst **nach** FX1. Für ein echtes Vorher/Nachher zusätzlich den tatsächlichen FX1-Eingang nach Eingangswahl, Transpose und Trim erfassen. Messpunkte nach FX2, Amp, Cab und Output verwenden. Für EQ und FX3 bei Bedarf getrennte Diagnosepunkte ergänzen. Ein fremdes Wet-Signal zeigt nur das Endergebnis der fremden Kette. Die eigenen Messpunkte erlauben Hypothesen über den eigenen Pfad, keine direkte Messung fremder interner Stufen.

**4 · Abhilfen einzeln testen.** Vergleiche bei zu wenig Anschlagskontrast mindestens weniger Amp-Gain, geänderten Trim, FX1 ohne Kompression, Touch, andere Cab und anderes Capture. Bei Bassproblemen vor und nach der Verzerrung filtern, bei Schärfe zuerst Box und Mikrofonierung prüfen. Für eine vermutete Überschreitung der Reglergrenze ist ein separater begrenzter Offline-Prototyp nötig. Ein einzelnes positives EQ-Band rechtfertigt keinen neuen Amp.

**5 · Generalisierung.** Suche, Validierung und finale Hörabnahme auf getrennten Aufnahmen durchführen. Überlappende Ausschnitte, Pegelklone und Wiederholungen derselben DI gehören in dieselbe Datenpartition. Unterschiedliche Passagen eines Takes sind nur eine schwächere Prüfung. Status mitführen. Bei zu wenig Material als „noch nicht unabhängig bestätigt“ kennzeichnen.

**6 · Hörabnahme.** Unterschied, Zielähnlichkeit und Geschmack getrennt abfragen. ABX prüft Unterscheidbarkeit, eine zufällige A/B-Wahl die Präferenz. Bei der Ähnlichkeitsfrage eine benannte Referenz vorhalten. Zufällige Reihenfolge, blinde Wiederholungen, auch A/A-Kontrollen und „keine Präferenz“ vorsehen. Keine Signifikanz aus wenigen oder voneinander abhängigen Wahlen behaupten. Spielerlebnis mit niedrigem Puffer in einem eigenen Live-Test prüfen. Eine WAV misst kein Spielgefühl.

## Welche Werte fehlen tatsächlich?

- **Kalibrierung:** Eingangsreferenz in dBu bei 0 dBFS, Interface-Gain, Pickup-Schaltung, Normalisierung und tatsächlich gefahrenes Signal. Aus einem Peak allein lässt sich kein dBu-Wert bestimmen.
- **Kurven statt Einzelwerten:** Bei kontrolliertem Reamping Eingangspegel in mehreren Stufen, daraus Ausgangs-RMS, Lautheit, Sättigung, Attack und Obertonverteilung pro Stufe. Die Pegelstufen eines unbekannten fremden Tracks sind kein kontrolliertes Experiment.
- **Zeitverhalten:** Anschlag 5–20 ms gegen Tonkörper 40–120 ms, Pegel in Lücken, Abfall unter 150 Hz nach sauberen Stopps, Ausklingen, Rückkehr nach einem harten Akkord. Nur genügend isolierte Ereignisse werten. Bei kurzen Abständen die überlappenden Fenster verwerfen.
- **Dynamik und Klangfarbe getrennt:** Terzbandfehler und oberes Präsenzband, Notenabhängigkeit, ggf. Doppelton- und Intermodulationstests mit bekanntem Eingang. Röhren-Sag, Bias oder Pickup-Typ bleiben Hypothesen, solange die Ursache ungeprüft ist.
- **Produktionsanteil:** Anzahl echter Takes, Panorama, Box/Mikrofon, Raum, Stereo-FX und Busbearbeitung. Eine fehlende zweite Performance ist kein fehlender Pickup-Regler.

## Erster bekannter Fehlerfall · Spektrum allein

Ein Vorversuch verglich drei feste Strata-Rigs auf derselben DI. Pro Rig sechs Suchfenster und sechs zeitlich getrennte, je sechs Sekunden lange Prüffenster. Der Index war die mediane, pegelkorrigierte Hüllkurve in 19 Bändern von 125 Hz bis 8 kHz, ohne Information über den Eingang. Beim kleinsten gewichteten mittleren Absolutfehler waren 15 von 18 Rig-Zuordnungen richtig. Mit zusätzlicher künstlicher Höhenanhebung und Sättigung waren es 14 von 18. Eine vierte Klasse war dasselbe Grundrig B mit Touch 100 %. Sie wurde in **0 von 6** eigenen Prüffenstern als diese Variante erkannt, über alle vier Klassen waren es 15 von 24.

**Einstufung** `metric` ist offen. Der Versuch zeigt einen Fehler der beschriebenen Zuordnung auf diesem Material. Er belegt weder die Überlegenheit eines Pickups noch die Unhörbarkeit von Touch. Die Stufenmessung hinter demselben Amp ergab bei 12 dB mehr am Eingang 2,62 dB ohne und 4,70 dB mit maximalem Touch. Diese Information stand dem Wet-only-Index nicht zur Verfügung.

**Auftrag für den ersten Fehlerfall** Den Hüllkurvenindex gegen eine erweiterte Variante mit zeitlichen Merkmalen und einer Option „nicht eindeutig“ testen. Bei vorhandenen Paaren eine zweite Auswertung mit kontrollierter Pegelkurve anbieten. Bei neuen Takes Verwechslungsmatrix, Treffer unter den ersten drei, Ablehnungsquote und Fehlzuordnungen trotz hoher Zuversicht berichten. Die Suchfälle nicht zur Festlegung der abschließenden Testschwellen verwenden.

## Ausgabe für die Entwicklung

Lokal vollständige `gaps.json` mit Verweisen auf Rohdaten, Szenen, Parameter, Render-Manifest und Messskript. `FUER-CLAUDE.md` zeigt zuerst die wichtigste hörbare Abweichung, dann geprüfte Alternativen, Gegenbeispiel, nächsten Minimalversuch und dessen Abnahme. Für einen freigebbaren Bericht nur Felder aus einer Positivliste verwenden. Keine lokalen Pfade, Nutzernamen, Session- oder Gerätekennungen, privaten Dateihashes, Audiobits, Plugin-States, IRs oder Modellgewichte. Keine automatischen Uploads, Tickets oder Commits. Eine Vorschau mit ausdrücklicher Auswahl trennt lokale und freigebbare Daten.

In [Beispielbefund](Beispielbefund.json) und [Schema](Befund.schema.json) steht das minimale technische Format einer anonymisierten Befundkarte. Ein Suchlauf kann null, eine oder mehrere Karten erzeugen. Das lokale vollständige Protokoll enthält zusätzlich den Grund für eine leere Liste. Doppelte Befunde nach Kategorie, Signalstufe und Messverfahren gruppieren. Priorität nach Hörrelevanz, Wiederholung auf unabhängigen Takes und Reparierbarkeit vergeben. Das Lab zeigt die Begründung neben der Priorität und lässt manuell korrigieren.
