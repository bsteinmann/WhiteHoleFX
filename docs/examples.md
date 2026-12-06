# Beispielprojekte

Die Beispiele liegen in `examples/`, nach Themen in Untergruppen. Im Studio erscheinen dieselben Gruppen als Untermenüs unter
**Datei → Beispiele**. Prüfen ohne GPU geht mit `whitehole_cli <datei> --check`, rendern mit `--software --frames 20`.

| Gruppe | Datei | Zeigt |
| --- | --- | --- |
| Einstieg | `einstieg/wand.whfx` | 16×8-Matrix und Strip mit drehendem Verlauf; kleinstes sinnvolles Projekt |
| Einstieg | `einstieg/regler.whfx` | Plasma mit Spiegeln, Zoom und LFO-Drehung; alle Reglertypen |
| Einstieg | `einstieg/looks.whfx` | drei gespeicherte Looks für den Live-Modus |
| Einstieg | `einstieg/cuelist.whfx` | dieselben Looks als Cuelist: GO, Zeit-Auslöser, Taste F5, Delay/Fade, Schwarz am Ende |
| Einstieg | `einstieg/zwei-ausgaenge.whfx` | zwei unabhängige Output-Nodes auf getrennte Fixtures (Wand, Decke) in einem Graph |
| Effekte (2D) | `effekte/gewitter.whfx` | Blitze über Plasma-Wolken |
| Effekte (2D) | `effekte/schuss.whfx` | Shot-Node: eine Scan-Linie pro Schlag und ein sich ausdehnender Kreis bei jedem vierten Schlag, sonst unsichtbar (Shot `active` als Blend-`amount`) |
| Effekte (2D) | `effekte/schlag-kreis.whfx` | ein Kreis dehnt sich bei jedem Schlag aus (Clock → Shot → Map → Sphere) |
| Effekte (2D) | `effekte/funken.whfx` | Funken (Particles) |
| Effekte (2D) | `effekte/formen.whfx` | Expanding Shapes als One shot: bei jedem Schlag wächst ein Stern aus der Mitte (Shot `progress` → `progress`) |
| Effekte (2D) | `effekte/labyrinth.whfx` | Labyrinth: vier Läufer mit Schweif auf einem 32x16-Raster |
| Effekte (2D) | `effekte/kaleidoskop.whfx` | Metaballs im Kaleidoskop |
| Effekte (2D) | `effekte/laufschrift.whfx` | Laufschrift |
| Spiele | `spiele/pong.whfx` | Pong, Rechner gegen Rechner, Punkte als einzelne LEDs |
| Spiele | `spiele/pong-takt.whfx` | Pong im Takt: zwei Schläge je Überquerung, Treffer lassen das Bild aufleuchten |
| Audio | `audio/audio.whfx` | Equalizer mit pulsierendem Hintergrund |
| Audio | `audio/takt.whfx` | Effekte im Takt der Musik |
| Audio | `audio/oszilloskop.whfx` | Wellenform als Oszilloskop |
| Audio | `audio/techno.whfx` | Kick/Hi-Hat-Erkenner: Audio Flash, Audio Shockwave und Phrasen-Sequencer (jeder vierte Kick) |
| DMX | `dmx/fader.whfx` | DMX Out und DMX Color Out: Nebel-Dimmer und RGB-Wash als reine DMX-Kanäle, ohne eigenes LED-Fixture |
| 3D | `3d/ausrichtung.whfx` | Position Test: Achsen, Startecke und Verkabelung eines 6×4×8-Quaders prüfen |
| 3D | `3d/plasma-wuerfel.whfx` | Plasma durch die Tiefe eines 8×8×8-Cubes, Color Map, Rotate 3D |
| 3D | `3d/wuerfel-hohl.whfx` | hohler Würfel aus 6 Matrizen zu je 32×32 LEDs (nur die Außenhaut), Projektion „Box“: 2D-Effekte (Plasma, Labyrinth, Text) laufen auf jeder Seite |
| 3D | `3d/scheibe.whfx` | Scan Line als Scheibe, die ein LFO durch den Cube fährt |
| 3D | `3d/regentropfen.whfx` | Ripples als Kugelschalen (Volume) und blinkende Würfel (Fading Pixels, Volume) |
| 3D | `3d/saeule.whfx` | ein Strip als Schraube um eine Säule (Punktwolke) mit Helix und Wellenfront |
| Daten | `daten/bogen.csv` | LED-Positionen auf einem Bogen zum Import (Stage Config → Punktwolke importieren) |

Neue Beispiele kommen in die passende Gruppe oder in eine neue Unterordner (der Name erscheint dann großgeschrieben im Menü;
für einen übersetzten Namen gibt es `groupTitle` in `apps/whitehole_studio/main_window_actions.cpp`). Der Test
`Beispiele: jede Datei in examples/ …` lädt und kompiliert jede `.whfx`-Datei, auch in Unterordnern.
