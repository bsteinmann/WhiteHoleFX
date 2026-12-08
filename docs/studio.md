# Oberfläche (whitehole_studio)

Qt-6-Fenster mit Live-Vorschau. Gebaut wird es nur auf Wunsch, weil Qt vorhanden sein muss:

```bash
# Debian/Ubuntu: sudo apt install qt6-base-dev libgl1-mesa-dev
cmake -S . -B build -DWHITEHOLEFX_BUILD_STUDIO=ON -DWHITEHOLEFX_WEBGPU=ON -DWGPU_NATIVE_ROOT=/pfad/zu/wgpu
cmake --build build --target whitehole_studio
./build/apps/whitehole_studio/whitehole_studio examples/einstieg/wand.whfx
```

Ohne `WHITEHOLEFX_WEBGPU` zeigt das Fenster nur das Layout, rendern geht dann nicht.

## Bedienung

| Aktion | Taste |
|---|---|
| Neues Projekt (Vorlage: 16×8-Matrix mit Farbverlauf, Ausgabe auf den eigenen Rechner) | Strg+N |
| „Matrix +“ oder „Strip +“ ohne geladenes Projekt | legt ein neues Projekt an, dessen erstes Fixture das gewünschte ist |
| Projekt öffnen (auch per Drag & Drop einer `.whfx`-Datei) | Strg+O |
| Speichern (ohne Dateinamen: fragt nach dem Namen) | Strg+S |
| Neu laden (Datei hat sich geändert; läuft es, startet es danach wieder) | F5 |
| Start / Stopp | Leertaste |
| Ausgabe senden | Menü Wiedergabe |

**Sicherheit:** Die Netzwerkausgabe ist nach jedem Start **aus**. Das Projekt läuft und zeigt sich
in der Vorschau, aber kein Paket verlässt den Rechner, bis „Ausgabe senden“ eingeschaltet ist. Die
Statuszeile zeigt rechts, ob die Ausgabe an oder aus ist und wie viele Pakete unterdrückt wurden.

Die Vorschau zeigt vor dem Start das Layout (Farbton je Fixture, heller entlang des Kabels), danach
die Farben des laufenden Effekts. Fehler beim Laden erscheinen als Dialog mit der Zeilennummer aus
der Datei.

## Aufbau

Fenster und Menüs liegen in `apps/whitehole_studio` und enthalten keine Logik. Laden, Starten,
Frames und Vorschaubild erledigt `runtime::Player` (Modul `wh_runtime`, ohne Qt, ohne Bildschirm
testbar). `runtime::GatedPacketSink` ist der Schalter für die Netzwerkausgabe.

## Prüfung ohne Bildschirm

```
QT_QPA_PLATFORM=offscreen whitehole_studio wand.whfx --run --software --frames 40 --grab fenster.png
```

öffnet das Fenster unsichtbar, lässt 40 Frames laufen, speichert ein Bild des Fensters und beendet
sich. Die CI macht das und legt die Bilder als Artefakt „fenster“ ab.

## Parameterregler

Das Dock „Parameter“ (Menü Ansicht) zeigt die Parameter der Nodes. Oben stellst du die **Ansicht** ein:

- **Gewählter Node** (Standard): nur der Node, den du im Node-Editor gewählt hast, und die **angehefteten** Nodes.
- **Alle Nodes**: jeder Node als Gruppe; aufgeklappt sind nur der gewählte und die angehefteten, die anderen klappst du mit dem Pfeil in der Gruppe auf.
- **Anheften** (Knopf in jeder Gruppe) hält einen Node im Fenster, auch wenn du im Editor weiterklickst. Praktisch für Live-Regler wie Helligkeit oder Tempo.
- Das **Suchfeld** filtert über alle Nodes nach Node- und Parameternamen.

Die Ansicht merkt sich das Programm. Pro Node gibt es:

- Zahlen mit Wertebereich: Regler plus Zahlenfeld, ohne Bereich nur Zahlenfeld. Die Pfeile des
  Zahlenfelds gehen in sinnvollen Schritten (ein Hundertstel der Spanne gerundet auf 1, 2 oder 5;
  ohne Bereich 1, bei Winkeln in Grad 5); gedrückt halten wird schneller
- Bei „Time“ und „LFO“ stellen die Parameter „… slider min“ und „… slider max“ den Bereich des
  Reglers ein (Geschwindigkeit −4 bis 4, Frequenz 0 bis 5 Hz sind die Voreinstellungen). Das ist
  nur eine Bedienhilfe: im Zahlenfeld lassen sich auch Werte außerhalb eintippen. Allgemein gilt:
  Hat ein Node die Zahlen `<name>`, `<name>Min` und `<name>Max`, benutzt der Regler von `<name>` die
  beiden anderen als Bereich
- Ganzzahlen, Ja/Nein, Vektoren (2D/3D), Text
- Farben: Farbfeld (mit Schachbrett dahinter, damit man Durchsichtiges sieht), öffnet den Farbdialog
  (mit Alpha-Regler; gespeichert wird der Wert so, wie man ihn auf dem Bildschirm sieht, siehe „Helligkeit“). Das Kästchen „Transparent“ setzt
  Alpha auf 0, die Farbe bleibt gemerkt; abhaken stellt Alpha 1 her (siehe „Transparenz“)
- ↺ setzt auf den Standardwert zurück
- Parameter, die von einem anderen Node gesteuert werden (z. B. ein LFO), sind ausgegraut. Bei Zahlen steht darunter die
  **Skalierung am Kabel**: `× Faktor` und `+ Offset` rechnen den ankommenden Wert um (Wert × Faktor + Offset, danach auf den
  Bereich des Parameters begrenzt). Der Knopf „An Bereich anpassen“ spannt einen Wert von 0 bis 1 über den ganzen Bereich des
  Parameters (bei Winkeln ohne festen Bereich: 0 bis 360); ↺ stellt × 1, + 0 wieder her. So lässt sich zum Beispiel ein Kick-Puls
  von 0 bis 1 auf den Winkel eines Kaleidoskops legen

Änderungen wirken im nächsten Frame. Werte werden auf den erlaubten Bereich begrenzt.
„Speichern“ (Strg+S) und „Speichern unter“ (Strg+Umschalt+S) schreiben die Projektdatei neu. Achtung: Der Writer erzeugt die
Datei kanonisch, Kommentare und Formatierung einer von Hand geschriebenen Datei gehen dabei
verloren. Ein Beispiel zum Ausprobieren: `examples/einstieg/regler.whfx`.

Die CI verstellt mit `--exercise` jeden Regler einmal und prüft, dass der Player keinen Fehler meldet.

### Helligkeit und Verläufe

Effekt-Werte sind so gemeint, wie man sie sieht: 0,5 ist ein mittleres Grau, ein Verlauf von 0 bis 1
sieht gleichmäßig aus. Die Ausgabe potenziert die Werte mit dem Gamma des Patches (Standard 2,2),
weil eine LED linear strahlt (siehe `docs/output.md`); die Vorschau macht dasselbe nach und
zeigt das Licht als sRGB-Bild. Früher behandelte die Vorschau die Werte als Licht und zeigte
Verläufe viel zu hell und „nicht linear“.

### Transparenz

Jede Farbe hat einen Alpha-Wert (0 = durchsichtig, 1 = deckend). Verläufe, Kugel, Welle sowie die
Nodes Mix und Add rechnen damit „vormultipliziert“: Ein Verlauf von Transparent nach Weiß blendet
also Weiß ein, er wird nicht grau. Beim Senden und in der Vorschau gilt: Die Farbe wird mit Alpha
multipliziert, **transparent heißt LED aus**. Ein Hintergrund, über dem etwas liegt, scheint durch
Transparent hindurch, sobald die Ebene darunter mit Mix oder Add dazugerechnet wird.

### Legende der Ports

**Hilfe → Legende der Ports …** öffnet ein schwebendes, verschiebbares Fenster. Es zeigt die zwölf Porttypen mit Farbe und Form (Kreis, Raute, Quadrat, Dreieck) und was sie bedeuten, dazu: Ausgang gefüllt, Eingang als Ring, orange Umrandung = Ausgang des Projekts, abgeblendet mit gestrichelter Durchleitung = überbrückt. Das Fenster bleibt offen, während du im Node-Editor arbeitest.

### Node anklicken

Klickt man im Node-Editor einen Node an, springt das Dock „Parameter“ nach vorn, scrollt zu seinen
Parametern und umrandet sie orange. Auch nach Änderungen im Graphen (Kabel, neue Nodes) bleibt die
Auswahl erhalten. Ein Node ohne Parameter (z. B. Rotate ohne Regler) meldet das in der Statuszeile.

## Node-Editor

Das Dock „Nodes“ (unten, Menü Ansicht) zeigt den Effektgraphen. Eingänge stehen links, Ausgänge
rechts; die Farbe und Form eines Ports zeigen den Typ (Blau Field, Grün Zahl, Pink Farbe, Raute für Ganzzahl/Schalter/Trigger, Dreieck für Audio, …); Ausgänge sind gefüllt, Eingänge nur ein Ring. Parameter
stehen nicht im Node, sondern im Dock „Parameter“; beide benutzen dieselbe Nummerierung
(„Linear Gradient 2“).

| Aktion | Bedienung |
|---|---|
| Node hinzufügen | aus der **Palette** links im Dock ziehen oder doppelklicken (siehe unten); Rechtsklick auf freie Fläche, Menü nach Kategorien; schneller: Strg+Leertaste, tippen („rain“, „mix“, „blend add“), Pfeiltasten, Enter. Der Node entsteht an der Maus |
| Node verschieben | ziehen; die Lage wird in der Projektdatei gespeichert (`at`) |
| Node umbenennen | Rechtsklick → „Node umbenennen …“: eigener Name zusätzlich zum Automatiknamen des Node-Typs, nicht statt ihm (vom Nutzer gewünscht, um bei vielen Nodes desselben Typs - etwa 32 DMX-Nodes - den Überblick zu behalten, ohne den Typ aus den Augen zu verlieren). Format „Automatikname (Beschriftung)“, z. B. „DMX Channel 2 (Eingangstür)“ - der Automatikname ist derselbe wie ohne eigenen Namen (Anzeigename des Typs, durchnummeriert bei mehreren Nodes desselben Typs). Erscheint im Node-Editor, im Parameter-Dock und überall sonst, wo der Node namentlich auftaucht (etwa das Menü „Node“ im DMX-Monitor). Leerer Name löscht den eigenen Namen wieder, dann bleibt nur der Automatikname. Gespeichert als `label` im Projektformat |
| verbinden | von einem Port zu einem passenden anderen ziehen (in beide Richtungen); ein belegter Eingang wird ersetzt. Beim Ziehen werden alle Ports, die das Kabel nicht annehmen würden, abgedunkelt; Ports, die nur nach Umwandlung passen (etwa ein Boolean-Ausgang an einem Zahlenfeld, ein Trigger an einem Schalter), sind etwas dezenter als exakt passende; der Port unter der Maus bekommt einen weißen Ring, wenn er das Kabel annimmt. Die Palette hebt weiterhin die Node-Typen mit passendem Port hervor. Die Passung kommt aus derselben Regel (`isConnectable`), die beim Loslassen gilt |
| löschen | anklicken (Strg oder Rahmen für mehrere), Entf; oder Rechtsklick; oder den Node auf die Palette ziehen und loslassen (sie färbt sich rot). Steckt der Node in einer Kette (A → X → B), werden A und B danach direkt verbunden |
| kopieren, einfügen, duplizieren | Strg+C, Strg+V (an der Mausposition), Strg+D; auch im Rechtsklick-Menü. Kabel zwischen den ausgewählten Nodes kommen mit, Kabel nach draußen nicht. Die Kopie ist danach ausgewählt, ein Schritt Rückgängig nimmt sie komplett zurück |
| Passenden Node anschließen | Rechtsklick auf einen **Ein- oder Ausgang**: „Eingang/Ausgang verbinden mit neuem Node“ zeigt nur Nodes (nach Kategorien), die einen passenden Port haben. Der gewählte Node entsteht neben dem angeklickten (bei einem Ausgang rechts, bei einem Eingang links) und ist sofort verbunden. Ein bereits belegter Eingang bietet nichts an. Ein Schritt Rückgängig nimmt Node und Kabel zurück, wenn du zweimal drückst (erst das Kabel, dann den Node) |
| Ausgang wählen | Rechtsklick auf einen Field-Ausgang, „Als Ausgang setzen“; der Node ist dann orange umrandet |
| Ausgangs-Node | Node „Output“ (Kategorie Output) einfügen: er wird automatisch zum Ausgang und hängt sich hinter den bisherigen. Mit Rechteck bespielt er nur einen Teil der Leinwand |
| Mehrere Outputs mit Ziel | Rechtsklick auf einen Output-Node (oder seinen Ausgang), „Ziel zuweisen“: Fixtures, Gruppen und Regionen anhaken. Das Rechteck des Outputs ist dann das kleinste, das alle gewählten LEDs umschließt, und folgt dem Layout. Jeder Output hat seine eigene Kette am Eingang `source`; alle laufen parallel, LEDs ohne Output bleiben dunkel. Siehe „Mehrere Outputs“ |
| gruppen-regler | Kachel wählen: das Parameterfenster zeigt die Regler der nach außen geführten Eingänge, die du in „Gruppe bearbeiten …“ in der Spalte „In der Parameterliste“ anhakst (Beschriftung änderbar; ohne Auswahl alle herausgeführten Eingänge), und stellt damit die Parameter der Nodes in der Gruppe ein. Aufgeklappte Gruppen zeigen ihre Nodes einzeln |
| bibliothek | Die Palette zeigt über den Kategorien **Gruppen** und **Presets**: Doppelklick oder auf die Fläche ziehen fügt ein, Rechtsklick löscht. Beim Gruppieren speichert das Häkchen „In der Bibliothek speichern“ die Gruppe als Datei (`groups` im Datenordner, Preset-Format mit `nodegroup`-Block). Rechtsklick auf einen Port in einer Gruppe: „Nach außen führen“ / „Auf der Kachel ausblenden“ |
| gruppieren | Mehrere Nodes auswählen, **Strg+G** oder Rechtsklick → „Gruppieren …“. Im Dialog Name, Farbe und per Haken die Ein-/Ausgänge, die die Kachel zeigen soll (Beschriftung änderbar); die Spalte „In der Parameterliste“ wählt, welche Eingänge als Regler im Parameterfenster stehen. Zugeklappt ersetzt eine Kachel mit doppeltem Rand die Nodes; Doppelklick oder „Gruppe aufklappen“ zeigt sie einzeln in einem Rahmen. Rechtsklick: zuklappen, bearbeiten …, auflösen. Entf auf der Kachel löscht die Gruppe samt Nodes. Nur die Darstellung ändert sich, der Effekt bleibt gleich |
| überbrücken | Schalter (Kreis mit Strich) rechts im Kopf eines Field-Nodes, Taste B oder Rechtsklick → „Überbrücken“. Das Symbol ist eine Umleitung um ein Kästchen. Der Node bleibt im Graphen, reicht aber seinen ersten Field-Eingang unverändert durch (Generatoren: transparent); er erscheint abgeblendet mit gestrichelter Durchleitung. Mit mehreren ausgewählten Nodes schaltet B alle zugleich, ein Schritt Rückgängig |
| Kabel ziehen | Beim Ziehen bleiben nur Ports hell, die das Kabel annehmen würden; Nodes, zu denen es einen Zyklus (Kabel zurück in die eigene Kette) schließen würde, sind abgedunkelt |
| Count automatisch | Bei Color Ramp, Color Map und DMX Out passt sich `count` an, wenn man Eingänge (`color1`…, `ch1`…) verbindet oder trennt: es entspricht dem höchsten angeschlossenen Eingang, mindestens 1. Ohne Kabel bleibt der von Hand gesetzte Wert |
| Ansicht | Mausrad zoomt, mittlere Taste verschiebt, Taste F zeigt alles |

