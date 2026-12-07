# Field-Nodes und der Feld-Compiler

Dieses Dokument beschreibt, wie ein Field-Node aufgebaut ist und was der Compiler
(`wh_compiler`) daraus macht. Es richtet sich an alle, die einen Node schreiben,
eingebaut oder später als Plugin.

## Das Modell

Ein **Field** ist eine Funktion von Koordinate und Zeit auf eine Farbe:

```wgsl
fn wh_field(p: vec3<f32>) -> vec4<f32>
```

- `p` liegt in [0,1]³. Bei einem 2D-Canvas ist `p.z = 0`.
- `@volume` (nur für Node-Autoren) ist wahr, wenn die LED-Karte Ausdehnung in z hat. Nodes mit `space` *Auto* (Sphere, Box, Ripples, Metaballs, Starfield, Fading Pixels, Expanding Shapes) wählen damit selbst zwischen 2D und 3D.
- `@phase(schluessel)` (nur für Node-Autoren) ist die **aufsummierte Phase** eines Zahlen-Parameters, also das Integral
  seines Werts über die Zeit. Dafür statt `@time * @param(speed)` benutzen: Wer den Regler `speed` verstellt, ändert
  sonst das ganze Produkt auf einmal, und die Animation springt (beim Labyrinth tauchten die Läufer an neuen Stellen
  auf). Mit `@phase(speed)` bleibt die Phase im Augenblick der Änderung gleich und läuft mit der neuen Rate weiter;
  bei unberührtem Regler ist der Wert bitgleich zu `Zeit * Regler`. Der Compiler legt dafür einen eigenen Slot je
  (Node, Parameter) an (`SlotOrigin::Phase`), `packParameters` füllt ihn mit Hilfe des `PhaseTracker` (je `FieldPass`
  ein Verfolger, der Versatz hängt an der Node-Nummer: Strukturwechsel behalten ihn, ein neu eingesetzter Node beginnt
  bei `Zeit * Regler` wie früher). Wird die Rate im Shader umgeformt, gibt `@phase(schluessel, kurve)` die Umrechnung an, die
  *vor* dem Integrieren auf den Reglerwert wirkt: `abs` (Betrag; die Richtung steckt woanders, z. B. Text),
  `quadratic` (auf 0..1 begrenzt, quadriert, mal 3; Tempo-Kurve von Noise), `reciprocal` (1 / max(Wert, 0,05); Particles:
  Durchläufe pro Lebensdauer). Grenze: Bei **Particles** skaliert die Lebensdauer zusätzlich die Flugstrecke jedes
  Teilchens (`Alter × Lifetime`); der Zeitpunkt, zu dem ein Teilchen neu entsteht, springt nicht mehr, seine Bahn ändert sich
  mit dem Regler aber weiterhin im selben Augenblick. Beim **Text** ist das Umschalten der Richtung (Vorzeichen von
  `speed`) ein Spiegeln der Schrift, kein stetiger Übergang. Wird auch beim Springen der Zeit (Zeitleiste, Neustart) nicht falsch, weil die Phase eine reine
  Funktion der Zeit für den aktuellen Reglerstand ist.
- `@aspect`/`@aspectZ` (nur für Node-Autoren) sind die echten Seitenverhältnisse der Leinwand (Breite/Höhe
  bzw. Breite/Tiefe), aus der tatsächlichen Ausdehnung der LED-Karte in Weltkoordinaten berechnet (bei der
  Canvas-Textur/Vorschau exakt aus der Pixelauflösung). Ohne bekannte Ausdehnung auf einer Achse (eine
  einzelne Reihe, ein flaches Fixture in z) bleibt das jeweilige Verhältnis bei 1. Löst nach und nach die
  Nodes ab, die bisher einen Parameter `aspect` von Hand nachpflegen mussten (siehe deren Beschreibung
  unten, z. B. Kaleidoscope/Tunnel/Vortex/Text/Pong/Labyrinth).
- `@columns`/`@rows` (nur für Node-Autoren) sind die echte Spalten-/Zeilenzahl (LEDs über Breite/Höhe):
  bei der Canvas-Textur/Vorschau exakt die Pixelauflösung, bei der echten LED-Karte geschätzt aus der
  Box-Größe und dem feinsten LED-Abstand über alle Fixtures. Ohne bekannten Abstand (z. B. eine reine
  Punktwolke) oder Ausdehnung bleibt der Wert 0 (unbekannt) - anders als bei `@aspect`, wo 1 die unbekannt-
  Konvention ist, da 0 dort kein gültiges Seitenverhältnis wäre. Löst nach und nach die Nodes ab, die
  bisher `columns`/`rows` von Hand nachpflegen mussten (Random Pixels, Digital Rain).
- **Mit „Projektion“** (`Fixture::projection`, siehe `docs/entwurf-flaechenabbildung.md`) beziehen sich `@aspect`,
  `@aspectZ`, `@columns` und `@rows` auf die Bezugsgruppe der LED-Karte: die Fixtures mit Projektion *Volume*, wenn es
  welche gibt, sonst die Box aller *Box*-Fixtures (z. B. ein hohler Würfel aus sechs 32x32-Matrizen: Verhältnis 1,
  32 x 32 LEDs je Fläche, `@volume` falsch), sonst das erste *Faces*-Fixture. Der Abstand ist der feinste positive
  LED-Abstand dieser Gruppe. Ohne projizierte Fixtures ändert sich nichts. In gemischten Aufbauten beschreiben die Werte nur
  die Volume-Fixtures, und `@volume` bleibt global (wahr, sobald irgendeine LED `z > 0` hat).
- Die Farbe ist linear RGBA mit „geradem“ Alpha (RGB und Alpha getrennt). Gamma und Farbreihenfolge
  setzt erst der Ausgabe-Pass, der die Farbe zuletzt mit Alpha multipliziert (transparent = LED aus).
  Wer Farben überblendet oder addiert, nimmt `wh_mix_color` und `wh_add_color` (Prelude
  `kColorPrelude` in `builtin_internal.hpp`); sie rechnen vormultipliziert, bei deckenden Farben
  kommt dasselbe heraus wie bei `mix` und `clamp(a + b)`.
