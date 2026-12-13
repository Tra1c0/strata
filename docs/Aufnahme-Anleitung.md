# Aufnahme-Anleitung für den DI-Enhancer

Damit der DI-Enhancer deine Gitarre kennenlernt, braucht er trockene DI-Aufnahmen: Gitarre direkt ins
Interface, ohne Amp, ohne Plugins. Aus zwei Sitzungen (alte Saiten, dann neue Saiten) misst das
Analyse-Werkzeug den Klang deines Pickups und wie stark alte Saiten die Höhen verlieren.

Zeitbedarf: etwa 20 Minuten pro Sitzung (beide Pickups).

## Wichtig vorab

- **Sitzung A unbedingt vor dem Saitenwechsel aufnehmen.** Danach gibt es die alten Saiten nicht mehr.
- Sitzung B direkt nach dem Saitenwechsel, sobald die neuen Saiten gedehnt sind und die Stimmung hält
  (innerhalb der ersten Stunde, neue Saiten werden schnell matter).
- Gleiche Saitenmarke und gleiche Stärke wie vorher, gleiche Stimmung.
- **Interface-Gain zwischen A und B nicht verändern.** Stelle ihn einmal ein und mach ein Foto vom Regler.
- Die Aufnahmen bleiben auf deinem Rechner im Ordner `C:\STRATA\privat\aufnahmen\`. Sie kommen nie ins
  öffentliche Repo.

## Einrichtung (einmal)

1. Gitarre in den Instrumenteneingang des Interfaces (**INST** bzw. Hi-Z an), Klangfärbungen wie „Air“ aus.
2. DAW: neues Projekt mit **48 kHz, 24 Bit**, eine Mono-Audiospur, keine Plugins, kein EQ.
3. Volume- und Tone-Poti der Gitarre ganz auf.
4. Gain so einstellen, dass deine härtesten Palm Mutes bei etwa **−12 bis −6 dBFS** liegen.
   Kein rotes Clipping.
5. Rauschquellen weg: Handy weg vom Pickup, Abstand zum Monitor.

## Ablauf pro Sitzung und Pickup

Erst alles mit dem **Steg-Pickup**, dann alles mit dem **Hals-Pickup**. Zwischen den Teilen kurze Stille
lassen. Immer mit demselben Plektrum, an etwa derselben Stelle anschlagen (eine Handbreit vor dem Steg).

| Teil | Was spielen | Dauer |
|---|---|---|
| 1 Stille | Hände von den Saiten, 5 Sekunden nichts spielen (misst das Grundrauschen) | 5 s |
| 2 Leere Saiten | Jede Saite von tief nach hoch 3-mal einzeln, mittelstark, jeweils ausklingen lassen (etwa 5 s) | ca. 2 min |
| 3 Einzeltöne | Auf den drei tiefsten Saiten Bund 0 bis 12 chromatisch, jeder Ton einmal, 2 s halten | ca. 3 min |
| 4 Flageoletts | 12., 7. und 5. Bund auf jeder Saite, ausklingen lassen | ca. 1 min |
| 5 Dynamik | Tiefe Saite: 8 Anschläge leise, 8 mittel, 8 hart, jeweils ausklingen lassen | ca. 1 min |
| 6 Palm Mutes | 20 Sekunden Chugs auf der tiefen Saite, wie du sie im Song spielst | 20 s |
| 7 Akkorde | 5 Powerchords und 5 offene Akkorde, ausklingen lassen | ca. 1 min |
| 8 Riff | 60 Sekunden ein typisches Riff von dir (dient nur zum Anhören, nicht zum Lernen) | 60 s |

Jeden Teil als eigene Datei exportieren (WAV, 48 kHz, 24 Bit, mono), Normalisieren aus.

## Dateinamen und Ordner

```
C:\STRATA\privat\aufnahmen\A-alt\steg\2-leer.wav
C:\STRATA\privat\aufnahmen\A-alt\hals\3-einzeltoene.wav
C:\STRATA\privat\aufnahmen\B-neu\steg\6-palm.wav
...
```

Dazu in jeden Sitzungsordner eine Datei `notizen.txt` mit:

- Saitenmarke und Stärke, Alter der alten Saiten (ungefähr)
- Stimmung (zum Beispiel Drop A)
- Interface-Gain (Reglerstellung oder Foto)
- Besonderheiten (Brummen, eine Saite tot, …)

## Referenz-DIs von Profi-Pickups (optional, sehr hilfreich)

Rohe DI-Spuren von Gitarren mit bekannten Pickups (zum Beispiel aus DI-Packs von Produzenten) legst du so ab:

```
C:\STRATA\privat\referenzen\fluence-modern\<datei>.wav
C:\STRATA\privat\referenzen\emg-81\<datei>.wav
C:\STRATA\privat\referenzen\bkp-aftermath\<datei>.wav
```

Pro Ordner eine `quelle.txt`: woher (Link), welcher Pickup und welche Position, Stimmung, Lizenz oder
Nutzungsbedingungen der Quelle. Nur trockene DIs: kein Amp, kein Plugin, keine Effekte. WAV ist besser als
MP3; MP3 nur ab 256 kbit/s. Ideal sind mindestens 2 Minuten Material mit Einzeltönen und Akkorden.
Das Audio bleibt privat; ins Repo kommen nur die daraus berechneten Kurven.