Änderungen wirken sofort, auch während das Projekt läuft. Ist der Graph zwischendurch unvollständig
oder ungültig (Typen passen nicht, Zyklus), meldet die Statuszeile den Grund und der letzte gute
Effekt läuft weiter. Löschst du den Node, an dem der Ausgang hängt, rückt der Ausgang auf den Node
davor (die Statuszeile sagt es). Gibt es keinen, bleibt das Projekt ohne Ausgang und „Start“ meldet
das, bis du per Rechtsklick einen neuen setzt. Ein Wechsel des Ausgangs baut die Ausgabe einmal neu
auf (kurze Unterbrechung).

Ungespeicherte Änderungen zeigt ein Stern im Fenstertitel; beim Neu, Öffnen, Neuladen und Beenden wird
nachgefragt. Dateien ohne Positionen (von Hand geschrieben) ordnet der Editor selbst in Spalten
an. Die Anordnung ist erst gespeichert, wenn du „Speichern unter“ wählst.

### Pegel im Editor (Balken und leuchtende Kabel)

Solange die Wiedergabe läuft, zeigt der Editor, was an den Ausgängen der Rechen-Nodes (LFO, Audio-Pegel,
Audio-Band, Beat, Mathe, Map, Smooth …) anliegt – das macht das Einstellen leichter, weil man die Wirkung
eines Reglers oder des Mikrofons sofort sieht:

- **Zahl, Schalter, Trigger:** schmaler Balken unter dem Namen des Ausgangs. Werte von 0 bis 1 zeigen direkt
  ihren Wert; größere oder negative Werte weiten den Bereich auf, der danach langsam wieder auf 0 bis 1 zurückfällt.
- **Genauer Wert als Zahl:** vor dem Namen des Ausgangs steht, auf kleinem dunklem Grund, der Wert selbst, nicht nur der Balken, zum Beispiel der
  Zähler „Count“ (1, 2, 3 …) oder ein LFO (0.42). Ganze Zahlen stehen ohne Komma, Schalter als 0 oder 1, Kommazahlen mit
  zwei Stellen (ab 100 eine, ab 1000 keine) und erneuern sich etwa achtmal je Sekunde, damit sie lesbar bleiben. Trigger,
  Farben, Spektren und Wellen haben keine Zahl (ein Trigger dauert nur einen Frame; sein Balken bleibt kurz stehen).
- **Eingänge:** was durch ein Kabel in einen Node hineingeht, steht am Eingang, mit Balken und Zahl wie am Ausgang am
  anderen Ende des Kabels. Das ist der Wert vor einer eventuellen Umwandlung (ein Schalter an einem Zahlenfeld zeigt 0 oder 1).
  Eingänge ohne Kabel (nur ein eingestellter Parameter) und Bild-Eingänge zeigen nichts. Ist der Name eines Ports so lang,
  dass die Zahl nicht mehr neben ihn passt, bleibt die Zahl weg und der Balken zeigt den Wert weiter.
- **Spektrum und Wellenform:** ein eigener Anzeigestreifen unten im Node (siehe unten), nicht mehr hinter dem Namen.
- **Farbe:** ein Farbstreifen.
- **Kabel:** je höher der Pegel, desto heller, dicker und mit Schein; ohne Signal gedämpft. Ein ausgewähltes Kabel
  bleibt weiß.
- Spitzen bleiben einen Moment stehen, damit auch ein einzelner Trigger zu sehen ist.

**Anzeigestreifen der Audio-Nodes.** Audio Analyzer und Audio Signal haben unten im Node
einen eigenen Streifen mit 32 Balken (Frequenzachse 100 Hz, 1 kHz, 10 kHz). Beim **Audio Analyzer** ist der Bereich, den der
Node auswertet, farbig hinterlegt und seine Balken leuchten; die übrigen Bänder sind gedämpft. Der Bereich kommt vom Node
selbst (`from`/`to` in Hz bei *Frequenzbereich*, feste Bereiche bei Kick, Snare und Hi-Hat), die Anzeige zeigt also genau die
Bänder, die zählen – auch bei Stille. Beim **Audio Signal** zeigt der Streifen das Spektrum. Der Pegel und die Trigger behalten
ihren Pegelbalken am Ausgang.

Bild-Nodes (GPU) zeigen nichts, und ein Rechen-Node, den niemand verbraucht, wird nicht gerechnet und zeigt deshalb
auch nichts. Zugeklappte Gruppen zeigen die Pegel an ihren herausgeführten Ausgängen. Abschalten unter
**Ansicht → Pegel im Editor** (die Einstellung bleibt erhalten).

Die CI prüft mit `--exercise` auch das Abdunkeln beim Kabelziehen, den Anzeigestreifen (Node wird höher, Balken, markierter Bereich, Welle, Aufräumen) und die Zahlen an Ein- und Ausgängen (Schreibweise, Weitergabe ans Kabelende, Bremse für Kommazahlen, Zeichnen). Außerdem prüft sie den Editor: Zwei Nodes anlegen, ein Kabel auf dem Weg der Maus
ziehen (Treffer auf Ports), verschieben, Kabel und Nodes wieder löschen.

## Layout-Editor

Die Bühne wird einmal am Anfang eingerichtet und danach selten angefasst. Deshalb hat sie ein eigenes Menü **Stage Config**
(zwischen Bearbeiten und Ansicht) mit: Fixtures …, Fixture hinzufügen …, Layout … (F4), Ausgabe … und Testmodus ….
Alles liegt im eigenen Fenster **Stage Config** mit vier Reitern: **Fixtures** (Fixtures anlegen), **Layout** (Patchen, Verteilen und
Drehen, daneben die Bühne), **Ausgabe** (Ziele und Patch) und **Test**. Es ist kein Dock: es öffnet sich bei Bedarf, lässt sich auf
einen zweiten Bildschirm ziehen und merkt sich Größe und Platz. Es ist nicht modal, die Vorschau im Hauptfenster bleibt
bedienbar. Im Live-Modus ist das Menü gesperrt.

**Bühnenansicht:** Rechts neben der Fixture-Liste im Reiter Layout sieht man die Anlage im Raum, drehbar wie die 3D-Vorschau (Ziehen = drehen, Rad = Zoom,
Doppelklick = zurück) mit Knöpfen für Perspektive, Front, Seite und Oben. Jedes Fixture hat einen eigenen Farbton und wird
entlang des Kabels heller; die **erste LED am Kabel ist weiß**, so erkennst du Anfang und Richtung des Strangs. Rahmen und
Achsenkreuz (x rot, y grün, z blau, an der Ecke mit den kleinsten Werten) helfen beim Ausrichten. **Verschieben mit der Maus:** Am ersten gewählten Fixture stehen drei Pfeile (x rot, y grün, z blau, in der Mitte des Fixtures, dem Drehpunkt). Fasst du einen Pfeil und ziehst, wandern alle gewählten Fixtures entlang dieser Achse, in 0,1er-Schritten (Alt gedrückt: ohne Einrasten). Zeigt eine Achse fast auf die Kamera zu (zum Beispiel z von vorn), ist ihr Pfeil nur angedeutet und nicht greifbar; dreh die Ansicht oder nimm Seite oder Oben. **Drehen mit der Maus:** Um die drei Achsen liegen Ringe (gleiche Farben). Fasst du einen Ring und ziehst, drehen alle gewählten Fixtures um diese feste Weltachse, jedes um die eigene Mitte, in 5°-Schritten (Alt gedrückt: ohne Einrasten). Ein Ring, den man von der Kante sieht, ist nur angedeutet und nicht greifbar. Die Winkel x, y und z im Formular dürfen sich dabei ändern, die Lage im Raum dreht sich genau um die gewählte Achse. Alles ist mit Strg+Z rückgängig zu machen. Gewählte Fixtures bleiben
kräftig, die übrigen werden dunkel. Wert im Formular ändern, sofort sehen: Die Ansicht zeigt nur die Anlage, nicht den laufenden
Effekt, und aktualisiert sich bei jeder Änderung.

Die Seite „Layout“ hat drei Teile.

**Fixture hinzufügen:** Der Dialog (Menü Stage Config → „Fixture hinzufügen …“) fragt alles in einem Schritt:

- **Form:** Matrix (Fläche), Strip (Linie) oder 3D-Gitter (Cube, Vorhang, Säule).
- **Größe:** beim Gitter die Anzahl LEDs in x, y und z, dazu der Abstand je Achse. Eine Zeile darunter nennt LED-Zahl, Größe
  in Welteinheiten, Kanäle und Universes. Ist die Form ungültig oder zu groß (mehr als 4 Mio. LEDs), sagt sie warum und
  „Hinzufügen“ ist gesperrt.
- **Position:** x y z im Raum (vorbelegt: rechts neben dem letzten Fixture).
- **Verkabelung:** Matrix: Ecke des Kabelanfangs, Laufrichtung, Serpentine. Gitter: Zählrichtung (welche Achse am schnellsten
  läuft, z. B. x → y → z), Serpentine und Startecke (rechts, oben, vorn statt links, unten, hinten).
- **Patch:** automatisch (nächstes freies Universe), manuell (Protokoll, Ziel, Universe, erster Kanal, Farbreihenfolge) oder
  nicht senden.

