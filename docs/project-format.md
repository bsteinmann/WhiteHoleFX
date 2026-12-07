# Projektdatei und Konsolen-Runner

Ein Projekt (Layout, Effektgraph, Ausgabe) liegt in einer Textdatei, üblicherweise `*.whfx`.
Sie ist von Hand les- und schreibbar und lässt sich gut in Git vergleichen. Die GUI wird
dieselbe Datei schreiben. Beispiel: [`examples/einstieg/wand.whfx`](../examples/einstieg/wand.whfx).

## Schnellstart

```
whitehole_cli examples/einstieg/wand.whfx --check            # prüfen, ohne GPU, ohne Netzwerk
whitehole_cli examples/einstieg/wand.whfx                    # rendern und senden (braucht das GPU-Backend)
whitehole_cli examples/einstieg/wand.whfx --frames 200 --fps 30 --software
```

`--dmx-in artnet,sacn` schaltet den DMX-Eingang für die DMX-Nodes ein (UDP 6454 bzw. 5568); ohne die
Option liefern sie dauerhaft „kein Signal“, und der Runner weist darauf hin. `--check` nennt die
Universen, die das Projekt liest.

`--check` baut denselben Ausgabeplan wie der Betrieb und beschreibt ihn: wie viele LEDs, welche
Pakete an welche Adresse und in welches Universe gehen. Doppelt belegte Kanäle, fehlende Ziele
oder zu lange Strips fallen so vor dem ersten Paket auf.

Ohne `--frames` läuft der Runner bis Strg+C. Er beendet geordnet: laufende Frames werden noch
ausgeliefert, dann erscheint eine Zusammenfassung (Frames, verworfene Frames, Pakete, Fehler).

## Nodes nachschlagen

```
whitehole_cli --list-nodes                  # alle Node-Typen, nach Kategorie
whitehole_cli --describe-node wh.generator.noise     # Ports, Parameter (mit Bereich, Standard, Auswahl) eines Typs
whitehole_cli --benchmark both --quick              # Leistungsmessung ohne Projekt, siehe benchmark.md
```

So findest du beim Schreiben einer `.whfx`-Datei von Hand die Typnamen, Port- und Parameterschlüssel
(Auswahl-Parameter stehen in der Datei als Zahl, die Ausgabe nennt die Bedeutung jeder Zahl).

## Vorschau als Bild

```
whitehole_cli wand.whfx --check --snapshot layout.png     # Layout, ohne GPU
whitehole_cli wand.whfx --frames 60 --snapshot bild.png   # der 60. Frame, wie ihn die LEDs zeigen
whitehole_cli wand.whfx --snapshot bild.png --size 1280x720
```

Jede LED erscheint als Punkt an ihrer Position (von vorn, y nach oben; hat das Layout Tiefe,
schräg von vorn oben). Das Bild zeigt die Farben vor der Ausgabeumrechnung (Gamma, Helligkeit,
Farbreihenfolge), also so, wie der Effekt sie meint. Ausgeschaltete LEDs bleiben als dunkle
Punkte sichtbar.

Die **Layout-Vorschau** (`--check --snapshot`) färbt jedes Fixture mit einem eigenen Farbton und
macht es entlang des Kabels heller: Die erste LED am Kabel ist die dunkelste. So sieht man auf
einen Blick, ob eine Matrix richtig herum liegt und wo die Serpentine umkehrt.

Ohne `--frames` rendert `--snapshot` genau einen Frame. Die Dateien sind unkomprimierte PNGs
(einige hundert KB bis wenige MB). In der CI liegt das Bild des Beispielprojekts als Artefakt
„vorschau“ am Lauf.

## Aufbau der Datei

Zeilenweise; Wörter durch Leerzeichen getrennt; `#` beginnt einen Kommentar; Wörter mit
Leerzeichen stehen in `"Anführungszeichen"` (darin gelten `\"`, `\\`, `\n`). Zahlen mit Punkt
(`1.5`), keine Tausendertrenner. Die erste Zeile ist immer `whitehole-project 1`.

