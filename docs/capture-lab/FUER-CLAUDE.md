# REF-001 · Die vorhandene Messung verwechselt Dynamik mit Klangfarbe

**Status** Offen · Gruppe Messverfahren · Grundlage Strata 0.4.3 · [maschineller Befund](Beispielbefund.json)

## Was wurde beobachtet?

Auf sechs zurückgehaltenen Fenstern derselben Aufnahme wurde die Variante Obsidian II mit maximalem Touch kein einziges Mal richtig zugeordnet. Die Suche hat nur die klangliche Hüllkurve verwendet. Sie wurde dreimal dem ursprünglichen Obsidian II, zweimal Alloy und einmal Precision zugeordnet. Ohne die vierte Variante erkannte die Suche 15 von 18 Grundrig-Beispielen richtig.

## Was folgt daraus?

Der Index kann bei dieser Dynamikänderung irreführen. Das bedeutet weder, dass der neue Regler wirkungslos ist, noch dass man ihn im Blindtest besser findet. Im kontrollierten Versuch waren bei +12 dB am Eingang 2,62 dB Ausgangshub ohne Touch und 4,70 dB mit maximalem Touch messbar. Die Eingangspegel sind einem unbekannten fertigen Gitarrentrack nicht anzusehen.

## Wie lässt sich der Fall nachstellen?

1. Drei Grundrigs und B mit Touch 100 % auf mindestens zwei voneinander unabhängigen, freigegebenen DIs rendern. Gleiche Eingangsreferenz, identische Zeitfenster und gleiches Routing verwenden. Die zugrunde liegenden Rezepte stehen in `tools/rigmatch/gen2.json`. Referenzdateien und Gewichte lokal halten.
2. Als erste Vergleichsbasis je Rig sechs Fenster à sechs Sekunden verwenden. Bei 48 kHz nicht überlappende Hann-Fenster von 4096 Samples bilden. Fenster behalten, deren mittlere quadratische Energie mehr als 4 % des 90. Perzentils des jeweiligen Ausschnitts beträgt.
3. Leistung in 19 Terzbändern von 125 Hz bis 8 kHz summieren. In dB je Frame den Mittelwert von 400 Hz bis 2,5 kHz abziehen und die Untergrenze auf −48 dB setzen. Median über Frames, danach über die sechs Fenster. Gewicht beim mittleren Absolutfehler von tief nach hoch für die ersten drei Bänder 0,25, die nächsten drei 0,65, die nächsten zehn 1 und die letzten drei 0,5.
4. Eine andere DI ausschließlich als unbekannten Ausgang präsentieren. Die erste Suche bekommt keinen Zugriff auf die trockene Aufnahme. Verwechslungsmatrix, unentschiedene Fälle und Wahl des Hörers erfassen. Den früheren Ein-Take-Versuch getrennt ausweisen.
5. Als Gegenprobe zeitliche Merkmale hinzufügen. Danach gepaarte Daten separat testen. Die messbare Eingangskennlinie darf ausschließlich im gepaarten Durchlauf verwendet werden.

## Wann ist es besser?

Bei gleicher Abdeckung muss die zuvor verwechselte Klasse häufiger richtig zugeordnet werden, ohne mehr falsche Zuordnungen insgesamt. Werden unsichere Fälle abgewiesen, zusätzlich deren Anzahl und Anteil nennen. Hörpräferenz und Zielähnlichkeit auf neuen Riffs getrennt dokumentieren. Zeigen die Daten weiterhin keine eindeutige Unterscheidung, dem Nutzer die Familie und die verbleibende Unsicherheit zeigen.

**Aktuell kein Auftrag für einen neuen Amp-Regler.** Zuerst muss die Auswertung eine nachweislich vorhandene Funktion erkennen oder sich zuverlässig enthalten.