**Fixtures:** Liste „Fixtures auf der Bühne“ mit „Entfernen“ (auch per Rechtsklick auf einen Eintrag: entfernt genau
das Fixture unter dem Mauszeiger, unabhängig von der aktuellen Auswahl). Ein Fixture entsteht hier nicht mehr direkt
(der Knopf „Hinzufügen …“ ist weg); neue Exemplare kommen gepatcht aus der Fixture-Liste oben (Reiter Fixtures legt
sie an, siehe dort) oder über das Menü Stage Config → „Fixture hinzufügen …“ (Dialog wie oben). Ein Fixture aus dem
Dialog landet dort, wo der Dialog es hinsetzt; ohne eigene Angabe bekommt es das erste freie Universe (Art-Net,
Ziel 0, 170 LEDs je Universe). Für das gewählte Fixture gibt es ein Formular:

- Name, Ursprung (x y z), Drehung (x y z in Grad) und welches Fixture es ist
- Die Form selbst (Spalten/Zeilen, LED-Zahl, Verkabelung …) ändert man nur noch im Reiter Fixtures, am Fixture
  selbst, nicht hier - jedes Fixture bekommt beim Anlegen (auch aus diesem Dialog) automatisch ein eigenes. Ein
  Fixture aus einer älteren Projektdatei ohne eigenes zeigt stattdessen einen Hinweis; über das Feld „Fixture“ →
  „Neues Fixture aus dieser Form …“ lässt sich auch dafür eines anlegen.
- Der Patch steht nicht mehr hier, sondern im Reiter Ausgabe.

**Import von Positionen:** In der Oberfläche vorerst entfernt (kommt mit dem neuen Stage-Config-Fenster zurück). Punktwolken
lassen sich weiter in der Projektdatei beschreiben und laden (Format: `docs/mapping.md`, Abschnitt „Import von Positionen“).

**Mehrere Fixtures:** Die Liste erlaubt mehrere Einträge (Strg oder Umschalt). Die Knöpfe unter der
Liste richten die gewählten Fixtures aus (links, rechts, oben, unten, waagrecht oder senkrecht
mittig; Bezug ist die Gesamtbox der Auswahl) und reihen zwei oder mehr aneinander („Nebeneinander“ und „Übereinander“; das erste bleibt stehen, das Feld „Abstand“ setzt die Lücke, 0 heißt dicht an dicht).
Jeder Knopf ist ein Schritt für Rückgängig.

**Raster und Einrasten:** Unter den Knöpfen zeigt „Raster“ ein Raster in der 2D-Vorschau (jede zehnte Linie
kräftiger; bei kleinem Zoom wird es gröber). „Einrasten“ lässt beim Ziehen die linke untere Ecke der gewählten
Fixtures auf dem Raster einrasten, die Weite stellt man daneben ein (0,1 bis 10). Mit gedrückter Alt-Taste zieht man
ohne Einrasten. Die Einstellungen gelten für das Studio und bleiben erhalten.
**An Fixtures:** Ist „An Fixtures“ an (Standard, wirkt nur zusammen mit „Einrasten“), rasten beim Ziehen die linke Kante, die Mitte und die rechte Kante (ebenso unten, Mitte, oben) der gezogenen Fixtures an den gleichen Linien der übrigen Fixtures ein, sobald sie weniger als 6 Bildpunkte entfernt sind. Das gilt vor dem Raster. Violette gestrichelte Hilfslinien zeigen, woran eingerastet wurde. So stehen zwei Matrizen bündig nebeneinander oder ein Strip genau über der Mitte einer Matrix. Alt gedrückt: ohne Einrasten.

**Ausgabe (eigener Reiter):** Oben die Tabelle der **Controller** (Name, **Protokoll**, Adresse, Port; leere Adresse = Multicast,
nur sACN; leerer Port = Standardport des Protokolls; die Nummer links ist die Controllernummer aus dem Patch) mit „Controller +“
und „Gewählten Controller −“. Das **Protokoll (Art-Net, sACN, DDP) gehört zum Controller**, nicht zum Fixture. Wechselt ein Controller
zwischen Art-Net und sACN, ziehen seine Patches mit: **Art-Net zählt Universen ab 0, sACN ab 1**, deshalb wird die Universe-Nummer
der Patches um 1 verschoben (Art-Net 0 wird zu sACN 1 und umgekehrt), damit das „gleiche“ Universe gemeint bleibt; die Statuszeile sagt
es, und Rückgängig nimmt es zurück. Dasselbe passiert, wenn du ein Fixture auf einen Controller mit anderem Protokoll umpatchst. Ein
Gerät, das du mit zwei Protokollen ansprechen willst, bekommt zwei Controller mit derselben Adresse. Jeder Controller lässt sich
entfernen, nicht nur der letzte: Fixtures auf höheren Controllern rücken mit ihrer Nummer nach; ein Controller, auf den noch ein
Fixture sendet, bleibt stehen und die Statuszeile nennt das Fixture. Darunter Bildrate und Abbildung auf den Würfel (Stretch oder
KeepAspect); **sACN-Priorität und Quellname** erscheinen nur, wenn mindestens ein Controller sACN spricht. Unten steht die
**Patch-Tabelle**, eine Zeile je Fixture: Senden an/aus, Controller (Auswahl), Protokoll (nur Anzeige, kommt vom Controller),
Universe, erster Kanal, DDP-Offset, Überspringen (siehe unten), Farbreihenfolge, Gamma, Helligkeit. Nur was zum Protokoll des Controllers gehört, ist aktiv:
Universe und erster Kanal bei Art-Net und sACN (Bereich 0 bis 32767 bzw. 1 bis 63999), der DDP-Offset bei DDP. Die Spalten lassen
sich an der Kopfzeile verschieben (auch bei der Controller-Tabelle); die Reihenfolge der Patch-Tabelle wird gemerkt.
Die Spalte **Adressraum** zeigt, welche Kanäle ein Fixture belegt: `U1: 1–297` heißt Universe 1, Kanal 1 bis 297 (eine LED belegt
drei Kanäle, bei einer Matrix aus 9 × 11 LEDs also 297); läuft das Fixture über, steht `U1: 1 – U3: 180` da, bei DDP die Bytes.
**Pixel überspringen:** Sitzt am Kabel ein Pixel, das nicht leuchten soll (zum Beispiel eines als Signalverstärker vor dem
Strip oder am Ende jeder Reihe), trägt man es in **Vorweg überspringen** (Pixel vor der ersten LED) bzw. **Überspringen nach je**
(nach je so vielen LEDs, bei einer Matrix die Spaltenzahl) und **Übersprungene Pixel** (wie viele) ein. Die Pixel bekommen
Schwarz, belegen aber ihre Kanäle, und die Adressen der LEDs dahinter rücken weiter; der Adressraum und die LED-Adresse beim
Klick in die Bühnenansicht rechnen das mit. In der Projektdatei: `skip-first`, `skip-every`, `skip-count`.
**Mehrere Fixtures im selben Universe:** Sie dürfen sich ein Universe teilen, solange sich die Kanäle nicht überlappen. Ändert man
bei einem Fixture das Universe auf eines, in dem der gewählte Kanal schon belegt ist, rückt es automatisch hinter das letzte belegte
Fixture (eine Matrix und dahinter ein einzelner Pixel am selben Controller: Universe 1 eintragen, der Pixel liegt auf Kanal 298).
Den Kanal kann man danach von Hand ändern; liegt er auf einem anderen Fixture, lehnt der Ausgabeplan es ab und nennt den Grund.

**DMX-Kanal-Pool-Tabelle**, unter der Patch-Tabelle: der interne Kanal-Pool der DMX-Output-Nodes (`wh.output.dmx`,
`wh.output.dmxcolor`, siehe docs/output.md) ist nicht an ein Fixture gebunden, darum eine eigene Tabelle statt eigener Zeilen
in der Patch-Tabelle. Jede Zeile ist ein Pool-Bereich: **Pool-Kanal (von)**, **Anzahl**, **Controller** (Protokoll folgt dem
Controller, wie bei Fixtures), **Universe**, **Erster Kanal**. „Patch +“ legt einen neuen Bereich an, „Gewählten Patch −“
entfernt ihn (ohne Auswahl den letzten); beliebig viele, beliebig geschnittene Bereiche sind möglich. Pool-Kanäle ohne
passenden Eintrag werden einfach nicht gesendet.

**Controller-Bibliothek.** Unter der Controller-Tabelle speichert **In Bibliothek speichern** den gewählten Controller (Name, Protokoll, Adresse, Port) in `controller-library.whfx` im Benutzerverzeichnis (Pfad im Tooltip; Umgebungsvariable `WHITEHOLEFX_CONTROLLER_LIBRARY` ersetzt ihn). Ohne Namen fragt das Studio danach; ein gleichnamiger Eintrag wird ersetzt. **Aus Bibliothek +** listet die gespeicherten Controller und fügt den gewählten als neuen Controller ein, **Auf gewählten anwenden** überschreibt stattdessen den in der Tabelle gewählten Controller (dasselbe Gerät mit anderen Einstellungen; die Patches bleiben darauf), **Aus Bibliothek löschen** entfernt einen Eintrag aus der Bibliothek, nicht aus dem Projekt. So hältst du verschiedene Aufbauten (zum Beispiel „Bühne“, „Proberaum“) bereit. Diese Bibliothek gibt es nur für Controller - Fixtures werden stattdessen exportiert/importiert (siehe unten). Ein neu angelegter Controller bekommt als Adresse immer `127.0.0.1` (localhost) vorbelegt, damit nicht versehentlich an ein echtes Gerät gesendet wird, bis die Adresse bewusst geändert wird.

Zahlenfelder übernehmen einen Wert bei Enter, Pfeiltasten oder Fokuswechsel. Jede Änderung wird
samt Ausgabeplan geprüft. Passt etwas nicht (Universe schon belegt, Ziel gibt es nicht, ungültiges
Maß, doppelter Name), zeigt die Statuszeile den Grund und das Feld springt auf den alten Wert
zurück. Das letzte gepatchte Fixture lässt sich nicht entfernen, und ein Ziel, auf das ein Patch
zeigt, nicht löschen. Laufende Ausgabe wird nach einer Änderung einmal neu aufgebaut (kurze
Unterbrechung). Alle Schritte lassen sich zurücknehmen.

### Seite „Fixtures“: Fixtures anlegen

Die erste Seite im Fenster Stage Config (Menü Stage Config → Fixtures …) ist **nur hier** der Ort, an dem ein
Fixture (zum Beispiel „LED-Wand 12x24“ oder „Würfel 8x8x8“) beschrieben wird - im Reiter Layout wird daraus dann
beliebig oft (mit Anzahl) gepatcht, nicht angelegt. Mit **Neu** legst du ein Fixture an: 2D-Matrix, 3D-Matrix,
Kreis, Strip, Säule (Ringe übereinander, das Kabel läuft Ring für Ring nach oben) oder Spirale (ein Strip um eine
senkrechte Achse gewickelt). In der Mitte stellst du Name, Größe, Abstände und Verkabelung ein; die Vorschau rechts
zeigt die Form sofort, die erste LED am Kabel ist weiß. Der Knopf **Test** lässt ein Muster nur über diese Form
laufen (Lauflicht in Kabelreihenfolge, Balken entlang x, y oder z, Farbfolge); gesendet wird dabei nichts. Ändert
man ein Fixture, folgen alle gepatchten Exemplare im Layout. Entfernt man es, behalten die Exemplare ihre Form als
eigene. Alles ist rückgängig zu machen und steht in der Projektdatei (`fixturetype`, siehe
[Projektformat](project-format.md)).

**Eine Liste - die Fixtures dieser Show.** Die Liste zeigt genau das, was in der Projektdatei steht
(`fixturetype`, siehe [Projektformat](project-format.md)), keine automatisch geladene oder im Hintergrund
zusammengeführte Bibliothek mehr. Neue Projekte beginnen ohne eigene Fixtures.

**Export/Import** ersetzen die frühere Bibliothek, um ein Fixture in einem anderen Projekt wiederzuverwenden:
**Export** schreibt das gewählte Fixture in eine eigene Datei (`*.whfx-fixture`), **Import** liest eine solche
Datei und legt ihre Fixtures in dieser Show an - der Pfad wird jedes Mal per Dateidialog frei gewählt, nichts
läuft automatisch im Hintergrund oder landet in einem festen Ordner. Kollidiert der Name eines importierten
Fixtures mit einem schon vorhandenen, wird der Import automatisch eindeutig umbenannt statt etwas zu überschreiben.

### Layout: Exemplare patchen, verteilen und drehen