```
whitehole-project 1

settings fps 40 normalize stretch sacn-priority 100 source-name "WhiteHoleFX"

destination 0 192.168.1.50 protocol artnet name "Wand"   # Nummer, IPv4 oder "multicast", optional Port
destination 1 multicast protocol sacn
destination 2 10.0.0.7 6455 protocol ddp

fixture "Panel links" at 0 0 0        # "at x y z" ist optional (Standard 0 0 0)
  matrix 16 8 pitch 1 1 start top-left first rows serpentine
  patch artnet destination 0 universe 3 channel 1 order GRB gamma 2.2 brightness 1
end

node a wh.generator.gradient
  set angle 30                        # Wert nach dem Typ des Parameters
  set colorA 1 0 0 1
end
node b wh.transform.mirror
end
connect a.out -> b.source
output b.out                          # dieser Ausgang wird auf die LEDs abgetastet
```

### `settings` (optional, Schlüssel in beliebiger Reihenfolge)

| Schlüssel | Bedeutung | Standard |
|---|---|---|
| `fps <zahl>` | Bildrate, größer 0, höchstens 1000 | 40 |
| `normalize stretch\|keep-aspect` | wie das Layout auf den Einheitswürfel abgebildet wird | stretch |
| `sacn-priority <0..200>` | sACN-Priorität | 100 |
| `source-name <text>` | Name der sACN-Quelle; aus ihm wird auch die stabile Sender-ID abgeleitet | WhiteHoleFX |
| `strict-inputs on\|off` | `on`: ein unverbundener Eingang von Blend, Mix, Crossfade, Add oder Mask ist ein Fehler (LEDs aus); `off`: er gilt als durchsichtiges Schwarz | off |

### `destination <nummer> <adresse|multicast> [port] [protocol artnet|sacn|ddp] [name "<name>"]`

Die Nummern müssen der Reihe nach bei 0 beginnen. Port 0 oder weggelassen: Standardport des
Protokolls (Art-Net 6454, sACN 5568, DDP 4048). `multicast` gilt nur für sACN
(Gruppe `239.255.<Universe hoch>.<Universe tief>`). Nur IPv4-Zahlen, keine Hostnamen.

Das **Protokoll gehört zum Controller** (seit 0.61). Jede `patch`-Zeile eines Fixtures muss dazu passen; die Zeile nennt es
weiterhin (`patch sacn destination 1 …`), damit ältere Programme die Datei lesen können. In **Dateien ohne `protocol`** (älter als
0.61) bekommt jeder Controller das Protokoll seiner Patches; benutzen Patches mit verschiedenen Protokollen dieselbe
Nummer, entsteht für jedes weitere Protokoll ein zusätzlicher Controller mit derselben Adresse (hinten angehängt, die Patches ziehen
um). Ein Controller ohne Patch ist Art-Net, bei Adresse `multicast` sACN. Steht `protocol` in der Datei und ein Patch nennt ein
anderes, ist das ein Fehler mit dem Namen des Fixtures. Art-Net zählt Universen ab 0 (bis 32767), sACN ab 1 (bis 63999); die Zahl in
`universe` ist immer die des Protokolls. Das Studio verschiebt sie beim Protokollwechsel eines Controllers um 1.

### `fixture "<name>" [at x y z] [rotate x y z] [projection volume|faces|box] [type "<name>"]` … `end`

Genau eine Form pro Fixture, beliebig viele Patches:

