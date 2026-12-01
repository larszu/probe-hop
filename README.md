# Probe Hop

Ein eigenes Endlos-Hüpfspiel für den Game Boy: Ein Tastkopf springt nach oben über Plattformen in Signalform. Läuft auf dem **ZOYI ZT703S mit OpenOSC + Retro-Go** (Kern `gb` oder `tgbdual`) und in jedem Game-Boy-Emulator.

| Plattform | Verhalten |
|---|---|
| Rechteckpuls | fest |
| Sinusbogen | wandert links/rechts |
| Rauschlinie | trägt genau einmal, dann weg |
| Spule | großer Sprung |

Höhe zählt in „mV“, der Bestwert bleibt im Modul-RAM gespeichert. Wer unten herausfällt: **SIGNAL LOST**.

## Steuerung

| Game Boy | ZT703S (Retro-Go-Standard) | |
|---|---|---|
| ← → | Pfeiltasten | bewegen (am Rand geht es auf der anderen Seite weiter) |
| START | F1 | starten, pausieren |

## Auf den ZT703S

`probe-hop.gb` aus dem neuesten Release nach `/openosc/games/roms` kopieren, mit **F4** beim Einschalten Retro-Go starten, Spiel wählen, **F1**.

## Bauen

GBDK-2020 4.6.0 nach `./gbdk` entpacken, dann `make`. Der CI-Workflow baut die ROM, spielt sie mit PyBoy automatisch an (startet, klettert, Game Over, Bestwert übersteht einen Neustart) und hängt ROM und Screenshots an jedes `v*`-Release.

Lizenz: MIT. Alle Grafiken und Töne sind eigene Arbeit.