Im Reiter Layout steht oben die gleiche **Fixture**-Liste wie im Reiter Fixtures (angelegt und bearbeitet werden
Fixtures ausschließlich dort, siehe oben - hier wird nur gepatcht); sie aktualisiert sich automatisch, sobald der
Reiter Layout angezeigt wird, auch wenn das Fixture erst kurz vorher im Reiter Fixtures angelegt wurde. Die Liste
zeigt hinter dem frei vergebenen Namen in Gedankenstrichen die Original-Bezeichnung der Form (z. B. „Kachel 5x3 —
2D-Matrix“), damit auch ein frei gewählter Name nicht verschleiert, was es eigentlich ist. Daneben steht ein
Zahlenfeld **Anzahl**: Ein Doppelklick oder **Patchen** legt so viele Exemplare des gewählten Fixtures an, jedes
mit einem eigenen, freien Patch - für 15 gleiche LED-Wände reicht also eine Anzahl von 15 statt 15 einzelner
Klicks. Beide Listen (Fixture-Liste oben, Fixtures auf der Bühne darunter) lassen sich über einen Ziehgriff
zwischen ihnen in der Höhe verschieben, wenn mehr als die paar anfangs sichtbaren Zeilen gebraucht werden.

Lage (Ursprung x y z) und **Drehung x y z** (Grad, um die Mitte des Fixtures) eines Exemplars auf der Bühne stellst
du im Formular darunter ein. Das Feld **Fixture** wechselt, von welchem Fixture ein Exemplar seine Form bezieht;
der letzte Eintrag „Neues Fixture aus dieser Form …“ legt aus der aktuellen Form ein neues Fixture in dieser Show
an und weist es zu. Jedes Exemplar braucht ein Fixture - auch „Matrix“, „Strip“ und der Dialog „Fixture
hinzufügen“ (Menü Stage Config) legen beim Anlegen automatisch eines an (Reiter Fixtures zeigt es danach); nur ein
Exemplar aus einer älteren Projektdatei kann noch ohne eigenes sein, bis man ihm über denselben Weg eines gibt. Die
eigentliche Form (Größe, Verkabelung …) ändert man nur noch im Reiter Fixtures. Die Drehung wirkt in der Abtastung
(Effekt), in der Vorschau und in der Stage-Ansicht.

### Reiter Test: Testbilder über die ganze Bühne

Rechts neben den Testbildern (siehe Abschnitt „Testmodus“) zeigt der Reiter Test die Bühne in 3D. Solange ein Testbild aktiv ist, hat jede LED dort die Farbe, die das Testbild ihr gibt (der Laufbalken wandert sichtbar über die Anlage, das Lauflicht folgt dem Kabel), unabhängig davon, ob „Ausgabe senden“ an ist. Ohne Testbild zeigt die Ansicht die Anlage mit Kabelwegen.

### Bedienung in der Vorschau

Die Vorschau ist eine Arbeitsfläche für das Layout:

| Aktion | Wirkung |
|---|---|
| Klick auf ein Fixture | wählt es (gestrichelter blauer Rahmen); die Liste im Fenster Stage Config folgt |
| Strg oder Umschalt + Klick | Fixture zur Auswahl hinzufügen oder entfernen |
| Ziehen auf einem Fixture | verschiebt alle gewählten Fixtures (Raster 0,1) |
| Ziehen auf leerer Fläche | Auswahlrahmen („Gummiband“) |
| Pfeiltasten | gewählte Fixtures um 1 schieben (Umschalt 10, Strg 0,1) |

**Region- und Output-Node:** Ist im Node-Editor ein Region- oder Output-Node gewählt, zeigt die Vorschau sein Rechteck
orange, die ganze Leinwand gepunktet. Ziehen an einer Ecke ändert die Größe, Ziehen am Kreis in der
Mitte verschiebt das Rechteck, Pfeiltasten schieben es um 1 % (Umschalt 10 %), solange kein Fixture
gewählt ist. Die Regler Left, Top, Width und Height im Parameter-Panel ziehen mit. Während des
Ziehens bleibt der Bildausschnitt stehen, danach passt er sich wieder an. Jede Ziehbewegung ist ein
Schritt für Rückgängig.

### 3D-Vorschau

Die Leiste „Ansicht“ (und das Menü Ansicht) schaltet die Vorschau um:

| Knopf | Kürzel | Was du siehst |
|---|---|---|
| 2D (bearbeiten) | Strg+1 | die Ansicht von vorn, in der du Fixtures verschiebst und den Bereich aufziehst (wie bisher) |
| 3D | Strg+2 | frei drehbare Perspektive um die Mitte der Installation |
| 3D Front, Seite, Oben | Strg+3, 4, 5 | feste, maßhaltige Ansichten (Parallelprojektion) von vorn, von rechts und von oben |

Rechts neben den Ansichten, durch einen Strich getrennt, sitzt der Knopf **Testmodus**: Er schaltet das Testbild ein
und aus, ohne das Fenster Stage Config zu öffnen. Beim Einschalten läuft das zuletzt benutzte Testbild, beim ersten Mal
der Laufbalken (leuchtet nur einen Streifen, nicht die ganze Wand). Art und Einstellungen wählst du weiter unter
Stage Config → Testmodus; der Knopf zeigt den Zustand auch dann richtig an, wenn dort oder beim Laden eines Projekts
geschaltet wurde.

In den 3D-Ansichten gehört die Maus der Kamera; bearbeitet wird nur in „2D“.

| Aktion | Wirkung |
|---|---|
| Ziehen mit links | um die Installation drehen (aus einer festen Ansicht heraus wird es die freie 3D-Ansicht) |
| Rechtsklick, Mitteltaste oder Umschalt + Ziehen | Bild verschieben |
| Mausrad | zoomen |
| Doppelklick | Zoom und Verschiebung zurücksetzen |
| Pfeiltasten | in 5-Grad-Schritten drehen |

Die 3D-Ansicht kennt keine Fixture-Formen, sie zeichnet jede LED als Punkt an ihrer Position im Raum. Sie
funktioniert deshalb für Matrizen, Strips, Punktwolken und Mischungen gleichermaßen, auch für eine hängende
Installation aus vielen Strips. Ein feiner Rahmen um die Installation hilft bei der Orientierung; entferntere
LEDs sind leicht abgedunkelt. Achsen wie im Layout: x nach rechts, y nach oben, z zum
Betrachter. Die Farben sind dieselben wie in der 2D-Vorschau (Gamma je Fixture, Master und Blackout wirken mit).
Die gewählte Ansicht wird nicht im Projekt gespeichert.

**3D-Darstellung (Menü Ansicht → 3D-Darstellung):** In einem Cube verdecken graue Scheiben ausgeschalteter LEDs sonst die
leuchtenden dahinter. Darum gilt in 3D:

| Einstellung | Wirkung |
|---|---|
| Aus-LEDs unsichtbar (Vorgabe) | nur leuchtende LEDs werden gezeichnet, man sieht durch den Cube hindurch |
| Aus-LEDs schwach | ausgeschaltete LEDs als sehr dunkle Punkte, nur als Orientierung |
| Aus-LEDs grau | wie in der 2D-Ansicht (graue Punkte der vorderen Schicht verdecken LEDs dahinter) |
| Leuchten (additiv, Vorgabe) | leuchtende LEDs haben einen weichen Schein, Farben addieren sich, nichts verdeckt etwas; ohne Haken zeichnet die Ansicht Scheiben, nahe vor fernen |

Die Wahl wird gespeichert und gilt für alle 3D-Ansichten. Die 2D-Ansicht bleibt wie sie war. Der Kern (Kamera, Projektion, Zeichnen) liegt ohne Qt in
`libs/wh_preview/include/whitehole/preview/view3d.hpp` und ist unit-getestet; `Player::image3d` liefert das Bild.

### Verkabelung und LED-Adresse

In Stage Config → Layout zeigt die kleine Vorschau neben dem Formular den Kabelweg: weiße Linie mit Pfeilen in Laufrichtung, die Start-LED grün umrandet, bei weit genug auseinanderliegenden LEDs auch ihre Nummern. Der Schalter **Verkabelung** darunter blendet das alles aus.

Ein Klick (ohne Ziehen) auf eine LED markiert sie gelb und zeigt in der Zeile darunter, wo sie ankommt: Fixture, LED-Nummer, Protokoll, Ziel, Universe und Kanäle (bei DDP das Byte). Eine LED belegt drei Kanäle und wird nicht über eine Universe-Grenze geteilt, daher beginnt das nächste Universe nach 170 LEDs (bei Startkanal 1).

### Mehrere Outputs

Für getrennte Effektketten je Fixture, Gruppe oder Bühnenbereich legst du mehrere **Output**-Nodes an und weist jedem ein Ziel zu:

1. Im Layout den Knopf **Gruppen**: „Gewählte Fixtures als Gruppe speichern …“ fasst Fixtures unter einem Namen zusammen; „Region anlegen …“ öffnet einen Dialog: Name, Schnellwahl (Links, Rechts, Oben, Unten, Mitte) oder Angaben in Prozent der ganzen Bühne (links ab, oben ab, Breite, Höhe), dazu eine kleine Vorschau der Bühne mit dem Rechteck.
   **Projektion:** Im Fixture-Formular (Feld „Projektion“) oder im Gruppen-Menü („Projektion einer Gruppe“) legst du fest, wie Effekte ein Fixture sehen. *Volumen* (Standard) ist der 3D-Raum wie bisher. *Flächen*: jedes Fixture bekommt sein eigenes 2D-Bild. *Box*: alle Box-Fixtures bilden zusammen eine Box, auf deren sechs Seiten das 2D-Bild von außen projiziert wird, etwa bei einem hohlen Würfel aus sechs Matrizen (`examples/3d/wuerfel-hohl.whfx`). Labyrinth, Text und Pong laufen dann auf jeder Seite sichtbar. Je Änderung ein Undo-Schritt.
2. Im Node-Editor Rechtsklick auf den Output-Node → **Ziel zuweisen** und Fixtures, Gruppen oder Regionen anhaken (mehrere möglich). „Kein Ziel“ stellt das freie Rechteck aus den Parametern wieder her.
3. Die eigene Kette an den Eingang `source` des Output-Nodes anschließen. Mit „Scale into area“ füllt der Effekt das Ziel, mit „Window“ bleibt er an seinem Platz auf der Bühne.

Das Rechteck wird aus dem Ziel berechnet (umschließendes Rechteck der LEDs samt halber Zelle Rand) und in die Parameter `left`, `top`, `width`, `height` geschrieben; es folgt Verschieben, Umbenennen und Ändern der Fixtures, auch beim Rückgängigmachen. Überlappen zwei Ziele, addieren sich die Bilder. Alle Output-Nodes mit angeschlossener `source` sind immer gleichzeitig aktiv: Die Engine fasst sie beim Übersetzen über einen unsichtbaren Adder zusammen, es gibt weder Kabel noch Reihenfolge zwischen Outputs, und das Leeren einer Kette stört die anderen nicht. Einen Output, den du nicht brauchst, löschst du.

### Node-Palette

Links im Dock „Nodes“ steht die Palette: alle verfügbaren Node-Typen nach Kategorien (Generators, Effects,
Value, Audio ...), oben ein Suchfeld. Getippt wird nach Name, Kategorie und Typ-ID, jedes Wort muss passen
(„blend add“). Ein Typ lässt sich in den Editor **ziehen** (er entsteht unter der Maus) oder per Doppelklick
oder Enter in die Mitte der Ansicht legen. Zum **Entfernen** ziehst du einen Node im Editor auf die
Palette; sie wird rot, beim Loslassen ist der Node (samt Kabeln) weg. Alles ist ein Schritt Rückgängig.
Neue Node-Typen erscheinen automatisch, die Palette liest die Registrierung.

**Farbige Punkte:** Vor jedem Namen steht ein Punkt in der Farbe dessen, was der Node liefert: blau = Bild
(Field), grün = Wert (Zahl, Ganzzahl, Schalter, Trigger), rosa = Farbe, himmelblau = Audio, grau = sonstiges.
Das sind dieselben Farben wie die Ports im Editor, nur zu fünf Familien zusammengefasst. Ansicht → „Palette
farbig“ schaltet die Punkte ab.

**Passende Nodes beim Kabelziehen:** Zieht man im Editor ein Kabel aus einem Port, bleiben in der Palette nur die
Nodes hell, die sich daran anschließen lassen; alle anderen werden abgedunkelt. Aus einem Ausgang gezogen sind
das Nodes mit passendem Eingang, aus einem Eingang gezogen Nodes mit passendem Ausgang. Loslassen hebt die
Hervorhebung auf. So findet man z. B. zur türkisen Raute (Ganzzahl) die Nodes, die sie speisen können.

**Info-Zeichen:** Im Kopf jedes Nodes steht ein kleines „i“ (links neben dem Schalter). Darüber mit der Maus
bleiben zeigt eine Kurzbeschreibung des Node-Typs; ein Klick zeigt sie sofort. Dieselbe Beschreibung erscheint im
Tooltip des Nodes in der Palette.