| Anweisung | Bedeutung |
|---|---|
| `matrix <spalten> <zeilen> [pitch px py] [start <ecke>] [first rows\|columns] [serpentine]` | Ecke: `top-left`, `top-right`, `bottom-left`, `bottom-right` |
| `strip <anzahl> from x y z to x y z` | gerader Strip |
| `grid <nx> <ny> <nz> [pitch x y z] [order XYZ\|XZY\|YXZ\|YZX\|ZXY\|ZYX] [serpentine] [flipx] [flipy] [flipz]` | 3D-Gitter (Cube). `flipx/flipy/flipz`: Das Kabel beginnt am oberen Ende dieser Achse (Startecke); ohne sie bei x=0, y=0, z=0 (unten links hinten) |
| `ring <anzahl> [radius r] [start winkel] [ccw]` | Ring (Kreis) in der x-y-Ebene; Mittelpunkt bei (r, r, 0); erste LED bei `start` (Grad, 90 = oben), danach im Uhrzeigersinn (`ccw`: dagegen) |
| `helix <anzahl> [radius r] [height h] [turns n] [start winkel] [ccw]` | Spirale: ein Strip um die y-Achse gewickelt, von unten nach oben |
| `cylinder <leds-je-ring> <ringe> [radius r] [height h] [start winkel] [ccw] [straight]` | Säule: Ringe übereinander (Mittelachse bei x = z = r), das Kabel läuft Ring für Ring von unten nach oben; jeder zweite Ring läuft rückwärts, außer bei `straight` |
| `point x y z` | eine LED einer Punktwolke, in Kabelreihenfolge; beliebig oft (aus CSV/JSON importierbar, siehe `docs/mapping.md`) |
| `patch <artnet\|sacn\|ddp> destination <n> [universe u] [channel c] [offset o] [order RGB…] [gamma g] [brightness b]` | wohin das Fixture geht |
| `… [skip-first s] [skip-every n skip-count k]` | Pixel am Kabel, die nicht leuchten (zum Beispiel ein Pixel als Signalverstärker): `s` Pixel vor der ersten LED, nach je `n` LEDs `k` Pixel. Sie bekommen Schwarz, belegen aber ihre Kanäle; die Adressen danach rücken weiter |

`rotate x y z` dreht das ganze Fixture (Grad, um die Mitte seiner Box, Reihenfolge x, y, z). `projection` legt fest, wie die LEDs zu den
Koordinaten kommen, die ein Effekt sieht: `volume` (Standard, aus der Position im Raum), `faces` (jedes Fixture bekommt sein eigenes
2D-Bild aus der Lage in der eigenen Matrix) oder `box` (von außen auf die Box aller `box`-Fixtures projiziert, zum Beispiel ein hohler
Würfel aus sechs Matrizen als gefaltete 2D-Fläche; Fläche vorne/hinten (x, y), links/rechts (z, y), oben/unten (x, z)). Bei `faces` und
`box` ist die dritte Koordinate immer 0; die 3D-Vorschau und die Ausgabe-Adressen ändern sich nicht. Ohne die Angabe gilt `volume`, sie
wird nur geschrieben, wenn sie abweicht. `type "Name"` verweist auf ein
Fixture dieser Show (`fixturetype`, siehe unten); die Form steht dann dort und im Fixture selbst nicht.

Koordinaten und Reihenfolge der LEDs: siehe [Mapping](mapping.md). Verteilung auf Universen
und Grenzen (170 LEDs je Universe): siehe [Ausgabe](output.md). `offset` gilt nur für DDP,
`universe` und `channel` nur für Art-Net und sACN.

### `fixturetype "<name>"` … `end`

Ein benanntes Fixture mit genau einer Form (`matrix`, `strip`, `grid`, `ring`, `helix`, `point`), ohne Lage und ohne Patch. Es
steht vor den Fixtures, die es mit `type "<name>"` verwenden. Ändert man dieses Fixture, folgen alle Exemplare; Lage, Drehung und
Patch behält jedes Exemplar. Alte Programmversionen kennen diese Anweisungen nicht (das Format bleibt Version 1).

Ein **Export** eines Fixtures (Reiter Fixtures → Export, siehe [Studio](studio.md)) ist eine solche Datei ohne Fixtures
und Nodes: Kopfzeile `whitehole-project 1`, Kommentare und nur `fixturetype`-Blöcke (ein oder mehrere). Import liest sie
wieder ein und legt die enthaltenen Fixtures in der aktuellen Show an; es gibt dafür keine automatisch geladene oder im
Hintergrund zusammengeführte Bibliothek mehr - der Pfad wird jedes Mal per Dateidialog frei gewählt.

Die **Controller-Bibliothek** (`controller-library.whfx` im Benutzerverzeichnis) hat dasselbe Format, enthält aber nur
`destination`-Zeilen mit `name`; die Namen müssen eindeutig sein. Anders als bei Fixtures gibt es diese automatisch
geladene Bibliothek bei Controllern weiterhin (siehe [Studio](studio.md)).

### `node <name> <typ>` … `end`

