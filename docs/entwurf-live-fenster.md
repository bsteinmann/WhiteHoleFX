# Entwurf: Live-Modus im eigenen Fenster (3.12.)

Warum es dieses Dokument gibt: Der Nutzer will im laufenden Live-Betrieb Looks bearbeiten und neu anlegen können. Heute
ist Live ein Zustand des Hauptfensters (Editor, Docks, Menü weg, Rückgängig gesperrt), und der Player hat genau einen
aktiven Graphen: im Live-Betrieb den der `LiveDecks`, sonst `project_->graph`. Für den Node-Editor muss die Ausgabe deshalb
heute gestoppt werden.

## 1. Entscheidungen des Nutzers (3.12.)

1. **Ersetzen eines laufenden Looks nach dem Speichern: wählbar im Live-Fenster** (sofort austauschen oder beim nächsten
   Umschalten übernehmen).
2. **Vorschau:** Ist ein Live-Fenster offen, zeigt die Ausgabe (und die Vorschau des Live-Fensters) den Live-Look. Der
   Editor im Hauptfenster zeigt in seiner Vorschau den Effekt, der gerade bearbeitet wird.
3. **F9 bleibt**, und der Vollbild-Live-Modus darf bleiben (für zwei Bildschirme bzw. wie bisher). Das Live-Fenster ist
   zusätzlich nutzbar, kein Ersatz.

## 2. Zielbild

- `LivePanel` (Raster, Master, Blackout, Einstellungen) sitzt in einem eigenen Top-Level-Fenster `LiveWindow`, das man auf
  einen zweiten Bildschirm ziehen oder maximieren kann.
- Das Hauptfenster bleibt im Bearbeiten-Modus: Editor, Parameter, Looks-Dock, Menü, Stage Config, Rückgängig.
- Die Ausgabe (LEDs) zeigt den Live-Graphen, solange das Live-Fenster offen ist; Start/Stopp der Ausgabe bleibt wie bisher
  im Hauptfenster.
- Gespeicherte Looks erreichen die Felder des Live-Rasters über „Look speichern“ (Strg+L). Neue Looks legt man danach im
  Live-Fenster auf ein leeres Feld (das geht heute schon).

## 3. Die technische Kernfrage: zwei Graphen, eine Session

Der Player rechnet pro Session einen Graphen (`activeGraph()`), dazu gibt es ein zweites Vorschau-Ziel
(`Session::selectSecondary`, heute für die geteilte Vorschau der verdeckten Decks). Für den Editor-Look brauchen wir ein
**drittes Ziel**: den Arbeitsgraphen des Editors, der gerechnet und angezeigt, aber **nie** an die Ausgabe gemischt wird.

Gewählte Richtung: eine **Werkbank im Live-Graphen**. `LiveDecks` bekommt einen dritten Slot neben A und B, der eine Kopie
des Editor-Graphen enthält. Sein Ausgang ist nur Vorschau-Ziel, nicht am Mischer verbunden. Der Editor ändert weiter
`project_->graph`; bei jeder Änderung wird die Werkbank neu aufgebaut (derselbe Weg wie `LiveDecks::load`).

Folgen, die man vorher wissen muss:

- Die Knoten der Kopie haben andere IDs als die im Editor. Live-Anzeigen am Node (Wertstreifen, Kanalanzeige) und die
  Auswahl der Vorschau am Node brauchen eine Zuordnung Editor-ID → Werkbank-ID.
- Werte-Knoten (Audio, DMX, MIDI, Tempo) laufen doppelt: einmal im Live-Look, einmal in der Werkbank. Das ist gewollt
  (der Editor soll die Eingaben sehen), kostet aber Rechenzeit. Die gemeinsame Tempo-Uhr (`values::TempoClock`) ist schon
  global und bleibt für beide gleich.
- Zeitkritisch ist der Shader: Jede Änderung am Editor-Graphen übersetzt einen neuen Shader. Das darf die Ausgabe nicht
  anhalten. `graphPending` hält heute die Überblendung an; es muss für die Werkbank getrennt gelten, damit ein Editieren
  keine Live-Überblendung einfriert.

Verworfene Alternative: eine **zweite Session** nur für den Editor. Sauberer getrennt, aber zwei GPU-Pipelines, doppelte
Zielverwaltung und ein zweites Ausgabeziel, das nie senden darf. Für den Bühnenbetrieb zu riskant.

## 4. Stufen (kleine Schritte, je ein Branch und PR)