**Einrasten:** Zieht man einen Node aus der Palette auf ein **Kabel**, wird er dazwischen eingefügt (A → neu → B).
Auf einen **Node** gezogen speist er in dessen **linker Hälfte** einen Eingang, in der **rechten Hälfte** hängt er
hinter dem Ausgang des Ziels. Welcher Port, entscheidet die Höhe der Maus (der nächste Port auf dieser Seite);
passt er nicht, gilt bei mehreren Eingängen der erste freie des richtigen Typs, sonst der erste passende. Ist der
Eingang schon belegt, wird der neue Node in das Kabel eingefügt; verträgt er den bisherigen Ausgang nicht, rastet
nichts ein, damit kein Kabel verloren geht. Vor dem Loslassen zeigt der Editor hellblau, was passiert (Rahmen,
Kabel, Port; die neuen Kabel gestrichelt). **Alt** gedrückt halten schaltet das Einrasten ab, **Esc** bricht den
Drag ab. Der Ausgangs-Node rastet nirgends ein. Der Node sitzt danach nicht unter der Maus, sondern zwischen seinen
Nachbarn (im Kabel mittig, am Node direkt davor oder dahinter); wo der Platz fehlt, rücken das Ziel und alles, was
dahinter hängt, nach rechts, so überdeckt nichts etwas anderes. Node und Kabel entstehen in **einem** Schritt Rückgängig.

Die Kategorien sind beim Start **zugeklappt**; beim Suchen sind die Treffer aufgeklappt. Mit Rechtsklick auf einen Node-Typ
(„Zu Favoriten hinzufügen“) wird er zum **Favoriten**: Er steht oben in der Gruppe „Favoriten“ (immer offen) und in seiner Kategorie
mit ★. Die Favoriten werden gespeichert.

Steckt ein gelöschter Node in einer Kette (A → X → B), verbindet der Editor A direkt mit B. Fehlt dem Ausgang ein
Pflicht-Eingang (Kabel gelöscht oder getrennt), gehen die LEDs aus und die Statuszeile meldet „EINGANG FEHLT“; sie halten **nicht** das
letzte Bild. Sobald der Graph vollständig ist, läuft der Effekt weiter.

Ausnahme: Bei **Blend, Mix, Crossfade, Add und Mask** gilt ein unverbundener Eingang als durchsichtiges Schwarz, die LEDs
bleiben also an (bei Blend/Over bleibt A sichtbar, wenn B fehlt). Wer das alte Verhalten will, schaltet unter **Bearbeiten →
Strenge Eingänge** den strengen Modus ein; er wird mit dem Projekt gespeichert und ist ein Rückgängig-Schritt.

## Aufbau des Fensters

- **Oben:** die Menüs Datei, Bearbeiten, Stage Config, Ansicht, Wiedergabe, Live und Hilfe (siehe unten), darunter die Leiste „Betrieb“: Start/Stopp (Leertaste), Ausgabe senden, Look speichern (Strg+L),
  Live-Modus (F9); rechts außen Master und Blackout (Strg+B). Der Knopf „Ausgabe senden“ leuchtet rot, solange wirklich
  Pakete ins Netz gehen. Die Tooltips der Schaltflächen nennen ihr Tastenkürzel.
- **Links:** Dock „Looks“ (immer in Reichweite).
- **Mitte:** die Vorschau; die Leiste „Ansicht“ schaltet zwischen 2D (bearbeiten) und den 3D-Ansichten um.
- **Rechts:** das Dock Parameter. Layout und Testmodus öffnen sich im Fenster Stage Config (Menü Stage Config, F4).
- **Unten:** Dock „Nodes“ mit Palette und Editor. Alle Docks lassen sich über das Menü Ansicht ein- und ausblenden.

### Menüs

| Menü | Inhalt |
| --- | --- |
| Datei | Neu, Öffnen, Zuletzt geöffnet, Beispiele (in Untergruppen Einstieg, Effekte, Audio, 3D; siehe [Beispielprojekte](examples.md)); Speichern, Speichern unter; Neu laden (F5); Beenden |
| Bearbeiten | Rückgängig, Wiederholen; Einstellungen … (Strg+Komma; **Übernehmen** wendet die Werte sofort an, der Dialog bleibt offen, **Abbrechen** stellt danach den Stand beim Öffnen wieder her) |
| Stage Config | Fixtures …; Fixture hinzufügen …; Layout … (F4); Ausgabe …; Testmodus … (alles im selben Fenster) |
| Ansicht | Docks ein- und ausblenden; Palette farbig; Pegel im Editor; 2D/3D-Umschalter (Strg+1 bis 5); 3D-Darstellung (Aus-LEDs, Leuchten) |
| Wiedergabe | Start/Stopp, Ausgabe senden; Blackout |
| Live | Live-Modus (F9), Look speichern |
| Hilfe | Tutorial (eingebaut, in der gewählten Sprache), Dokumentation (F1, öffnet die Anleitung im Browser), Sprache / Language (Deutsch, English, Français, Español, Українська; gilt nach einem Neustart, den das Programm anbietet), Fehler melden oder Idee vorschlagen (öffnet ein neues Issue auf GitHub), Auf Updates prüfen … und „Beim Start nach Updates suchen“ (siehe unten), Tastenkürzel (Liste aller Kürzel, direkt aus den Aktionen gelesen), Über WhiteHoleFX (Version, Lizenz) |

## Looks und Live-Betrieb

Ein **Look** ist ein fertiger Effekt: alles, was am Ausgang hängt (vom Generator über die Modifier bis zum
Ausgangs-Node). Looks stehen in der Projektdatei (`look ... endlook`, siehe [Projektdatei](project-format.md)).

**Dock „Looks“ (zum Bearbeiten):**

- *Aktuellen Effekt als Look speichern ...* legt einen Look an; ein gleichnamiger wird nach Rückfrage ersetzt. Dabei wird die aktuelle Ausgabe als kleines Standbild (96 × 54 Pixel) mitgespeichert; es erscheint im Live-Fenster auf dem Look-Knopf und steht in der Projektdatei. Es ist ein Schnappschuss, nicht animiert, und bleibt beim Überschreiben nur erhalten, wenn kein neues aufgenommen werden kann.
- Die Liste zeigt Nummer, Name und Überblendzeit. Darunter: Überblendzeit einstellen (0 = hart),
  mit aktuellem Effekt überschreiben, **in den Editor laden** (auch Doppelklick; ein Schritt Rückgängig),
  umbenennen, löschen, nach oben/unten.
- Gespeichert wird mit dem Projekt (Strg+S).

**Live-Modus (F9 oder Menü Live):** versteckt Editor, Parameter, das Fenster Stage Config, Looks-Dock und sperrt
Neu, Öffnen, Zuletzt geöffnet und Beispiele im Menü Datei. Es zeigt ein festes Raster aus großen Feldern; jedes Feld trägt einen Look (mit dessen Vorschaubild, das mit dem Feld wächst) oder ist leer. Auch die Menüleiste ist weg; Master und Blackout (Strg+B)
bleiben in der Werkzeugleiste, F9 beendet den Live-Modus weiterhin. Rückgängig ist gesperrt, und die Leertaste ist GO statt Start/Stopp, damit auf der Bühne
nichts versehentlich angehalten oder geändert wird.

**Live-Fenster (Strg+F9 oder Menü Live):** zeigt dasselbe Live-Panel in einem eigenen Fenster, das sich auf einen zweiten Bildschirm ziehen oder maximieren lässt; oben darin ein Bild der Ausgabe. Das Hauptfenster bleibt dabei ein Editor: Nodes, Parameter, Looks-Dock, Rückgängig und „Look speichern“ (Strg+L) gehen weiter, und seine Vorschau zeigt den Effekt im Editor statt der Ausgabe (leer, solange der Editor nichts zeigt). So lassen sich Looks auf der Bühne nachbessern oder neu anlegen, ohne die Ausgabe anzuhalten:

- Regler wirken in der Vorschau sofort. Änderungen am Aufbau (Nodes, Kabel) erscheinen, sobald eine knappe halbe Sekunde nichts mehr geändert wurde und keine Überblendung läuft; ein neuer Shader würde eine laufende Überblendung sonst kurz anhalten.
- Ein gespeicherter Look ist sofort im Raster abrufbar; ein neuer landet im ersten freien Feld. Ein Feld, dessen Look gerade läuft, zeigt die neue Fassung beim nächsten Abrufen.
- Nur der Editor sieht die Änderungen, nie die Ausgabe. DMX-Ausgangs-Nodes des Editors senden im Live-Betrieb nicht.
- Gesperrt bleiben wie im Vollbild-Live-Modus Stage Config, Neu/Öffnen, der strenge Modus, Looks löschen und umsortieren sowie die Leertaste als Start/Stopp (sie ist im Live-Fenster GO). Rückgängig nimmt nur Änderungen im Editor zurück, nie das Raster oder die Bühne.
- „Vorschau teilen“ gibt es nur im Vollbild-Live-Modus; im Live-Fenster belegt der Editor den Platz dafür.

F9, Strg+F9 und das Fensterkreuz beenden den Live-Betrieb; dabei übernimmt die Ausgabe wieder den Editor-Graphen.

| Bedienung | Wirkung |
|---|---|
| Klick auf ein Feld oder Taste 1 bis 9 (die ersten neun Felder, zeilenweise) | blendet in der Zeit des Looks zu seinem Look über; ein leeres Feld tut nichts |
| Klick oder Rechtsklick auf ein **leeres Feld** | Menü „Look hierher legen“: den Look wählen, der dort liegen soll. Nicht jeder gespeicherte Look muss im Raster liegen, und derselbe Look darf in mehreren Feldern liegen |
| Rechtsklick auf ein belegtes Feld | Look wechseln, Feld leeren, **Farbe** (acht Farben oder Standard), Umschalten oder Flashen, bei Flash „Über den laufenden Look legen (Overlay)“ und die Zeiten zum Ein- und Zurückblenden. Diese Einstellungen gehören zum *Feld*: derselbe Look kann einmal flashen und einmal umschalten |
| Kästchen „Eigene Überblendzeit“ | gilt für alle Klicks statt der Zeit des Looks (0 = hart) |
| Kästchen „Mit GO“ | ein Klick lädt den Look nur vor (orange); GO oder Leertaste startet die Überblendung |
| Farben der Felder | Die **Fläche** eines Feldes hat die gewählte Farbe (Rechtsklick → „Farbe“; Standard grau, ein Flash-Feld ohne gewählte Farbe dunkelrot wie auf dem Pad). Der **Rand** zeigt den Zustand: grün = läuft, gelb = blendet ein (oder Flash-Overlay), orange = bereit für GO; ohne Zustand kein sichtbarer Rand. Die Farbe gehört zum Feld und steht in der Projektdatei (`cell … color red`; Namen: red, orange, yellow, green, cyan, blue, purple, pink). Reine Anzeige, ohne Wirkung auf die Ausgabe |
| Schaltfläche „Einstellungen“ (oben rechts) | blendet ein und aus: unter jedem Look die Haken **Flash** und **Overlay** (Flash legt sich über den laufenden Look, siehe docs/midi.md) und die Zeiten zum Ein- und Zurückblenden, die Zeile „Steuerung belegen“ und die Menüleiste. Beim Start des Live-Modus ist alles ausgeblendet; die Wahl wird nicht gespeichert |
| Rasterbreite (bei offenen Einstellungen) | Spalten des Rasters, 1 bis 16; mehr Spalten brauchen weniger Höhe. Die Größe steht im Projekt; die Programmeinstellung gilt nur als Vorgabe für ein Projekt, das noch kein Raster hat |
| Zeilen (bei offenen Einstellungen) | Zeilen des Rasters, 1 bis 16 (Standard 4). Spalten × Zeilen ergeben die Felder, alle gleich groß. Beim Verkleinern behalten belegte Felder, die noch hineinpassen, ihre Zeile und Spalte; belegte Felder außerhalb rücken in die ersten freien Felder nach (mit ihren Einstellungen). Hätte ein Look danach keinen Platz mehr, fragt das Programm vorher nach; bestätigst du, wird er aus dem Raster genommen (er bleibt im Projekt und lässt sich wieder auf ein Feld legen). Ältere Projekte bekommen das Raster beim Öffnen aus ihren Looks (zeilenweise). Ein neu gespeicherter Look kommt ins erste freie Feld |
| Vorschau teilen (bei offenen Einstellungen, Standard an) | Die Vorschau über dem Live-Fenster zeigt links die Ausgabe und rechts den vorgeladenen Look, beide laufend; während einer Überblendung rechts den einblendenden Look, sonst „Kein Look vorgeladen“. Rechenzeit kostet die rechte Hälfte nur, solange ein Look vorgeladen ist oder einblendet (der Shader tastet das verdeckte Deck dann ein zweites Mal ab). Wird gespeichert (Programmeinstellungen); Umschalten baut die Ausgabe einmal neu auf |
| Haken „Flash“ unter einem Look (oder Rechtsklick auf den Look) | „Umschalten (bleibt an)“ oder „Flashen (nur solange gedrückt)“; für Flash außerdem die Zeit zum Einblenden beim Drücken („Rein“) und zum Zurückblenden beim Loslassen („Zurück“), jeweils mit der Zeit des Looks oder mit eigener Zeit. Steht im Projekt (`trigger flash`, `in`, `return`) und gilt für Knöpfe, MIDI-Pads und alle anderen Eingänge. Ein Flash-Look hat Vorrang vor „Mit GO“; die Tasten 1–9 schalten auch einen Flash-Look nur um (sie kennen kein Loslassen) |
| Zeile „Steuerung belegen“ (nur bei offenen Einstellungen) | Lernen-Knopf je Funktion (GO, Live beenden, Master, Überblendzeit, manuelle Überblendung, Tempo-Tap) für MIDI oder DMX - dieselbe Belegung wie im Reiter „Steuerung“ der Einstellungen |
| Esc oder „Zurück zum Editor“ | beendet den Live-Modus |