`<name>` ist frei wählbar (ohne Punkt) und gilt nur in dieser Datei. Innerhalb des Blocks setzt
`set <parameter> <werte…>` einen Parameter; wie viele Werte folgen, bestimmt der Typ des
Parameters: Wahrheitswert (`true`/`false`), Ganzzahl, Zahl, 2 Zahlen, 3 Zahlen, Farbe (4 Zahlen
r g b a, linear) oder Text. Nicht gesetzte Parameter behalten ihren Standardwert.

`at <x> <y>` legt die Lage des Nodes im Node-Editor fest. Die Zeile ist optional und hat keinen
Einfluss auf das Ergebnis. Fehlt sie bei allen Nodes, ordnet der Editor sie selbst in Spalten an
(Quellen links, Ausgang rechts). Der Writer schreibt `at` immer. Ältere Programmversionen kennen
die Zeile nicht und lehnen solche Dateien ab; die Formatversion bleibt 1, weil neuere Programme
alte Dateien unverändert lesen.

`bypass` (ohne Argumente, nur bei Field-Nodes) überbrückt den Node: Er bleibt im Graphen, reicht aber seinen
ersten Field-Eingang unverändert weiter; ohne verbundenen Field-Eingang (Generatoren) liefert er Transparent.
Der Writer schreibt die Zeile nur für überbrückte Nodes. Ältere Programmversionen lehnen sie ab.

`label "<Text>"` (vom Nutzer gewünscht: Nodes müssen benennbar sein, sonst gerät man bei vielen Nodes
desselben Typs - etwa 32 DMX-Nodes - durcheinander) gibt dem Node einen eigenen, frei wählbaren Namen
(höchstens 64 Zeichen), den das Studio statt des Node-Typs anzeigt (Node-Editor, Parameter-Dock, Menüs wie
"Node" im DMX-Monitor). Die Zeile ist optional; ohne sie zeigt die Oberfläche den Anzeigenamen des Typs,
durchnummeriert bei mehreren Nodes desselben Typs. Anders als `<name>` im Blockkopf (nur eine Lesehilfe für
diese Datei, siehe oben) ist `label` ein echter, gespeicherter Wert. Der Writer schreibt die Zeile nur für
Nodes mit eigenem Namen. Ältere Programmversionen lehnen sie ab.

### `group`, `region` und `target` (mehrere Outputs)

```
group "Bühne links" "Matrix 1" "Matrix 2"     # benannte Gruppe von Fixtures (mindestens eins)
region Mitte 0.25 0.5 0.5 0.25                 # benanntes Rechteck: links oben breite höhe (Anteile 0..1, oben zählt von oben)
node a wh.output.canvas
  target fixture "Matrix 1"                    # im node-Block eines Output-Nodes; fixture, group oder region, beliebig oft
end
```

Gruppen und Regionen stehen vor den Nodes und gelten für das ganze Projekt (nicht in look-Blöcken). Ein vollständiges Beispiel: [`examples/einstieg/zwei-ausgaenge.whfx`](../examples/einstieg/zwei-ausgaenge.whfx). Das Studio schreibt aus den `target`-Zeilen das Rechteck in `left`, `top`, `width`, `height` des Output-Nodes und hält es aktuell.

### `connect <node>.<ausgang> -> <node>.<eingang>` und `output <node>.<ausgang>`

Verbindungen werden beim Lesen geprüft (Typen, Zyklen, Eingang schon belegt). `output` ist
Pflicht zum Rendern, nicht zum Prüfen.

Optional folgt die **Skalierung am Kabel**: `connect lfo.out -> rot.angle scale 360 offset 0`. Ein Zahlenwert, der in einen
Zahlenparameter (Zahl oder Ganzzahl) läuft, wird als `Wert * scale + offset` übergeben und danach auf den Bereich des Parameters
begrenzt. Ohne die Angaben gilt `scale 1 offset 0`; die Zeile wird dann auch nicht geschrieben. Beide Zahlen sind endlich und
betragsmäßig höchstens 1e9. Farben, Schalter und Trigger ignorieren die Skalierung. Ältere Programme lehnen Dateien mit
`scale`/`offset` ab.

### `nodegroup "<name>"` … `end` (Gruppe von Nodes)