1. **Live-Fenster (umgesetzt, Branch `feat/live-eigenes-fenster`):** `LivePanel` in ein eigenes `LiveWindow` (Strg+F9 öffnet es, F9 und Fensterkreuz beenden; der Vollbild-Live-Modus
   bleibt unverändert). Anders als zuerst geplant bleibt der Editor in dieser Stufe gesperrt: Der Player gibt im Live-Betrieb
   den Live-Graphen aus, und den Editor-Graphen freizugeben ist Stufe 2. Das Hauptfenster behält nur Menüleiste und Vorschau. Nur Qt, Test über die CI (Rauchtest wie `exerciseLive`).
2. **Player: Live läuft neben dem Editor (umgesetzt).** Alle Editier-Aufrufe melden ihre Änderung über
   `Player::editorChanged` (`player_edit_live.cpp`). Außerhalb des Live-Betriebs setzt das wie bisher die Markierungen für
   `step()`; im Live-Betrieb merkt es sich die Änderung nur (`editorPending()`), damit weder der Live-Graph neu übersetzt
   (die Überblendung hielte an) noch die Session neu aufgebaut wird (die Ausgabe risse ab). `stopLive` übernimmt den
   Editor-Graphen beim ohnehin fälligen Neuaufbau. Dazu: „Look in den Editor laden“ geht auch im Live-Betrieb; „Look
   speichern“ macht dort kein Vorschaubild (die Ausgabe zeigt den Live-Look); die Signal-Anzeige am Node bleibt im
   Live-Betrieb leer (die Node-Nummern der Session gehören zum Live-Graphen). Rückgängig lässt Live-Raster und Look-Liste
   immer in Ruhe und sperrt im Live-Betrieb Schritte, die eine neue Session bräuchten (Stage Config). Die Oberfläche sperrt
   den Editor im Live-Betrieb noch; frei wird er mit Stufe 3, wenn die Vorschau den bearbeiteten Effekt zeigen kann.
   Tests: `tests/runtime/live_edit_test.cpp`.
3. **Werkbank im Live-Graphen (umgesetzt).** `LiveDecks::setWorkbench` (`live_workbench.cpp`) legt eine Kopie des
   Editor-Graphen ohne Kabel zum Mischer in den Live-Graphen; mehrere Output-Nodes werden wie im Editor zusammengefasst,
   `wh.output.dmx`/`dmxcolor` bleiben draußen (sie sendeten sonst mit). Die Session rechnet sie als Zusatzausgang; der
   Platz dafür ist im Live-Betrieb immer reserviert (`SessionOptions::secondaryColors`), damit das Einschalten keinen
   Neuaufbau braucht. Regler wirken sofort (`syncWorkbenchParameters`), Änderungen am Aufbau nach 0,4 s Ruhe und nie
   während einer Überblendung (`Player::advanceWorkbench`); danach verfallen die vorab übersetzten Felder. Signale am
   Node erscheinen über die Zuordnung Editor-Node → Kopie. „Look speichern“ nimmt das Vorschaubild aus der Werkbank.
   Oberfläche: im Live-Fenster bleiben Editor, Parameter, Looks und Rückgängig frei, die Vorschau des Hauptfensters zeigt
   `workbenchImage`, das Live-Fenster oben ein Bild der Ausgabe. „Vorschau teilen“ gibt es dann nicht (ein
   Zusatzausgang). Tests: `tests/runtime/live_workbench_test.cpp`.
4. **Speichern aktualisiert Felder:** „Look speichern“ lädt die Felder mit diesem Look nach. Entscheidung des Nutzers
   (3.12.): ausschließlich beim nächsten Aufruf, keine Umschalt-Option (sicher auf der Bühne). Das ist bereits so
   umgesetzt; der laufende Look wird nie ersetzt.
5. **Doku und Rauchtests** (`docs/studio.md`, `docs/midi.md`, CHANGELOG).

## 5. Entschieden am 3.12. (vorher offen)

- **Vorschau im Hauptfenster ohne geladenen Look:** leer. Der Live-Look erscheint nur im Live-Fenster.
- **Stage Config im Live-Betrieb:** bleibt gesperrt (Änderungen starten die Session neu); später gesondert klären.
- **Rückgängig im Hauptfenster:** bleibt aktiv, wirkt nur auf den Editor-Graphen (`project_->graph`), nie auf das Raster
  oder laufende Looks.
- MIDI/DMX-Belegungen im Live-Fenster bleiben unverändert (gehören zum Auftritt).