Farben: grün läuft, orange vorgeladen, gelb blendet gerade ein. Ein Balken zeigt den Fortschritt.

Technik: Zwei Decks und ein Crossfade. Beim **Vorladen** wird der Look ins verdeckte Deck kopiert; ändert sich
dadurch die Struktur, braucht das Live-Bild einen neuen Shader. Den übersetzt der Grafiktreiber im Hintergrund: Die
Ausgabe läuft solange mit dem bisherigen weiter, die Überblendung beginnt, sobald er fertig ist. Damit auch ein Flash
oder ein Abruf ohne Vorladen sofort sitzt, übersetzt WhiteHole Studio, sobald ein Look steht, für jedes belegte Feld
die passende Kombination vorab (Flash-Felder zuerst, je Feld etwa so lange wie ein Vorladen); bis zu 48 übersetzte
Kombinationen bleiben im Zwischenspeicher. Wird ein Feld gedrückt, bevor seine Kombination fertig ist, kommt es
entsprechend später, die Ausgabe stockt dabei nicht. Manche Treiber (etwa der Software-Treiber lavapipe) übersetzen
erst beim ersten Einsatz eines Shaders zu Ende; dort bleibt beim ersten Abruf einer Kombination ein kurzer Ruckler.
Der **Fade selbst** ändert nur einen Zahlenwert und läuft ohne Neuübersetzung. Der Editor-Graph ruht im
Live-Betrieb; Rückgängig ist gesperrt. Ein Projekt zu laden beendet den Live-Modus.

## Cuelist

Die **Cuelist** (Ansicht → Cuelist) bringt Looks in eine feste Reihenfolge, wie am Lichtpult. Jeder Cue hat einen Look
(oder Schwarz), einen **Auslöser**, ein **Delay** und eine **Überblendzeit**. Sie steht in der Projektdatei (`cue ...`,
siehe [Projektdatei](project-format.md)) und wird mit Strg+S gespeichert.

| Auslöser | Wann der Cue läuft |
|---|---|
| GO | auf Knopf GO, die GO-Taste (Standard Leertaste) oder einen gelernten MIDI-/DMX-Eingang |
| Zeit | selbsttätig die eingestellten Sekunden, nachdem der vorige Cue fertig eingeblendet ist |
| Taste | wenn die Taste gedrückt wird, von jedem Stand aus (auch Cues überspringen oder zurückspringen) |
| DMX | wenn ein DMX-Kanal (Art-Net oder sACN) auf den Schwellwert steigt; nur die steigende Flanke zählt |
| Audio | beim nächsten Beat |

Bedienung: *Start* wechselt in den Live-Modus und zeigt Cue 1. *GO* löst immer den nächsten Cue aus, egal welchen
Auslöser er hat. *Stopp* beendet nur den Ablauf; das Bild bleibt stehen. Solange die Cuelist läuft, sind die Zifferntasten
der Looks gesperrt, damit sich nichts dazwischen mischt. Looks, die umbenannt werden, ziehen die Cues mit, ein gelöschter
Look macht den Cue zu Schwarz.

**Bearbeiten, auch bei laufender Cuelist:** Ein Klick in ein Feld der Liste öffnet seinen Editor (Name, Look als Auswahl,
Delay und Fade als Zahlenfeld, Notiz). Ein Klick auf den **Auslöser** tut nichts; ein **Rechtsklick** darauf zeigt die Auslöser
(GO, Zeit, Taste, DMX-Kanal, Audio-Beat) direkt zur Auswahl, der aktuelle ist angehakt. Die Wahl ändert nur den Auslöser; Wartezeit,
Taste und DMX-Werte bleiben, wie sie waren, und stehen im Dialog (*Bearbeiten …* oder im selben Menü *Auslöser bearbeiten …*).
Wählt man *Taste*, ohne dass der Cue schon eine Taste hat, fragt der Dialog sie gleich ab (Abbrechen lässt den alten Auslöser).
Cues lassen sich an der Nummer per Ziehen umsortieren,
mit *Cue +* / *Cue −* anlegen und löschen. Läuft die Cuelist, bleiben der aktuelle (grün), der wartende (gelb) und der
nächste Cue (orange) bei ihrem Cue, auch wenn die Reihenfolge sich ändert; wird der aktuelle Cue gelöscht, rückt der
Nachfolger als nächster nach. Eine Änderung gilt **ab dem nächsten Auslösen**, ein laufendes Delay oder Fade bleibt unberührt.

**Springen und zurück:** Springen geht in zwei Schritten: Cue wählen, *Als Nächsten* (oder Rechtsklick → „Als nächsten Cue
setzen“), dann GO. Der laufende Cue bleibt dabei ungestört, die Vormerkung gilt bis zum nächsten Auslösen. *GO −* löst den Cue
vor dem aktuellen aus, mit dessen eigenem Delay und eigener Fadezeit. Ein Doppelklick löst nichts mehr aus.

**Fader:** Der Regler unter der Liste blendet wie am Pult **von Hand** zum nächsten Cue (ohne dessen Delay). Bei 100 % ist der
Cue aktuell; für den folgenden Cue muss der Fader erst zurück auf 0 („Fader ↓ 0“). Zurück auf 0 vor dem Ende lässt den
aktuellen Cue stehen. *GO* während der Überblendung blendet mit dem Rest der Fadezeit des Cues zu Ende. Während eine
Überblendung mit der Uhr oder ein Delay läuft, wirkt der Fader nicht.

**GO, GO − und Fader belegen:** Einstellungen → **Steuerung** (und die Zeile „Steuerung belegen“ im Live-Fenster und unter dem
Fader im Cuelist-Dock) legt GO, **GO −
(Cue zurück)** und die **manuelle Überblendung** per *Lernen* auf Tasten und Regler eines MIDI-Controllers oder einen DMX-Kanal.
Bei laufender Cuelist ist die manuelle Überblendung der Cue-Fader (ohne Cuelist blendet sie die Looks von Hand), und der Schieber
unter der Liste folgt ihm. Dazu stellt der Abschnitt **Tastatur** auf der Seite „Steuerung“ je eine Taste des Rechners für GO
(Standard Leertaste) und GO − ein: *Lernen*, dann die Taste drücken (Esc bricht ab), *Standard* oder *Aus*. GO − wirkt nur bei
laufender Cuelist. Details: [MIDI](midi.md).

Im Cuelist-Dock steht die Zeile **Steuerung belegen** direkt unter dem Fader, damit man nicht erst in die Einstellungen wechseln
muss: je ein **Lernen**-Knopf für *GO*, *GO −* und den *Fader*. Knopf drücken („Warte …“), dann am Controller die Taste anschlagen
bzw. den Regler bewegen (oder einen DMX-Kanal bewegen); ein zweiter Klick bricht ab. Es ist dieselbe Belegung wie im Live-Fenster
und im Reiter „Steuerung“: Was hier gelernt wird, steht dort und umgekehrt. Der Tipp an Beschriftung und Knopf nennt die aktuelle
Belegung („Belegt: MIDI: Note 82, Kanal 1“ bzw. „Noch nicht belegt“). Solange ein Knopf wartet, löst der Controller nichts aus, damit
die gerade gelernte Taste nicht auch ihre alte Funktion auslöst. Das Cuelist-Fenster hat die Zeile nicht (es soll im Auftritt
ruhig bleiben); belegt wird im Dock.

**Cuelist-Fenster:** Ansicht → **Cuelist-Fenster** (Strg+F10) zeigt die Cuelist in einem eigenen Fenster, das sich auf einen
zweiten Bildschirm ziehen lässt: oben links die **Ausgabe**, rechts daneben der **nächste Cue** (er läuft lebendig, weil der Player ihn
im verdeckten Deck vorlädt; GO löst ihn dann ohne Ladepause aus), darunter die Liste. Vor dem Start der Cuelist zeigt die rechte Seite
das Vorschaubild des gewählten Cues. GO und GO − gelten auch mit Fokus im Fenster. Beim Schließen zieht die Liste zurück ins Dock.
Jede Zeile der Liste hat in der Look-Spalte ein **Mini-Bild** des Looks, wie die Look-Knöpfe im Live-Fenster.

Das Beispiel `examples/einstieg/cuelist.whfx` zeigt GO, Zeit, Taste F5, Delay/Fade und Schwarz am Ende.

## Master, Blackout, LED-Info, Zuletzt geöffnet

- **Master:** Der Regler „Master“ in der Leiste „Betrieb“ ist die Gesamthelligkeit von 0 bis 100 %. Er
  multipliziert die Farben aller LEDs vor dem Gamma der Ausgabe und wirkt auf Vorschau und Ausgabe,
  auch auf Testbilder. Der Wert gehört zum Betrieb, nicht zum Projekt: nicht gespeichert, nicht im
  Undo, er bleibt beim Laden eines anderen Projekts stehen. Für eine feste Helligkeit im Projekt gibt
  es `brightness` am Ausgangs-Node und am Patch.
- **Blackout** (Strg+B, auch Menü Wiedergabe): alle LEDs aus. Die Pakete laufen weiter, die Controller
  bleiben also verbunden und der Effekt läuft unsichtbar weiter. Blackout gewinnt gegen Master und
  Testbild. Ein rotes Banner „BLACKOUT“ in der Vorschau und die Statuszeile zeigen ihn an.
- **LED-Info:** Fährt man mit der Maus über eine LED der Vorschau (ohne Taste), erscheint ein Tooltip:
  Fixture, die wievielte LED am Kabel, Position, Ziel mit Universe und Kanal (bei DDP Byte-Bereich) und
  die aktuelle Farbe. Nicht gepatchte Fixtures sind als solche markiert.
- **Zuletzt geöffnet:** Menü Datei, die letzten zehn Projekte (auch nach „Speichern unter“). Eine Datei,
  die es nicht mehr gibt, fliegt beim Versuch, sie zu öffnen, aus der Liste; „Liste leeren“ löscht alles.

## Node-Presets

Eine Kombination von Nodes, die sich bewährt hat, lässt sich als Preset merken:

- **Speichern:** Nodes im Node-Editor auswählen, Rechtsklick auf einen davon, „Als Preset speichern …“,
  Namen eingeben. Ein gleichnamiges Preset wird nach Rückfrage ersetzt. Gemerkt werden die Nodes mit
  ihren Parametern und die Kabel zwischen ihnen; Kabel nach draußen und der Ausgang gehören nicht dazu.
- **Einfügen:** Rechtsklick auf freie Fläche, „Preset einfügen“, Namen wählen. Die Nodes erscheinen an
  der Maus als ganz normale Nodes (ausgewählt, ein Schritt für Rückgängig) und sind danach nicht mehr
  mit dem Preset verbunden. Presets gelten für alle Projekte.
- **Löschen:** Rechtsklick auf freie Fläche, „Preset löschen“.

Presets liegen als Textdateien (`<Name>.whfxnodes`) im Ordner `presets` des Datenordners des Programms
(Linux `~/.local/share/WhiteHoleFX/presets`, Windows `%APPDATA%\WhiteHoleFX\presets`). Das Format ist das
Projektformat nur mit `node`- und `connect`-Zeilen (siehe [Projektdatei](project-format.md)), man kann es
also im Texteditor lesen, ändern und weitergeben: Datei in den Ordner legen, fertig. Namen dürfen keines
von `\ / : * ? " < > |` enthalten und höchstens 64 Zeichen lang sein.

## Testmodus

Die Seite „Testmodus“ im Fenster Stage Config (Menü Stage Config) ersetzt die Farben des
Effekts durch ein Testbild, um eine Wand in Betrieb zu nehmen. Die Wiedergabe muss laufen. Das Bild
erscheint in der Vorschau und, wenn „Ausgabe senden“ an ist, auf den LEDs; ohne „Ausgabe senden“
bleibt es bei der Vorschau. Solange ein Testbild aktiv ist, steht oben rechts in der Vorschau ein rotes
Banner „TESTMODUS“ und in der Statuszeile „TESTMODUS“. Das Testbild gehört nicht zum Projekt: Es wird
nicht gespeichert, nicht rückgängig gemacht und beim Öffnen eines anderen Projekts abgeschaltet.