Eine Gruppe fasst Nodes zu einer Kachel mit selbst gewählter Schnittstelle zusammen (siehe [Studio](studio.md)). Sie ist nur ein
Behälter: Die Nodes und Kabel bleiben normale `node`- und `connect`-Zeilen, der Compiler sieht von Gruppen nichts. Der Block steht
**hinter** den `node`- und `connect`-Zeilen seines Graphen (Hauptgraph oder `look`), weil er Nodes beim Namen nennt.

```
nodegroup "Plasma mit Farbwechsel"
  at 120 40                      # Lage der Kachel im Node-Editor
  color 0.5 0.25 1               # Farbe der Kachel (0 bis 1)
  expanded                       # aufgeklappt; ohne die Zeile ist die Gruppe zugeklappt
  member n1 n2 n3                # die Nodes der Gruppe
  port n3.out as "Ausgang"       # nach außen gezeigter Ein- oder Ausgang, mit Beschriftung
  param n1.speed as "Tempo"      # nach außen gezeigter Regler
end
```

Ein Node steckt in höchstens einer Gruppe, Gruppennamen sind eindeutig (bis 64 Zeichen), jeder `port` und `param` gehört zu einem
Mitglied und steht nur einmal da. Wird ein Node gelöscht, verlässt er die Gruppe samt Schnittstelle; eine leere Gruppe verschwindet.

### `look "<name>" fade <sekunden>` ... `endlook`

Ein gespeicherter Effekt (siehe [Looks und Live-Betrieb](studio.md)). Zwischen `look` und `endlook` stehen
`node`, `connect` und `output` wie im Hauptteil, aber nur die Nodes, die am Ausgang des Looks hängen. Looks
stehen nach dem Hauptgraphen. Namen sind eindeutig (höchstens 64 Zeichen, keine Steuerzeichen), `fade` liegt
zwischen 0 und 600 Sekunden. Node-Namen gelten je Look für sich. Ältere Programme lehnen Dateien mit Looks ab.

```
look "Regen blau" fade 3
  node n1 wh.generator.solid
    set color 0 0.2 1 1
  end
  node n2 wh.output.canvas
  end
  connect n1.out -> n2.source
  output n2.out
endlook
```

Optional steht im Look eine Zeile `thumb <breite> <höhe> <hex>`: das Standbild für den Look-Knopf im Live-Fenster
(RGB, 3 Bytes je Pixel, Zeile für Zeile, als Hex-Text; Breite und Höhe 1 bis 128, heute 96 × 54 (bis 1.1.x: 32 × 18; alte Standbilder bleiben lesbar)). Es wird beim Speichern des
Looks aus der aktuellen Ausgabe aufgenommen und ist reine Anzeige. Ältere Dateien ohne die Zeile bleiben gültig (der Knopf
zeigt dann nur den Namen); ältere Programme lehnen die Zeile ab.

### `cue name "<name>" look <look> trigger <art> ...`

Eine Zeile der Cuelist (siehe [Cuelist](studio.md)), nach den Looks. Die Reihenfolge der Zeilen ist die Reihenfolge der
Cues. Alle Angaben außer `trigger` sind optional und stehen in beliebiger Reihenfolge in derselben Zeile:

| Angabe | Bedeutung |
|---|---|
| `name "<text>"` | frei wählbarer Name (darf fehlen) |
| `note "<text>"` | freie Notiz zum Cue, auch mehrzeilig (`\n` im Text); steht in der Cuelist und im Cue-Dialog |
| `look <name>` | Name eines Looks der Datei; fehlt die Angabe, blendet der Cue nach Schwarz |
| `trigger go` | von Hand: GO-Knopf oder Leertaste |
| `trigger time <s>` | selbsttätig `<s>` Sekunden, nachdem der vorige Cue fertig eingeblendet ist |
| `trigger key <taste>` | eine Taste (`F5`, `A`, `1`), von jedem Stand aus |
| `trigger dmx artnet\|sacn <universe> <kanal>` | DMX-Kanal steigt auf `threshold` (1 bis 255, Standard 128) oder höher |
| `trigger audio` | der nächste Beat |
| `delay <s>` | Sekunden zwischen Auslöser und Beginn der Überblendung (0 bis 3600) |
| `fade <s>` | Sekunden der Überblendung (0 bis 3600, Standard 2) |

Ein `look`, den es nicht gibt, ist ein Lesefehler. Ältere Programme lehnen Dateien mit Cues ab.