- Die Zeit steht in `wh_frame.time` (Sekunden), nie in der Systemuhr.

Der Compiler baut aus allen Nodes, die ein Ziel-Ausgang rückwärts erreicht, **eine**
Funktion `wh_field`. Es gibt keine Zwischentexturen und keine feste Auflösung. Dieselbe
Funktion bedient Matrix, Strip, Cube und Pixelwolke, weil der Konsument sie an
beliebigen Koordinaten abtastet.

## Mitgelieferte Field-Nodes

| Typ | Wirkung | Raum |
|---|---|---|
| `wh.generator.gradient` | Verlauf entlang einer Richtung; `angle` dreht sie in der xy-Ebene, `elevation` kippt sie zur z-Achse (90° = von hinten nach vorn) | 2D, 3D |
| `wh.generator.noise` | Value-Noise, die Zeit läuft über die z-Achse. Alle Regler gehen von 0 bis 1 (direkt mit einem LFO fahrbar): `scale` (2 bis 64 Zellen über die Leinwand, nie die ganze Wand als eine Zelle), `speed` (0 bis 3 Zellen pro Sekunde, quadratisch: unten fein einstellbar), **`density`** (Anteil der Pixel, die an sind: 0 alles aus, 1 alles an, 0,5 die Hälfte), `softness` (0 harte Kante, 1 weich), `colorA` (aus) und `colorB` (an), beide auch von Color-Nodes speisbar | 3D |
| `wh.generator.plasma` | klassisches Plasma; `depth` > 0 legt die Wellen auch durch z (0 = in jeder Ebene gleich); `palette` wählt die Farbgebung (Classic, Fire, Ocean, Neon, oder Custom mit `color1`–`color4`) | 2D, 3D |
| `wh.generator.sphere` | Kugel mit weichem Rand, Mittelpunkt und Radius einstellbar; `space` *Auto* (Standard) zeigt auf einer flachen Matrix einen Kreis, bei räumlicher Anlage eine Kugel | 2D, 3D |
| `wh.generator.wave` | ebene Welle entlang einer 3D-Richtung | 3D |
| `wh.generator.rain` | „Digital Rain“: fallende Pixel mit Spur (`columns` Spalten, 0 = Standard: automatisch aus der echten Breite `@columns`, dann 1 Pixel pro Spalte; > 0: manueller Override; Tempo, Spurlänge, Dichte, Kopf-/Spurfarbe); die Spur ist durchsichtig und lässt sich über andere Effekte legen. Im Cube fallen Säulen in x/z | 3D |
| `wh.generator.solid` | Fläche in einer Farbe (zum Einfärben mit Mask/Blend oder als Blitzfläche) | beliebig |
| `wh.generator.scan` | Scan-Linie / Knight Rider: ein Streifen quer zur Richtung `angle` an der Stelle `position` (0..1), Breite und Weichheit einstellbar; die Position mit einem Dreieck-LFO steuern lässt ihn hin- und herlaufen. Der Rest ist durchsichtig; mit `elevation` wird aus dem Streifen eine Scheibe, die durch den Würfel läuft | 2D, 3D |
| `wh.generator1d.comet` | Gruppe **Generators 1D** (für Strips; alle mit Auswahl `axis` X/Y/Z): Komet mit verblassendem Schweif, `speed` in Durchläufen pro Sekunde (negativ rückwärts), `length`, `bounce` (Ping-pong), Farbe | 1D (jede Achse) |
| `wh.generator1d.pulses` | Pulswellen: `frequency` Wellen über die Länge, `speed`, `sharpness` (weich bis schmale Pulse), zwei Farben | 1D |
| `wh.generator1d.gradient` | „Strip Gradient“: Verlauf A → B → C → A, `repeat` Mal über die Länge, `speed` zum Durchlaufen | 1D |
| `wh.generator1d.meteors` | Bis zu acht Kometen (`count`) mit eigener Geschwindigkeit und eigenem Startpunkt | 1D |
| `wh.generator1d.sparkle` | Funkeln: `cells` Zellen (zum Beispiel die LED-Zahl; 0, Standard: automatisch - bei Achse x die Spaltenzahl, bei Achse y die Zeilenzahl der echten Auflösung, `@columns`/`@rows`, bei Achse z (und ohne bekannte Auflösung) 60; > 0: manueller Override), `density` Anteil, der aufblitzt, `speed` | 1D |
| `wh.generator1d.levelbar` | Pegelbalken: füllt die Achse bis `level` (0..1, per Kabel steuerbar, etwa vom „Audio Analyzer“), `flip`, Farben unten/oben | 1D |
| `wh.generator.ripples` | Wellenringe wie Regentropfen im Wasser (Tropfen pro Sekunde, Ausbreitung, Ringbreite, Farbe), ohne Zustand, durchsichtig außerhalb der Ringe; `space` *Auto* (Standard; flach auf 2D-Matrizen, räumlich bei räumlichem Aufbau) oder *Volume* lässt die Tropfen an Zufallsstellen im Raum fallen und als Kugelschalen wachsen | 2D, 3D |
| `wh.generator.fire` | Feuer: nach oben wanderndes Rauschen mit Hitzeverlauf von unten nach oben, Palette Schwarz–Rot–Gelb–Weiß; `depth` lässt das Rauschen auch in z variieren | 2D, 3D |
| `wh.generator.metaballs` | Metaballs: 1–6 weiche Kugeln wandern auf eigenen Bahnen und fließen ineinander, wenn sie sich nähern (Anzahl, Größe, Tempo, Randweichheit, Hintergrund- und Blobfarbe); `space` *Volume* gibt jeder Kugel eine z-Bahn | 2D, 3D |
| `wh.generator.starfield` | Sternenhimmel: `cells` Zellen je Achse (0, Standard: automatisch ein Feld je LED, also Spalten × Zeilen der echten Auflösung, ohne bekannte Auflösung 16 × 16; > 0: manueller Override, in beiden Richtungen gleich), in jeder mit Wahrscheinlichkeit `density` ein flimmernder Stern (Größe, Flimmertempo, `drift` nach unten, zwei Farben nach Zufall); der Himmel ist durchsichtig und lässt sich über andere Effekte legen; `space` *Volume* setzt die Sterne in ein Raster aus Würfeln. `motion` *Warp* schaltet stattdessen auf radiale Streifen von der Mitte weg um (`cells` = Anzahl der Winkel-Spuren, `warpSpeed` das Tempo, `trail` die Streifenlänge relativ zum Abstand von der Mitte); dabei rein 2D, unabhängig von `space`/`drift`/`twinkle`/`size` | 2D, 3D (Warp nur 2D) |
| `wh.generator.fading` | Fading Pixels: einzelne Zellen leuchten auf und verlöschen, jede in eigenem Takt (`cells` Zellen je Achse, 0, Standard: automatisch ein Feld je LED wie beim Sternenhimmel; Rate, Dichte, `sharpness` = Abklingkurve, zwei Farben nach Zufall); der Rest ist durchsichtig; `space` *Volume* gibt jedem Würfel des Raums seinen eigenen Takt | 2D, 3D |
| `wh.generator.randompixels` | Random Pixels (#24): ein Raster aus `columns` x `rows` Zellen (je 0, Standard: automatisch aus der echten Auflösung `@columns`/`@rows`, ein Feld je LED; > 0: manueller Override); jedes Pixel hat einen eigenen Takt (`rate` Schritte pro Sekunde) und leuchtet je Schritt mit der Wahrscheinlichkeit `density` in einer Zufallsfarbe zwischen A und B; `mode` *Blink* schaltet hart, *Fade* klingt ab; der Rest ist durchsichtig | 2D |
| `wh.generator.shapes` | Expanding Shapes: Formen, die von `cx`/`cy` (`cz`) nach außen laufen. `shape`: Circle, Square, Diamond, Triangle, Hexagon, Polygon und Star (Eckenzahl `points`), Cross (Arme ein Drittel breit), Bars horizontal/vertical (Streifen vom Mittelpunkt nach oben/unten bzw. links/rechts), Spiral (Ringe mit stetigem Winkel-Versatz statt Kreisen), Squircle (Lp-Norm-Morph zwischen Kreis und Quadrat über `squareness` 0..1); `rotation` dreht die Form. `run` *Continuous*: Ringe im Abstand `spacing`, die mit `speed` wandern (negativ nach innen); *One shot*: genau eine Form, deren Größe der Eingang `progress` (0..1, zum Beispiel vom Shot-Node) bestimmt, bei 0 und 1 ist nichts zu sehen, `reach` die Größe bei 1, `inward` lässt sie von außen zusammenfallen. `fill` *Ring* (Linie der Breite `thickness` × spacing), *Solid* (innen voll; fortlaufend Streifen mit Tastgrad `thickness`), *Gradient inward* (an der Kante hell, nach innen über `thickness` × spacing ausklingend), *Gradient outward*, *Hollow core* (wie Solid, aber mit hohlem Kern: `color` außen, `colorB` im Kern, `core` 0..1 legt die Kerngröße fest, 0 = ganz voll, 1 = nur noch ein dünner Rand); `softness` Kantenweichheit, `invert` kehrt die Füllung um (One shot + Solid: Blende, die sich schließt). `fade` verblasst nach außen. Mit `space` = Volume räumlich (Kugel-, Würfel-, Oktaederschalen, Vielecke als Prismen; Spiral nur 2D). Alte Projekte (Ring, fortlaufend) sehen unverändert aus; siehe `examples/effekte/formen.whfx` | 2D/3D |
| `wh.generator.sinelines` | Sine Lines: 1–8 Sinuswellen quer über die Leinwand, jede um `spread` Grad gegen die vorige phasenverschoben, jede Linie mit eigener fester Farbe (`color1`..`color8`); überlappende Linien addieren sich; `frequencyZ` macht aus jeder Linie eine gewellte Fläche im Würfel | 2D, 3D |
| `wh.generator.lightning` | Lightning: bis zu drei Blitze (`bolts`) hängen oben an der Leinwand und laufen nach unten. `rate` Schläge pro Sekunde, `duration` Sekunden sichtbar (höchstens ein ganzer Takt), `decay` Abklingen, `width`, `jag` Zackigkeit, `glow` Leuchthof, `branches` Helligkeit eines Seitenastes (0 = keiner), `reach` wie tief der Blitz reicht, `flash` hellt die ganze Fläche mit auf; Farbe `color`. Die Stelle jedes Schlags wird aus der Taktnummer gewürfelt, ein Nachschlag bei etwa 30 % der Sichtbarkeit. Der Rest ist durchsichtig, siehe `examples/effekte/gewitter.whfx` | 2D |
| `wh.generator.particles` | Particles: `count` (bis 48) Teilchen strömen aus (`ex`, `ey`), gestaffelt über `lifetime` Sekunden. `direction` in Grad (0 = rechts, 90 = oben), `spread` der Fächer in Umläufen (1 = rundum), `speed`, `gravity` (positiv = nach unten), `size`, `trail` Schweiflänge in Sekunden, `shrink` Schrumpfen über das Leben, Palette *Two colors* (zufällig zwischen `colorA` und `colorB`) oder *Rainbow* (Konfetti). Jedes Teilchen hat in jedem Durchlauf eine neue Richtung und ein neues Tempo (Hash), die Bahn ist eine Wurfparabel in geschlossener Form: kein Zustand, gleiches Bild bei jedem Abspielen. Durchsichtig außerhalb der Teilchen, siehe `examples/effekte/funken.whfx` | 2D |
| `wh.generator.maze` | Labyrinth: `runners` (bis 8) Läufer ziehen rechtwinklige Bahnen über ein Raster aus `cells` Zellen über die Breite (0, Standard: automatisch die Spaltenzahl der echten Auflösung, `@columns`, und Zeilen aus `@rows`, bei 32x16 also 32 x 16 Zellen; > 0: manueller Override; Höhe dann `cells / aspect`, `aspect` = Breite/Höhe der Leinwand, 2 bei 32x16; 0, Standard: automatisch, `@aspect`; > 0: manueller Override). `mode` *Random walk* (Standard) oder *Along walls*. `speed` in Zellen pro Sekunde, `trail` Schweiflänge in Zellen, `thickness` und `glow` (Leuchthof am Kopf) in Zellen, `head` Helligkeit des Kopfs, `turn` Abbiegewahrscheinlichkeit je Zelle, `straight` Mindestlänge einer Geraden (beide nur bei *Random walk*), `fade` Abklingkurve des Schweifs. Palette *Along trail* (Farbe A am Kopf, B am Ende), *Per runner* (jeder Läufer eine feste Mischung) oder *Rainbow*. `grid` zeichnet ein schwaches Hash-Labyrinth in den Hintergrund, `seed` ein anderes Muster. Bei *Random walk* zustandslos: Jeder Läufer folgt einem Weg aus Hash-Entscheidungen, alle 24 Schritte beginnt er an einer neuen Stelle (der alte Schweif klingt aus); am Rand biegt er ab. Bei *Along walls* läuft jeder Läufer stattdessen gleichmäßig auf einem festen, geschlossenen Rundweg am Rand des Rasters um (die Form ändert sich nie, nur die Position) - bleibt 2D, auch bei `space` = Volume (feste mittlere Ebene). `space` wie bei Expanding Shapes: im Würfel sechs Richtungen (nur *Random walk*). Durchsichtig außerhalb der Bahnen, siehe `examples/effekte/labyrinth.whfx` | 2D/3D |
| `wh.generator.spectrum` | Audio Bars: Equalizer aus `bars` Balken, die von unten (oder von der Mitte aus) so hoch wachsen wie das Audio-Spektrum am Eingang `spectrum` (Porttyp AudioSpectrum, von „Audio Spectrum“); `gap`, `softness`, Farbverlauf `color` → `colorTop`. Ohne Verbindung durchsichtig, siehe [Audio](audio.md) | 2D |
| `wh.generator.text` | Text / Laufschrift: der Text (UTF-8, `text`) in einer 5×7-Punktschrift mit ASCII und ä ö ü Ä Ö Ü ß; alles andere wird zum Fragezeichen. `mode` *Scroll* (Tempo `speed` in Schriftpunkten pro Sekunde, negativ nach rechts, `gap` Pause vor dem nächsten Durchlauf) oder *Static* mit `align` links, mittig, rechts. `height` ist die Höhe der acht Schriftzeilen als Anteil der Leinwand, `y` die Mitte, `spacing` der Abstand zwischen Buchstaben in Punkten, `aspect` das Seitenverhältnis der Leinwand (Breite / Höhe, 32×16 = 2), damit die Punkte quadratisch sind (0, Standard: automatisch aus der echten Leinwandgröße, `@aspect`; > 0: manueller Override). `color`, `background` (standardmäßig durchsichtig). Siehe unten | 2D |
| `wh.generator.svgshape` | SVG Shape: eine einfache Form aus einer SVG-Datei (Zahnrad, Logo, Symbol), ohne Datei ein eingebautes Zahnrad. Im Parameterfenster lädt „Datei laden …“ die Datei; ihr **Inhalt** wird ins Projekt übernommen (Parameter `svg`), das Projekt braucht danach keine Begleitdatei. Gelesen werden `path` (alle Befehle), `rect`, `circle`, `ellipse`, `polygon`, `polyline` und `g` mit `transform`; Verläufe, Filter, Text, Masken und Farben der Datei werden ignoriert. `mode` *Fill* (Fläche, Löcher bleiben Löcher) oder *Outline* (Kontur, Breite `width`). `source` *Color* (Farbe `color`) oder *Fill input*: dann kommt die Füllung vom Eingang `fill`, also von jedem Generator. `size` ist die längere Seite der Form als Anteil der Leinwandhöhe, Mitte `x`/`y`, `rotation` in Grad, `spin` dreht fortlaufend (Grad pro Sekunde), `softness` die Breite des weichen Rands (gegen Treppen und Flimmern auf kleinen Matrizen). `aspect` wie beim Text (0, Standard: automatisch). Sehr feine Formen werden auf 384 Strecken ausgedünnt. Außerhalb der Form durchsichtig | 2D |
| `wh.generator.mesh` | Mesh: ein 3D-Modell aus einer OBJ- oder STL-Datei (STL auch binär), ohne Datei ein eingebauter Würfel. „Datei laden …“ übernimmt das Modell als OBJ-Text ins Projekt (Parameter `model`, auch STL wird umgewandelt; OBJ-Gruppen bleiben erhalten). Beim Übersetzen wird daraus ein Distanzfeld mit `resolution` Zellen über die längste Seite (8..64, Standard 32) und im Speicherpuffer `wh_assets` an den Shader gegeben. **Auf einem LED-Würfel** (`@volume`) leuchtet bei `mode` *Surface* die Hülle (Dicke `thickness`), bei *Volume* der ganze Körper. **Auf einer flachen Matrix** zeigt der Node das Modell von vorn: ein Strahl je Pixel (Sphere Tracing), getroffene Pixel nach der Flächenrichtung schattiert (`shading`, 0 = flach), der Rand weich. `source` *Color* (`color`) oder *Fill input*: der Eingang `fill` wird an der 3D-Stelle abgefragt, ein 3D-Generator läuft also über das Modell. `size` ist die längste Seite als Anteil der Leinwandhöhe, Mitte `x`/`y`/`z`, Drehung `rotX`/`rotY`/`rotZ` in Grad, `spin` dreht fortlaufend um die y-Achse (Grad pro Sekunde), `softness` die Breite des weichen Rands, `aspect` wie beim Text. Offene Netze (Löcher in der Oberfläche) geben bei *Volume* Streifen. Noch nicht: verschiedene Füllungen je Gruppe, bewegte Teile | 2D, 3D |
| `wh.generator.scope` | Audio Scope: die 32 Punkte der Wellenform am Eingang `wave` (Porttyp AudioWave, von „Audio Signal“) als Linie über die Breite, `amplitude` halbe Höhe, `thickness`, `glow`, `fill` für die Fläche zur Mittellinie, `color`. Ohne Verbindung eine flache Linie in der Mitte, siehe [Audio](audio.md) | 2D |
| `wh.generator.pong` | Pong Display: zeichnet ein Pong-Spiel aus Werten (Zeichnung des Rechen-Nodes `wh.value.pong`): Ball (`ballX`, `ballY`, `ballRadius`, Farbe `ball`), zwei Schläger (`left`, `right` als Mitte in y, `paddleSize` Länge, `margin` Abstand zum Rand, `thickness`, Farben `paddleLeft`, `paddleRight`), gestrichelte Mittellinie (`net`, `dashes`) und die **Punktanzeige**: `dots` *Dots* zeigt je Spieler `maxScore` einzelne Punkte, davon `scoreLeft` / `scoreRight` hell, die übrigen mit `emptyLevel`; Lage frei über `leftX`, `leftY`, `leftAngle` (Richtung der Reihe in Grad, 0 = rechts, 90 = oben) und `rightX`, `rightY`, `rightAngle`, Größe `dotSize`, Abstand `dotSpacing`. In der Siegerpause blinken die Punkte des Gewinners (`winner`, `flash`). `aspect` (Breite / Höhe der Leinwand, 32×16 = 2; 0, Standard: automatisch aus der echten Leinwandgröße, `@aspect`; > 0: manueller Override) hält Ball und Punkte rund, Abstände sind Höheneinheiten; `soft` ist die Weichheit der Ränder (auf kleinen Matrizen etwa eine LED, dann gleitet der Ball zwischen den Pixeln). Der Rest ist durchsichtig, siehe `examples/spiele/pong.whfx` | 2D |
| `wh.transform.rotate` | Drehung in der xy-Ebene um die Mitte | 2D |
| `wh.transform.rotate3d` | Drehung um alle drei Achsen um die Mitte (0,5; 0,5; 0,5) | 3D |
| `wh.transform.symmetry` | Symmetrie: eine Hälfte des Eingangs wird an einer Linie gespiegelt. `axis` (X, Y, Z) und `half` (untere oder obere Hälfte als Vorlage) sind Auswahlfelder, `center` setzt die Linie. Einfacher zu bedienen als Mirror, der mehrere Achsen gleichzeitig kann | 2D, 3D |
| `wh.transform.region` | Bildet den Eingang auf ein Rechteck der Leinwand ab (`left`, `top` von oben, `width`, `height`), außerhalb durchsichtig; der Effekt füllt so nur einen Teil der Wand. `zStart` und `zSize` schneiden im Raum einen Quader aus (Standard: die ganze Tiefe) | 2D, 3D |
| `wh.transform.mirror`, `wh.transform.scale` | Spiegeln an einer Linie in x, y und/oder z (Lage `centerX/Y/Z`, mit `otherHalf` ist die obere Hälfte die Vorlage), Zoomen in x und y (`factorZ` zoomt die Tiefe getrennt) | 2D, 3D |
| `wh.transform.kaleidoscope` | Kaleidoskop: die Ebene wird um (`cx`, `cy`) in `segments` Keile geteilt, jeder zweite ist das Spiegelbild des Nachbarn. `angle` dreht den Ausschnitt, `zoom` vergrößert. `aspect` (Breite / Höhe der Leinwand, 32×16 = 2; 0, Standard: automatisch, `@aspect`; > 0: manueller Override) hält die Winkel gleich, siehe unten | 2D |
| `wh.transform.tunnel` | Tunnel: Winkel und Tiefe (1 / Abstand) werden zu den Koordinaten des Eingangs. `repeat` Wiederholungen um den Tunnel, `speed` Kacheln pro Sekunde in die Tiefe (negativ: heraus), `depth` Verkleinerung zur Mitte, `twist` dreht mit der Tiefe, `fade` blendet die Mitte aus (Alpha); `aspect` wie beim Kaleidoskop (0, Standard: automatisch) | 2D |
| `wh.transform.vortex` | Wirbel: dreht die Koordinate um (`cx`, `cy`) umso stärker, je näher sie der Mitte liegt: `turns` Umdrehungen im Mittelpunkt, keine bei `radius` und außerhalb; `aspect` wie beim Kaleidoskop (0, Standard: automatisch) | 2D |
| `wh.transform.slide` | Verschiebt das Bild um `x`, `y` (Anteile der Leinwand), mit `wrap` kommt es auf der anderen Seite wieder herein, sonst bleibt der Rest durchsichtig. Mit Time oder LFO an `x` entsteht ein Scroll oder ein Übergang („Move left/right“). `z` verschiebt in der Tiefe | 2D, 3D |
| `wh.transform.tile` | Kachelt das Bild `countX` × `countY` mal, optional jede zweite Kachel gespiegelt; `countZ` > 1 kachelt auch die Tiefe | 2D, 3D |
| `wh.transform.pixelate` | Mosaik: `cellsX` × `cellsY` Zellen, jede zeigt den Wert an ihrer Mitte; `cellsZ` ≥ 1 rastert auch die Tiefe (Würfel statt Quadrate) | 2D, 3D |
| `wh.generator.box` | Quader mit weichem Rand: Mitte `cx`/`cy`/`cz`, Kantenlängen `sizeX`/`sizeY`/`sizeZ`, Farbe innen und außen; `space` *Auto* (Standard) macht daraus auf einer flachen Matrix ein Rechteck (z wird ignoriert), bei räumlicher Anlage einen Quader | 2D, 3D |
| `wh.generator.helix` | Schraube: `strands` Linien winden sich um eine senkrechte Achse durch (`cx`, `cz`) mit `radius`, `pitch` Umdrehungen pro Höhe 1 und `speed` Umdrehungen pro Sekunde; durchsichtig außerhalb der Linien | 3D |
| `wh.generator.position` | Position Test: Rot = x, Grün = y, Blau = z. Zeigt am Würfel sofort, welche Seite wo liegt und ob Verkabelung und Startecke stimmen | 3D |
| `wh.transform.twist` | Twist: verdreht den Raum um eine Achse durch die Mitte (`axis` X, Y oder Z), je weiter eine Ebene von der Mitte entfernt ist, desto stärker (`angle` Grad pro Einheit); aus einer geraden Säule wird eine Spirale | 3D |
| `wh.blend.mix`, `wh.blend.add` | Überblenden, Addieren | beliebig |
| `wh.blend.blend` | B über A mit Modus (Auswahlfeld): Add, Multiply, Screen, Subtract, Difference, Lighten, Darken, Over; `amount` überblendet zwischen A und dem Ergebnis | beliebig |
| `wh.blend.crossfade` | Überblenden mit `amount` (Position): *Linear* blendet A aus, während B einblendet; *Progressive* lässt beide in der Mitte voll leuchten; *Overlay B over A* / *Overlay A over B* lassen das untere Bild ganz stehen und legen das obere mit seinem Alpha mal `amount` darüber (Flash als Overlay im Live-Modus) | beliebig |
| `wh.blend.mask` | Die Helligkeit der Maske bestimmt, wie viel vom Inhalt zu sehen ist: *Shape* als harte Form (Schwelle, Weichheit), *Intensity* behält Verläufe und weiche Ränder; `invert` kehrt um. So wird eine Form mit dem Inhalt eines anderen Effekts gefüllt | beliebig |
| `wh.blend.key` | Schwarz wird durchsichtig (Alpha folgt der Helligkeit, Schwelle und Weichheit einstellbar); danach mit Blend (Over) oder Add über etwas legen | beliebig |
| `wh.modifier.coloradjust` | Farbton (in Umläufen), Sättigung, Helligkeit, Gamma, Invertieren | beliebig |
| `wh.modifier.colormap` | Color Map: ersetzt die Helligkeit (Luma) des Eingangs durch einen Verlauf aus `count` (1–4) Farben `color1`–`color4`, wie Wärmebild-Paletten (`count` 1 färbt alles in `color1`; `count` folgt dem höchsten angeschlossenen Farb-Eingang, siehe [Studio](studio.md)). `shift` verschiebt die Helligkeit (mit Time oder LFO rotiert die Palette), `wrap` macht den Verlauf zum Ring; die Durchsichtigkeit bleibt die des Eingangs | beliebig |
| `wh.modifier.strobegate` | Strobe Gate: wie Strobe, aber nur solange `gate` (Zahl 0 bis 1, meist per Kabel von einem Puls oder Fader) den Schwellwert `threshold` erreicht; darunter geht das Bild unverändert durch | beliebig |
| `wh.modifier.strobe` | Blitzen: `rate` Hz, `duty` Anteil der Periode an, `fade` Ausklingen; in der Dunkelphase gehen die LEDs aus | beliebig |
| `wh.modifier.outline` | Zeichnet in `width` Abstand um helle Stellen einen Rand in der Randfarbe (z. B. Text mit Umriss über Plasma) | 2D |
| `wh.output.canvas` | **Ausgang:** bespielt die ganze Leinwand oder nur ein Rechteck (`left`, `top` von oben, `width`, `height`); *Scale into area* schiebt das Bild ins Rechteck, *Window* lässt es an seinem Platz und schneidet nur aus; `brightness` ist die Gesamthelligkeit (Master); `active` (Haken, modulierbar, auch per Schalter im Node-Kopf) schaltet den Ausgang ein und aus: Aus steuert er nichts bei, `behind` läuft unverändert durch. Außerhalb zeigt der Ausgang den optionalen Eingang `behind` (ohne Verbindung sind die LEDs dort aus). **Mehrere Ausgänge mit getrennten Rechtecken:** jeder bekommt seinen eigenen Effekt an `source`, und `behind` führt den davor an; so legen sie sich nebeneinander, statt sich zu löschen. Ein neu angelegter Ausgangs-Node wird automatisch zum Ausgang des Projekts und hängt sich über den bisherigen (dessen Ausgang kommt an `behind` und zunächst auch an `source`, damit der Graph gültig bleibt; dort schließt man den eigenen Effekt an) | beliebig |

### Rezepte

- **Form mit anderem Effekt füllen:** Form-Generator (z. B. Ripples, Scan Line) in `mask` an *Mask*, Plasma
  an *Content*.
- **Text oder Form mit Rand über Plasma:** Form → Outline → Blend (Mode *Over*, B) über Plasma (A).
- **Zwei Effekte im Wechsel:** Time/LFO (Sägezahn oder Dreieck) an `amount` von Crossfade.
- **Bewegungsübergang:** Slide an A (`x` = −t), Slide an B (`x` = 1 − t), beide in Add; t von einem LFO.
- **Jeder Effekt auf seinem Bereich:** jeweils ein Ausgangs-/Region-Node pro Effekt (Rechteck in der Vorschau
  ziehen), dann mit Add oder Blend zusammensetzen, am Ende ein Ausgang.
- **Sternenhimmel über Farbverlauf:** Starfield (durchsichtig) mit Blend (Mode *Over*, B) über einen dunklen Linear
  Gradient; `drift` lässt ihn fliegen.
- **Lava-Lampe:** Metaballs, danach Color Adjust (Farbton mit einem langsamen LFO) für wechselnde Farben.
- **Ringe mit Inhalt:** Expanding Shapes als `mask` einer Mask, Plasma als Content.
- **Master:** Ausgang `brightness` für die Gesamthelligkeit, Color Adjust `gamma`, Strobe für den Master-Blitz.

- **Würfel prüfen:** Position Test an den Ausgang: Rot wächst nach rechts, Grün nach oben, Blau nach hinten vorn.
  Stimmt eine Richtung nicht, im Stage Config die Startecke oder Zählrichtung des Gitters ändern.
- **Scheibe durch den Würfel:** Scan Line mit `elevation` 90, `position` mit einem Dreieck-LFO.
- **Feuerwerk im Raum:** Expanding Shapes oder Ripples mit `space` *Volume*, danach Color Adjust.
- **Spirale aus Säulen:** Ein senkrechter Effekt (z. B. Digital Rain) durch Twist, `angle` mit einem LFO.

### 2D und 3D

Die Spalte „Raum“ nennt, was ein Node im Raum tut. Nodes mit **2D** lassen `p.z` unverändert und
laufen in einem Cube, wirken dort aber in jeder z-Ebene gleich. Bei den Nodes, die „2D, 3D“ nennen,
sind die z-Regler ergänzt worden (`elevation`, `depth`, `space`, `factorZ` ...): Ihre Standardwerte sind
so gewählt, dass das Bild auf einer 2D-Leinwand und in alten Projekten **unverändert** bleibt. Wer den Raum
nutzen will, stellt den Regler um. Kaleidoscope, Tunnel und Vortex rechnen um die z-Achse und ziehen ihr
Muster damit als Säule durch den Würfel; Outline und Text bleiben zweidimensional.

## Ein Node besteht aus zwei Teilen

1. **`NodeDescriptor`**: Typ-ID, Ports, Parameter, Domäne. Das sieht auch die GUI.
2. **`NodeSnippet`**: der WGSL-Code. Er liegt getrennt, in einer `SnippetLibrary`,
   unter derselben Typ-ID. Beides zusammen heißt `NodeDefinition`;
   `registerDefinitions` trägt beide ein.

### Regeln für den Descriptor

- Typ-ID nach dem Schema `wh.<kategorie>.<name>`; Plugins nehmen ihren eigenen Präfix.
- Port- und Parameterschlüssel sind gültige Bezeichner (`[A-Za-z_][A-Za-z0-9_]*`),
  weil sie im Shader als Namen auftauchen. Die Registry lehnt andere ab.
- Ein Field-Node hat **genau einen** Field-Ausgang (Schlüssel frei wählbar, üblich `out`).
- Domäne `Field`. Raster- und CPU-Nodes kompiliert dieser Compiler nicht (siehe unten).
- Zahlen mit `minValue`/`maxValue` werden beim Setzen begrenzt, NaN und Unendlich abgelehnt.
- Ein Eingang mit dem Schlüssel eines Parameters moduliert diesen Parameter. Der Portyp muss
  zum Parametertyp passen, die Registry prüft das. `graph::addModulationPorts` ergänzt solche
  Eingänge. Siehe `value-graph.md`.

### Regeln für das Snippet

`body` ist der Rumpf von `fn wh_f<N>(p: vec3<f32>) -> vec4<f32>` und endet mit `return`. `N` ist die Stelle
der Node in der Ausgabe des Shaders (1, 2, 3 …), nicht ihre Node-Nummer; ebenso heißen die Parameter `wh_params.n<N>_<schlüssel>`.
So ergibt dieselbe Struktur immer denselben Text, auch wenn ihre Nodes andere Nummern haben (der Live-Betrieb setzt
Looks bei jedem Vorladen neu ein), und der Pipeline-Zwischenspeicher trifft. Snippets nennen diese Namen nie selbst,
sie benutzen die Platzhalter.
Es gibt elf Platzhalter:

| Platzhalter | Wird ersetzt durch |
|---|---|
| `@in(port, koordinate)` | Aufruf der Funktion, die am Field-Eingang `port` hängt, an der Koordinate |
| `@param(schluessel)` | Zugriff auf den Parameter im Uniform-Puffer |
| `@spectrum(port, band)` | ein Wert (0–31, `u32`-Ausdruck) am Eingang `port` vom Typ AudioSpectrum (Band, 0..1) oder AudioWave (Punkt der Wellenform, −1..1), als `f32` |
| `@text(schluessel)` | ein Textparameter als `array<u32, N>(...)` aus Unicode-Codepunkten (höchstens 256, N mindestens 1) |
| `@textlen(schluessel)` | die Zeichenzahl des Textparameters als `u32`-Literal (`5u`, bei leerem Text `0u`) |
| `@time` | `wh_frame.time` |
| `@volume` | `(wh_frame.volume != 0u)` |
| `@aspect` | `wh_frame.aspect` (echtes Breite/Höhe-Verhältnis der Leinwand) |
| `@aspectZ` | `wh_frame.aspectZ` (echtes Breite/Tiefe-Verhältnis, nur im Würfel relevant) |
| `@columns` | `wh_frame.columns` (echte Spaltenzahl/LEDs über die Breite, 0 = unbekannt) |
| `@rows` | `wh_frame.rows` (echte Zeilenzahl/LEDs über die Höhe, 0 = unbekannt) |

- Platzhalter dürfen verschachtelt werden: `@in(a, p + vec3<f32>(@param(shift), 0.0, 0.0))`.
- Ein **nicht verbundener optionaler** Eingang liefert `vec4<f32>(0.0, 0.0, 0.0, 0.0)`.
  Ein nicht verbundener **Pflicht**-Eingang ist ein Kompilierfehler.
- **Blend, Mix, Crossfade, Add und Mask** (Issue #25) haben mehrere Eingänge und gelten im Standard als nachsichtig: Ein
  unverbundener Eingang liefert ebenfalls durchsichtiges Schwarz (bei Blend/Over bleibt dann A sichtbar). Mit
  `settings ... strict-inputs on` (Studio: Bearbeiten → Strenge Eingänge) sind sie wieder Pflicht-Eingänge. Nodes mit nur einem
  Eingang (Modifier, Transform, Key, Ausgang) bleiben immer streng, damit ein vergessenes Kabel auffällt.
- Hängt an einem Field-Eingang ein `Scalar` oder eine `Color`, liefert `@in(...)` dessen
  Wert als konstantes Feld, an jeder Koordinate. Die Koordinate im Platzhalter wird dann
  ignoriert.
- Der Name `p` ist belegt. Lokale Variablen heißen anders.
- `@param` funktioniert nur für Parameter mit GPU-Entsprechung (Bool, Zahl, Vec2, Vec3,
  Farbe). Texte gehen über `@text` und `@textlen`: Der Compiler schreibt sie als Zahlenfeld in den Shader,
  sie belegen also keinen Slot im Parameterpuffer, und ein neuer Text ändert die Struktur (die Pipeline
  wird neu gebaut, anders als bei Zahlen und Farben).

**Koordinaten-Nodes** (Rotate, Mirror, Scale, ...) ändern `p` und rufen ihren Eingang an
der neuen Koordinate auf. Das ist der ganze Trick: Sie wirken auf alles dahinter.

`prelude` enthält optionale Hilfsfunktionen (zum Beispiel eine Hashfunktion). Gleiche
Preludes mehrerer Nodes erscheinen einmal im Shader. Sie werden nicht expandiert, dort
sind auch WGSL-Attribute mit `@` erlaubt. Funktionsnamen im Prelude tragen den Präfix
des Nodes (`wh_`, ...), damit sie nicht kollidieren.

## Was der Compiler liefert

`compileField(graph, snippets, ziel)` gibt ein `CompiledField` zurück:

- `wgsl`: Bibliothek mit Bindings, Structs, Preludes, einer Funktion je Node und `wh_field`.
- `layout`: Lage jedes Parameters im Uniform-Puffer. `packParameters(graph, layout)`
  füllt die Bytes aus den aktuellen Werten.
- `structureHash`: FNV-1a des WGSL-Texts.
- `nodes`: beteiligte Nodes, Eingänge zuerst.

### Bindings

Die Feldbibliothek belegt **Bind-Group 0**:

| Binding | Inhalt |
|---|---|
| 0 | `FrameUniforms` (`time`, `delta`, `frame`, 16 Bytes) |
| 1 | Parameterpuffer gemäß `layout` (`sizeBytes`, Vielfaches von 16) |

Konsumenten (Mapping-Pass, Canvas-Pass) verwenden Bind-Group 1 und höher, hängen ihren
Compute-Einstieg an die Bibliothek und rufen `wh_field(p)` auf. Der Canvas-Pass
(`wh_executor`, siehe `canvas-stage.md`) legt seine Zieltextur auf `@group(1) @binding(0)`.

### Beispiel

`docs/examples/plasma_rotate_mirror_noise_mix.wgsl` ist die echte Compiler-Ausgabe für
`Plasma -> Rotate -> Mirror`, gemischt mit `Noise`. Sie enthält zusätzlich einen
angehängten Compute-Einstieg, wie ihn später der Mapping-Pass erzeugt (Bind-Group 1:
Positionen rein, Farben raus). Man sieht daran: ein Prelude, eine Funktion je Node in
Abhängigkeitsreihenfolge, `wh_field` am Ende.

### Parameter ändern, ohne neu zu kompilieren

Parameterwerte stehen nicht im Shadertext, sondern im Uniform-Puffer. Eine Änderung
bedeutet nur: Puffer neu packen und hochladen. Ändert sich der `structureHash` nicht,
bleibt auch die Pipeline gültig. Nur Struktur-Änderungen (Node einfügen, Verbindung ändern)
erzeugen neuen Text und damit eine neue Pipeline.

## Polarkoordinaten und das Seitenverhältnis

Kaleidoskop, Tunnel und Wirbel rechnen um einen Mittelpunkt in Winkel und Abstand. Der Shader kennt die
Leinwandgröße nicht: Auf einer 32×16-Wand wären die Koordinaten 0..1 in x und y gleich lang, die Pixel aber
nicht quadratisch, und Kreise würden zu Ellipsen. `aspect` (Breite / Höhe der Leinwand, Standard 1) streckt x
vor der Umrechnung und staucht zurück, bevor der Eingang abgetastet wird. Für eine Wand mit 32×16 LEDs stellt man 2 ein.

## Text und Laufschrift

Der Text-Node zeichnet Buchstaben im Shader aus einer eingebauten Punktschrift (`builtin_text_font.hpp`,
je Zeichen 5 Spalten à 8 Bit, zwei `u32`), ohne Textur und ohne Schriftdatei. Eine Zelle ist 8 Punkte hoch
(7 Zeilen plus eine freie für Umlautpunkte und Unterlängen) und `5 + spacing` Punkte breit. Passt `height` zur
Wand (bei 16 Zeilen: 0,5), ist ein Schriftpunkt genau eine LED und die Schrift scharf; die Lage wird auf ganze
Schriftpunkte gerundet, sodass die Laufschrift nicht flimmert.

Der Shader kennt die Größe der Leinwand nicht; `aspect` (Breite / Höhe der Leinwand) macht die Punkte
quadratisch. Ein Durchlauf der Laufschrift ist Textbreite + Leinwandbreite + `gap` lang: Der Text läuft
vollständig hinaus, bevor er von der anderen Seite wieder hereinkommt. Beispiel: `examples/effekte/laufschrift.whfx`.
Im Projekt steht der Text in Anführungszeichen (`set text "Hallo Köln"`).

Grenzen: höchstens 256 Zeichen; keine Proportionalschrift, keine Schriftarten, keine Zeilenumbrüche; Zeichen
außerhalb von ASCII und den sieben deutschen Sonderzeichen erscheinen als `?`.

## Grenzen (Stand Schritt 4b, Teil A)

Der Compiler meldet diese Fälle ausdrücklich als `Unsupported`, statt sie zu ignorieren:

- Nodes der Raster-Domäne (Blur, Feedback, Video, Script). CPU-Nodes übersetzt er
  nicht; ihre Werte liefert `wh_values` (siehe `value-graph.md`).
- Verbundene Nicht-Field-Eingänge, die keinen gleichnamigen Parameter haben. Ein Skalar
  braucht ein Ziel, das er modulieren kann.
- Bilder als Field-Eingang.
- Nodes mit mehr als einem Field-Ausgang.

Ein Node, den zwei Verbraucher nutzen, wird zweimal ausgewertet. Teure Nodes gehören
deshalb in die Raster-Domäne, wo ihr Ergebnis zwischengespeichert werden kann.

Die erzeugten Shader sind bisher nur syntaktisch geprüft, nicht von einem WGSL-Compiler
(Tint, naga) übersetzt. Das passiert mit dem GPU-Backend.