| Testbild | Zeigt | Prüft |
|---|---|---|
| Farbe | alle LEDs in Weiß, Rot, Grün, Blau, Gelb, Cyan oder Magenta | Netzteile, Farbtreue |
| Auswahl hervorheben | die im Testfenster gewählten Fixtures (Liste unter den Reglern oder Klick auf eine LED in der Ansicht rechts, Strg+Klick für mehrere) zu 100 % Weiß, der Rest aus | welches Fixture ist welches |
| Laufbalken | ein Balken läuft entlang x, y oder z | Lage und Ausrichtung im Raum |
| Farbreihenfolge | Rot, Grün, Blau, Weiß nacheinander | stimmt die Farbreihenfolge des Patches? Zeigt die Wand etwas anderes als die Vorschau, ist sie falsch eingestellt |
| Lauflicht | ein Lichtpunkt mit Schweif läuft je Fixture in Kabelreihenfolge | Richtung des Kabels, defekte oder vertauschte Abschnitte |

„Nur auf gewählten Fixtures“ beschränkt Farbe, Laufbalken, Farbreihenfolge und Lauflicht auf die
Auswahl; ohne Auswahl leuchtet dann nichts. Die Auswahl fürs Testen ist eine eigene (Liste im Testfenster, Klick in
die Test-Ansicht), unabhängig von der Layout-Liste. „Testmodus beenden“ (oder die Art „Aus“) stellt den
Effekt wieder her. Achtung: Weiß und Farbe leuchten mit voller Helligkeit; vorher prüfen, ob die
Netzteile die ganze Wand auf 100 % tragen.

## Einstellungen

**Bearbeiten → Einstellungen …** (Strg+Komma) öffnet das Fenster mit allem, was zum Rechner und zum Auftritt gehört, nicht
zum Projekt. Die Wahl wird beim Nutzer gespeichert und beim nächsten Start wieder umgesetzt; „OK“ wendet sie sofort an.

- **Netzwerk:** die Karte zum **Senden** (Art-Net, sACN, DDP gehen darüber hinaus; „Automatisch“ überlässt es der
  Routingtabelle des Systems, was bei zwei Anschlüssen oft die falsche Karte ist) und die Karte zum **Empfangen**
  (über sie tritt sACN den Multicast-Gruppen bei; Art-Net-Broadcast und Unicast kommen weiterhin von jeder Karte an).
  Die Liste zeigt die aktiven Karten mit ihrer IPv4-Adresse und zuletzt „Localhost“ (127.0.0.1), um auf demselben Rechner zu testen (Sender und Empfänger im selben Programm oder eine zweite Anwendung). Eine gemerkte Karte, die es gerade nicht gibt (Kabel
  gezogen, neue DHCP-Adresse), bleibt als „(nicht gefunden)“ stehen; das Senden läuft dann automatisch weiter und die
  Statuszeile meldet es.
- **DMX-Eingang:** Art-Net und sACN einzeln einschalten, dazu die Ports (Standard 6454 und 5568).
- **Audio:** die Quelle für die Audio-Nodes (siehe unten).
- **MIDI:** Eingangs- und Ausgangsport eines MIDI-Controllers (zum Beispiel Akai APC mini), jeweils „Aus“ oder ein vom System gemeldeter Port; „Ports neu einlesen“ liest die Liste nach dem Anstecken neu. Darunter steht die zuletzt empfangene Nachricht, damit man sieht, ob das Gerät ankommt. Siehe [MIDI](midi.md).
- **Steuerung:** je Live-Funktion (GO, Live beenden, Master-Helligkeit, Überblendzeit 0–10 s, manuelle Überblendung, Tempo-Tap) eine Zeile mit
  MIDI-Belegung („Lernen“, „Profil“ = zurück zur Belegung des MIDI-Profils) und DMX-Kanal („Lernen“, „Aus“). DMX-Lernen nimmt den
  Kanal, der sich nach dem Drücken am stärksten bewegt; DMX-Tasten lösen aus, wenn der Kanal über 50 % steigt. Master über DMX ist
  dieselbe Einstellung wie auf der Seite DMX-Eingang. Gehört zum Programm, nicht zum Projekt (`midi/liveBindings`). Darunter die
  Quelle der gemeinsamen **Tempo-Uhr** (Tap, fester Wert, Audio-Beat, DMX-Kanal oder MIDI-Clock, siehe [Tempo-Uhr](tempo.md)); im Live-Fenster tippt die Taste
  **TAP** (zeigt das Tempo).

## DMX-Eingang

Einstellungen, Seite **DMX-Eingang**: „Art-Net empfangen“ (UDP 6454) und „sACN empfangen“ (UDP 5568). Beide sind nach der
Installation aus; erst der Schalter öffnet den Port (Windows fragt dann die Firewall). Die Wahl wird
gemerkt. Die Statuszeile zeigt „DMX-Eingang Art-Net + sACN: N Pakete“; enthält das Projekt DMX-Nodes,
der Empfang ist aber aus, steht dort ein Hinweis.

Für sACN tritt das Studio den Multicast-Gruppen genau der Universen bei, die das Projekt liest; Unicast-
Pakete kommen immer an. Ist der Port belegt, bleibt der Empfang aus und eine Meldung nennt den Grund.
Die Nodes selbst: `docs/value-graph.md`, Abschnitt „DMX-Eingang“.

**Master per DMX:** Auf derselben Seite lässt sich ein Kanal (Protokoll, Universe, Kanal 1 bis 512) wählen, der die
Gesamthelligkeit steuert: Wert 0 bis 255 ergibt 0 bis 100 %. Solange Pakete kommen, folgt der Master-Regler in der
Werkzeugleiste dem Pult und ist gesperrt; bleibt das Signal länger als 5 Sekunden weg, hält der Master seinen Wert und der
Regler ist wieder frei. Der Empfang muss für das gewählte Protokoll eingeschaltet sein; bei sACN tritt das Studio der
Multicast-Gruppe des Master-Universe von selbst bei.

**Live-Look per DMX (DMX-Fernsteuerung für Live-Modus, Teil 1):** Auf derselben Seite lässt sich ein zweites Kanalpaar
wählen (Protokoll, Universe, Auswahl-Kanal 1 bis 512, Überblendzeit-Kanal 0 bis 512, 0 = aus), das im **laufenden
Live-Betrieb** zwischen den Looks wechselt — wie an einem Szenen-Wahl-Kanal eines Scheinwerfers. Der Auswahl-Kanal
teilt sich in so viele gleich große Stufen auf, wie das Projekt gerade Looks hat (0 = kein Wechsel; die Zahl der
Stufen passt sich der Look-Zahl an, es gibt also keine feste Tabelle). Ohne Überblendzeit-Kanal gilt die im Look
gespeicherte Zeit; mit Kanal setzt der Wert 0 bis 255 die Zeit auf 0 bis 10 Sekunden. Ausgelöst wird nur bei einem
Wechsel des Werts, nicht auf jedem Frame erneut, damit eine laufende Überblendung nicht ständig von vorn beginnt;
bleibt das Signal länger als 5 Sekunden weg, bleibt der zuletzt gezeigte Look stehen. Wirkt nur, solange der
Live-Betrieb läuft (siehe oben); außerhalb davon passiert nichts.
**Cue-Sprung:** Läuft die Cuelist (Cues → Start), wählt derselbe Auswahl-Kanal stattdessen direkt einen Cue
(Stufen = Zahl der Cues, 0 = kein Wechsel); der Cue behält seine eigene Verzögerung und Überblendzeit, der
Überblendzeit-Kanal gilt dann nicht. Beim Umschalten zwischen Looks und Cuelist übernimmt das Studio den
aktuellen Kanalwert, ohne sofort auszulösen. Auf dem MIDI-Controller feuern die Pads in diesem Modus Cues
(Pad n = Cue n), GO ruft den nächsten Cue auf, und die LEDs zeigen den Cue-Stand (aktueller Cue grün, in
Verzögerung grün blinkend, nächster Cue gelb blinkend, übrige gelb).

**Fenster „DMX-Monitor" (nachträglich freigegebene Erweiterung):** Ansicht → DMX-Monitor (F6) öffnet ein
eigenes, nicht-modales Fenster mit den Reitern „Eingang" und „Ausgang" — nach demselben Muster wie „Stage
Config" (eigenes Fenster statt Dock, lässt sich auf einen zweiten Bildschirm ziehen, bleibt bedienbar,
während die Vorschau im Hauptfenster läuft). Anders als Stage Config schließt der Live-Modus dieses Fenster
nicht, da ein reiner Monitor die Bühne nicht verändert.

**Reiter „Eingang" (Schritt 1 des DMX-Patch/Monitor-Gitters):** zeigt alle 512 Kanäle eines wählbaren
Protokolls und Universe als Gitter (16 Spalten, 32 Zeilen; Zeile *n* beginnt bei Kanal 16·*n*+1). Jede Zelle
zeigt den zuletzt empfangenen Wert (0–255) oder „–“, solange für dieses Universe noch nie ein Paket kam.
Darüber steht, ob das Signal aktiv ist oder vor mehr als 5 Sekunden zuletzt kam (veraltet, Wert bleibt sichtbar
stehen). Aktualisiert sich nur, während der Reiter sichtbar ist (512 Zellen jeden Frame neu zu zeichnen lohnt
nur, solange man hinschaut).

**„Wer hört zu"-Overlay (Schritt 4):** der Tooltip jeder Zelle nennt, wer den Kanal liest — ein Node im Graphen
(z. B. „DMX Channel 2“ oder, falls umbenannt, zusätzlich der eigene Name in Klammern, z. B.
„DMX Channel 2 (Eingangstür)“) oder, ohne eigenen Node, Master-Helligkeit bzw. Live-DMX (Look-Auswahl/
Überblendzeit). Wird bei jedem Bild neu berechnet, solange der Reiter sichtbar ist — ändert sich die Belegung
eines Kanals, während der Monitor offen ist (Umpatchen anderswo, Parameterfenster, Entfernen eines Nodes),
zeigt der Tooltip sofort den aktuellen Stand, ohne dass Protokoll/Universe neu gewählt werden müssen.

**Rechtsklick-Zuordnung (Schritt 3, Eingang):** eine schon belegte Zelle zeigt denselben Text wie der Tooltip,
deaktiviert; eine freie Zelle öffnet ein Menü mit drei Untermenüs (nachträglich freigegebene Erweiterung,
Umbau des bis dahin flachen Menüs):

- **Master:** „Als Masterdimmer-Kanal verwenden” — wirkt wie die gleichnamige Einstellung auf der Seite
  „DMX-Eingang” und wird genauso gespeichert. Keine neue Funktion, nur dieselbe bestehende Zuordnung jetzt
  unter einer eigenen Kategorie.
- **Live Kanal:** „Als Live-Look-Auswahl-Kanal verwenden” bzw. „Als Live-Überblendzeit-Kanal verwenden” —
  ebenfalls keine neue Funktion, dieselben beiden bestehenden Einstellungen aus „DMX-Eingang”, nur umsortiert.
- **Node** (bis 15.11. „DMX Out” genannt — umbenannt, weil ein Node im Graphen selbst „DMX Out” heißen kann
  (`wh.output.dmx`), was zu Verwechslungen führte): listet alle `wh.value.dmx`- und `wh.value.dmxcolor`-Nodes
  des aktuellen Projekts namentlich auf — auch solche, die nur in einem gespeicherten Look stecken statt im
  gerade offenen Hauptgraphen (dort hinter dem Looknamen in Klammern); Klick auf einen Node setzt dessen
  Adresse (Protokoll, Universe, Kanal) auf die angeklickte Zelle — dieselben drei Parameter, die auch das
  Parameterfenster des Nodes zeigt. Enthält das Projekt keinen solchen Node, steht dort nur ein deaktivierter
  Hinweis.

**Zellenfarben (nachträglich freigegebene Erweiterung, erster Teil des 15.11.-Vorschlags „farbig
hinterlegen”):** eine belegte Zelle bekommt automatisch eine Farbe nach Kategorie — Master (Orange), Live
Kanal (Violett) oder Node (Gelb, auch für per „Node” gepatchte Nodes) — eine freie bleibt neutral. Wie
der Tooltip bei jedem Bild neu berechnet, solange der Reiter sichtbar ist. Rechtsklick auf eine
belegte Zelle bietet zusätzlich „Farbe ändern…” an: ein Farbwahl-Dialog überschreibt die Farbe dieser einen
Zelle; die Überschreibung ist rein optisch (kein Projekt- oder Einstellungswert) und geht beim nächsten
Protokoll-/Universe-Wechsel wieder verloren.