```
cue name "Regen" look Regen trigger time 6 fade 3
cue name "Feuer" look Feuer trigger key F5 delay 1.5 fade 1.5
cue name "Ende" trigger go fade 4
```

### `livegrid <spalten> <zeilen>` und `cell <zeile> <spalte> look <look> ...` (Live-Raster)

Das feste Raster des Live-Modus (Entwurf: `docs/entwurf-live-raster.md`). `livegrid` legt die Größe fest (je 1 bis 16),
jede `cell`-Zeile belegt ein Feld mit einem Look der Datei; **Zeile und Spalte zählen ab 1**. Nicht genannte Felder sind
leer. Derselbe Look darf in mehreren Feldern liegen, jedes Feld hat seine eigenen Einstellungen:

```
livegrid 4 3
cell 1 1 look Nebel
cell 1 2 look Nebel flash in 0.25 return 2
cell 2 1 look "Bunte Welle"
```

- `flash`: das Feld flasht (läuft nur, solange gehalten). `in <s>` und `return <s>` (je 0 bis 600) gibt es nur zusammen mit
  `flash`; ohne sie gilt die Überblendzeit des Looks.
- `overlay` (nur zusammen mit `flash`): das Flash legt sich über den laufenden Look, statt ihn zu ersetzen
  (`cell 1 2 look Nebel flash overlay in 0.25 return 2`). Programme ohne Overlay-Unterstützung lesen solche Zeilen nicht.
- `livegrid` darf nur einmal vorkommen und muss vor den `cell`-Zeilen stehen. Ein Feld außerhalb, ein doppelt belegtes
  Feld oder ein Look, den es nicht gibt, ist ein Fehler.
- Ältere Dateien ohne `livegrid` bleiben gültig: der Player baut das Raster dann aus den Looks (zeilenweise, mit dem
  `trigger`/`in`/`return` des Looks); beim nächsten Speichern steht es in der Datei. `trigger`, `in` und `return` im
  `look`-Block bleiben als Vorgabe für diese Übernahme. Programme bis 1.1.x lesen Dateien mit `livegrid` nicht.

## Fehlermeldungen

Jede Meldung nennt die Zeile: `Zeile 7: Node-Typ "wh.x" hat keinen Parameter "tempo"`. Fehler in
einem `fixture`-Block nennen die Zeile des Blockanfangs und den Namen. Was nur mit einer GPU
auffällt (Shader lässt sich nicht übersetzen), meldet der Runner beim Start.

## Speichern

`writeProject` (in `wh_project`) schreibt dasselbe Format. Die Ausgabe ist deterministisch:
Nodes heißen `n1`, `n2`, … in Graph-Reihenfolge, alle Parameter werden ausgeschrieben, damit
sich eine Datei nicht ändert, wenn ein späteres Release einen Standardwert ändert.
Lesen–Schreiben–Lesen ergibt denselben Text (auch mit Looks); das prüft ein Test.

## Noch nicht in Version 1

Lage und Beschriftung der Nodes im Editor (kommt mit der GUI), Drehung von Fixtures, mehrere
Szenen, Hostnamen als Ziel. Eine neue Formatversion wird die Zahl in der ersten Zeile erhöhen;
ältere Programme melden dann „Formatversion N wird nicht unterstützt“.

## Alte Dateien

Wird ein Node-Typ entfernt oder zusammengelegt, bleibt die alte Datei trotzdem lesbar: Beim Laden schreibt der Parser bekannte Vorgänger in ihren Nachfolger um (Typ, Parameternamen, Ausgangsnamen; `wh.value.audioband`, `audiowave`, `onset`, `beat` gehen im Audio Analyzer bzw. Audio Signal auf). Nodes ohne Nachfolger werden samt ihren Kabeln (`connect`, `output`, Gruppenmitglieder) weggelassen. Alles, was dabei geschieht, steht als Liste in `Project::loadNotes`, das Studio zeigt sie nach dem Laden. Die Datei selbst bleibt unverändert, bis man speichert. Umwandlungen stehen in `libs/wh_project/src/project_legacy.cpp` (Tabelle `upgrades()`); ein künftig entfernter Node bekommt dort einen Eintrag.