**Zellentext:** eine Zelle zeigt immer nur die reine Zahl (0–255) bzw. „–” ohne Belegung. Eine Zeitlang stand
hier zusätzlich der Name der Belegung in einer zweiten Zeile (Node-Name, „Master-Helligkeit”,
„Live-Look-Auswahl” oder „Live-Überblendzeit”) — vom Nutzer wieder zurückgenommen, da ein langer Name die
Zelle nach dem Umbruch mit „…” abschnitt. Der Name steht weiterhin ausschließlich im Tooltip (siehe
„Wer hört zu"-Overlay oben).

**Reiter „Ausgang" (Schritt 2 des DMX-Patch/Monitor-Gitters):** dasselbe Gitter wie der Reiter Eingang, aber
für die zuletzt **gesendeten** Art-Net/sACN-Universen statt der empfangenen — dieselbe Protokoll-/Universe-
Auswahl, dieselbe „aktiv/veraltet"-Anzeige nach 5 Sekunden, dieselbe Sichtbarkeits-Aktualisierung. DDP
erscheint hier nicht, da DDP byteweise statt per Universe adressiert wird und damit kein Universe-Raster hat.

**„Wer hört zu"-Overlay (Ausgang, nachträglich freigegebene Erweiterung):** wie beim Eingang nennt der Tooltip
jeder Zelle, was dort gepatcht ist — ein Fixture (mit Namen) oder ein Bereich des DMX-Kanal-Pools (mit erstem
Pool-Kanal) — und wird ebenso bei jedem Bild neu berechnet, solange der Reiter sichtbar ist.

**Rechtsklick-Zuordnung (Schritt 3, Ausgang):** eine freie Zelle bietet ein Untermenü **Node** *(neu, 15.11.,
vereinheitlichte Node-Adressierung)*: listet alle `wh.output.dmx`- und `wh.output.dmxcolor`-Nodes des
aktuellen Projekts namentlich auf (ebenfalls look-aware, wie beim Reiter Eingang) und patcht beim Anklicken
den internen Pool-Bereich des gewählten Nodes auf die angeklickte Adresse — der Node selbst hat ja keine
eigene Adresse, nur einen Pool-Kanal; die Zuordnung landet als DMX-Kanal-Pool-Patch, genau wie beim Patchen
über die Tabelle auf der Seite Ausgabe. Bewusst getrennt vom gleichnamigen Untermenü des Eingangs-Monitors:
Empfangs- und Sende-Adressraum sind unterschiedliche Dinge, auch bei gleicher Universe-Nummer. Fixtures
laufen ausschließlich über die Fixture-Patch-Tabelle, nie über dieses Untermenü — „Neues Fixture hier
patchen…“ gab es hier früher zusätzlich flach auf der freien Zelle, vom Nutzer wieder entfernt. Enthält das
Projekt keinen passenden Node, steht dort nur ein deaktivierter Hinweis.
Eine schon gepatchte Fixture-Zelle bietet (nachträglich freigegebene Erweiterung, statt nur die Belegung
anzuzeigen) direkt „Fixture-Patch bearbeiten …“ an: das öffnet Stage Config auf der Seite Ausgabe und springt
dort zur passenden Zeile der Fixture-Patch-Tabelle. Eine schon gepatchte DMX-Kanal-Pool-Zelle bietet
stattdessen, wie die freie Zelle, ein Untermenü **Node** mit „Patch bearbeiten (Pool-Kanal N)…“ (springt
ebenso zu Stage Config, zur DMX-Kanal-Pool-Tabelle) und, neu, „Patch aufheben“: entfernt den Patch direkt,
ohne den Umweg über die Tabelle (vom Nutzer gewünscht: „rechtklick -> node -> patch aufheben“) — dieselbe
reine Zahlenanzeige bleibt stehen, der Patch ist danach einfach weg und der interne Pool-Kanal wieder frei.

**Zellenfarben (Ausgang):** wie beim Eingang, nur mit zwei Kategorien — Fixture (Blau) und DMX-Kanal-Pool
(Grün) — und derselben „Farbe ändern…”-Aktion auf einer belegten Zelle.

**Zellentext (Ausgang):** wie beim Eingang zeigt eine Zelle immer nur die reine Zahl bzw. „–”; der Name der
Belegung (bei einem Fixture dessen Name, beim DMX-Kanal-Pool „Pool-Kanal N”, da ein Pool-Eintrag selbst
keinen eigenen Namen hat) steht ausschließlich im Tooltip.

## Audio-Eingang

Einstellungen, Seite **Audio**: *Aus*, *Standardgerät*, ein Gerät aus der Liste oder *WAV-Datei in Schleife*.
Nach der Installation ist der Eingang aus; das Mikrofon öffnet erst die ausdrückliche Wahl. Die Wahl wird
gemerkt (scheitert das Öffnen beim nächsten Start, bleibt der Eingang aus). Die Statuszeile zeigt „Audio:
Quelle, Pegel, BPM“; enthält das Projekt Audio-Nodes, der Eingang ist aber aus, steht dort ein Hinweis.
Die Nodes und die Technik dahinter: [docs/audio.md](audio.md).

Nicht enthalten: Art-Net-Erkennung (ArtPoll/ArtPollReply), das Studio meldet sich also nicht in der
Geräteliste von Pulten an; Pulte müssen die IP-Adresse dieses Rechners direkt oder per Broadcast ansprechen.

## Node-Standardwerte

Einstellungen, Seite **Node-Standardwerte**: Wer Nodes immer wieder mit denselben Werten braucht, stellt sie hier einmal ein.
Links stehen die Node-Typen nach Kategorie (Suchfeld darüber), rechts die Parameter des gewählten Typs mit denselben
Bedienelementen wie im Parameterfenster. Typen mit eigenen Werten sind fett. Das „↺“ in einer Zeile stellt den Wert der
Bibliothek wieder her; ein Wert, der ihm gleicht, zählt nicht als eigener. „Alle Standardwerte zurücksetzen“ leert die ganze Liste.

Ein neu angelegter Node (Palette, Menü, Doppelklick) startet mit diesen Werten. Bestehende Nodes, geladene Projekte und
Looks bleiben unverändert. Die Werte gehören zum Nutzer, nicht zum Projekt: sie werden mit den übrigen Einstellungen auf
dem Rechner gespeichert (`nodeDefaults/<Typ>/<Parameter>`) und wandern nicht mit einer Projektdatei zu anderen.

## Rückgängig und Wiederholen

Menü Bearbeiten, Strg+Z und Strg+Umschalt+Z (Windows auch Strg+Y). Zurückgenommen werden
Parameter, Nodes, Kabel, Ausgang und Lage; bis zu 200 Schritte. Viele Änderungen hintereinander am
selben Regler oder am selben Node (Ziehen) zählen als ein Schritt. Laden leert die Listen,
Speichern nicht. Der Stern im Titel bleibt nach einem Undo stehen, auch wenn der gespeicherte Stand
erreicht ist.

## Noch nicht enthalten

Punktwolken bearbeiten (importieren geht), Fixtures drehen, Layout in der 3D-Ansicht bearbeiten (sie ist nur zum Ansehen), Kopieren/Einfügen von Fixtures. Solches entsteht bis dahin in der Projektdatei (siehe
[Projektdatei](project-format.md)); „Neu laden“ übernimmt Änderungen sofort.

## Wenn das Studio einfriert oder abstürzt

Unter Linux läuft im Studio ein Wächter mit. Steht die Hauptschleife länger als zwei Sekunden, gibt er den
Aufrufstapel des Hauptthreads aus, bei einem Absturz ebenso. Die Ausgabe steht im Terminal (stderr) und in
`~/.cache/WhiteHoleFX/stack.txt`. Wer ein Problem melden will, hängt diese Datei an. Außerdem schreibt das
Studio dort "Hauptschleife stand N ms" und "Shader übersetzt in N ms", wenn ein Schritt auffallend lange
dauert. Mit `WHITEHOLEFX_NO_WATCHDOG=1` lässt sich der Wächter abschalten; `whitehole_studio --hang-test`
prüft ihn (hält den Hauptthread 4 s an).

## Absturzbericht

Stürzt das Studio ab oder reagiert es länger als einige Sekunden nicht, schreibt es einen Bericht:

- **Windows:** nach `%LOCALAPPDATA%\WhiteHoleFX\cache\crash\`: `crash-<Zeit>.txt` (Version, Ausnahme, Aufrufstapel, geladene
  Module, GPU-Adapter, Windows-Version) und `crash-<Zeit>.dmp` (Minidump). Bei einem Stillstand heißen sie `stall-…`
  (das Programm läuft weiter). Beim nächsten Start weist das Studio auf den Bericht hin („Ordner öffnen“). Die
  Funktionsnamen im Bericht lassen sich mit der `.pdb` der Version auflösen; ohne sie stehen dort Modul und Offset.
- **Linux:** der Aufrufstapel steht auf stderr und in `stack.txt` im Cache-Ordner.
- **Ohne Bericht:** Manche Abstürze erreichen den Handler nicht (Schnellabbruch der Laufzeit, beschädigter Heap, Fehler in
  Erweiterungen der Windows-Dialoge). Dafür legt das Studio beim Start `crash\session.txt` (Prozessnummer) an und löscht sie
  beim ordentlichen Beenden. Findet der nächste Start die Datei vor und der Prozess lebt nicht mehr, zeigt es „Unerwartetes
  Ende beim letzten Mal“ mit dem Cache-Ordner. Zwei gleichzeitig laufende Studios stören sich nicht. Selbsttest:
  `whitehole_studio --session-test`.
- **Speichern unter** nutzt den Qt-eigenen Dialog statt des Windows-Dialogs, damit Erweiterungen von Fremdprogrammen nicht
  hineinwirken können.
- Das Speicherabbild enthält Teile des Arbeitsspeichers. Es bleibt auf dem Rechner, bis du es selbst weitergibst.
- Ausschalten: Umgebungsvariable `WHITEHOLEFX_NO_WATCHDOG=1`. Selbsttest: `whitehole_studio --crash-test`.

## Update-Benachrichtigung

**Hilfe → Auf Updates prüfen …** fragt bei GitHub nach dem neuesten Release (`GET https://api.github.com/repos/bsteinmann/WhiteHoleFX/releases/latest`) und vergleicht dessen Versionsnummer mit der installierten. Ist eine neuere Version da, öffnet **Seite öffnen** die Release-Seite im Browser. Das Programm lädt nichts herunter und installiert nichts.

- **Einwilligung:** Beim ersten Start fragt das Programm einmal, ob es beim Start selbst nachsehen darf. Ohne „Ja“ geht nie von allein eine Anfrage hinaus. Die Wahl steht im Menü **Hilfe → Beim Start nach Updates suchen** und lässt sich dort jederzeit ändern. Gespeichert wird sie beim Nutzer (QSettings, Schlüssel `update/autoCheck`).
- **Was gesendet wird:** Programmname und Versionsnummer im User-Agent (`WhiteHoleFX/0.65.0`), dazu, wie bei jedem Netzwerkzugriff, die IP-Adresse. Nichts über Projekte oder Rechner.
- **Beim Start** meldet sich das Programm nur in der Statusleiste und nur, wenn es etwas Neues gibt. Fehler (kein Netz) bleiben dort still; die manuelle Prüfung zeigt sie an.
- **Abschalten für Vorführ- und Testrechner:** Umgebungsvariable `WHITEHOLEFX_NO_UPDATE_CHECK=1` verhindert Frage und Anfrage beim Start. Die Rauchtests (`--grab`) fragen nie.
- **Sicherheit:** Der Link zum Release wird nur geöffnet, wenn er mit `https://github.com/` beginnt. Vorabversionen und Entwürfe werden ignoriert, die Antwort ist auf 1 MiB begrenzt, die Zeitgrenze liegt bei 10 s.

## Programmsymbol und Startbildschirm

- **Symbol:** Das Programm hat dasselbe Symbol (Leuchtring mit sechs blauen Punkten) unter Linux und Windows. Unter Windows steckt es in der `.exe` (Explorer, Taskleiste, Alt-Tab); in beiden Systemen setzt das Studio es zusätzlich als Fenstersymbol. Quelle ist `packaging/linux/whiteholefx.svg`; `python3 scripts/make_icons.py` erzeugt daraus die `.ico` und die eingebetteten PNGs (nur nötig, wenn das Symbol geändert wird).
- **Startbildschirm:** Beim Start zeigt ein kleines Fenster mit Logo, Version und dem aktuellen Schritt („GPU wird vorbereitet …“), bis das Hauptfenster steht. Es folgt der gewählten Sprache. Abschalten: Startoption `--no-splash` oder Umgebungsvariable `WHITEHOLEFX_NO_SPLASH=1`. Die Rauchtests der CI (`--grab` usw.) zeigen ihn nie.

