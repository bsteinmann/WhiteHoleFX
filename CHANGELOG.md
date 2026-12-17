# Änderungen

## Unreleased

- **Rauchtest der Patch-Tabelle erkennt eine fehlende Markierung.** Der Test der roten Überschneidungs-Markierung prüfte `background().color().alpha() > 0`; ein nie gesetzter Pinsel hat Alpha 255, die fehlende Markierung wäre also durchgegangen. Jetzt `background().style() != Qt::NoBrush`. Nur Test, nur in der CI prüfbar (Qt).
- **Fix: DMX-Auswahl von Looks und Cues erreicht jetzt jeden Eintrag.** `lookIndexFromDmxValue` teilte die Werte 1..255 in aufgerundete, gleich breite Stufen; bei 30, 40, 50 oder 100 Einträgen (z. B. ein 10×10-Live-Raster) blieben dadurch die letzten 1, 3, 7 bzw. 15 Einträge unerreichbar. Jetzt proportional: Stufe = (Wert − 1) · Anzahl / 255, Wert 255 wählt immer den letzten Eintrag (bis 255 Einträge ist jeder erreichbar). Bei 1, 2, 3, 8, 16, 64 und 128 Einträgen ändert sich nichts. Test in `tests/runtime/live_dmx_test.cpp`.
- **Fix: Auf einer leeren Bühne senden DMX-Ausgangs-Nodes jetzt auch.** Ohne Fixtures brach die Abtast-Stage (`SamplingRenderStage::record`) bei 0 LEDs vor dem Werte-Graphen ab: `wh.output.dmx`/`dmxcolor` und alle anderen CPU-Nodes liefen nicht, die Kanaltabelle blieb leer und es ging kein DMX-Paket über den Kanal-Pool raus (mit einem Fixture kamen dieselben Kanäle sofort). Neu `FieldPass::evaluateValues` wertet bei 0 LEDs nur die CPU-Nodes aus (nichts wird hochgeladen oder gezeichnet). Tests in `tests/runtime/session_empty_stage_dmx_test.cpp` und `tests/executor/sampling_render_stage_test.cpp`.
- **Fix: Eine Änderung ohne Wirkung legt keinen Rückgängig-Schritt mehr an.** Ein Patch mit demselben Wert, „ungepatcht“ auf „ungepatcht“ oder ein Verschieben an dieselbe Stelle setzte bisher „geändert“ (Frage „Änderungen speichern?“ beim Schließen) und legte einen Undo-Schritt an, der beim Zurücknehmen nichts tat. `Player::editProject` vergleicht jetzt bei einem neuen Schritt die gespeicherte Form vor und nach der Änderung; ist sie gleich, bleibt alles wie vorher (kein Undo-Eintrag, kein „geändert“, kein Neuaufbau der Session). Tests in `tests/runtime/player_noop_edit_test.cpp`.
- **Auswahlfelder: ein Integer-Kabel zählt ab 1.** Ein Zähler (Clock-/Beat-/Shot-`count`, Sequencer-`step`, Divide-`position`) an einem Auswahlfeld wie Labyrinth „Mode“, Shapes „Shape“ oder „Space“ traf bisher die falsche Option, weil Auswahlfelder intern 0-basiert sind, die Zähler seit „Zähler ab 1“ aber bei 1 beginnen (die erste Option war nur mit 0 erreichbar, bei zwei Optionen sprang 1→2 nicht um). Jetzt ist am Kabel 1 = erste Option, 2 = zweite …; 0 und weniger bleiben bei der ersten, zu große Werte bei der letzten Option (`convertForParameter`, betrifft 60 Auswahlfelder). Unverändert: gespeicherter Wert und Dropdown (0-basiert, `set mode 1`), ein `Scalar` (z. B. LFO; gerundet, 0-basiert) und ein am Kabel skalierter Integer. `--describe-node` weist bei „Auswahl“ darauf hin. Bestehende Projekte mit einem Integer-Kabel an einem Auswahlfeld verschieben sich um eine Option. Test in `tests/graph/parameter_resolve_test.cpp`, Doku `docs/value-graph.md`.
- **Alle Zähler-Ausgänge beginnen bei 1 (Änderung gegenüber bisher).** Bisher war die Zählung uneinheitlich: Clock und Beat (`wh.value.tempo`) zählten `count` ohne `countUntil` ab 0, mit `countUntil` ab 1; der Sequencer gab `step` 0-basiert aus, obwohl seine Regler „Step 1…8“ und `trig1…8`/`on1…8` 1-basiert sind. Jetzt: Clock und Beat zählen `count` immer ab 1 (der erste Beat ist 1, mit und ohne `countUntil`), Sequencer-`step` ist 1…`steps`. Unverändert: Shot (`count`, `run`) und Divide (`position`) zeigen 0 für „noch nichts passiert“, danach 1, 2, …; Pong-Spielstände zählen ab 0. **Achtung bestehende Projekte:** Compare/Map/Math-Nodes, die `step` oder Clock-/Beat-`count` ohne `countUntil` auslesen, sehen jetzt einen um 1 höheren Wert (Compare „Equal 2“ auf `step` meint nun den zweiten statt den dritten Schritt); die Beispielprojekte lesen diese Ausgänge nicht. Parameter wie `every`, `steps`, `repeats`, `count` waren schon 1-basiert, `offset` bleibt 0-basiert (Verschiebung). Tests (Sequencer, Clock, Beat, Divide), Doku `docs/value-graph.md`, `docs/tempo.md`.
- **Fix: Nach dem Entfernen aller Fixtures blieb das letzte in der Vorschau stehen.** Die Meldung „Noch keine Fixtures auf der Bühne“ wurde nur über das alte Bild gezeichnet. `PreviewWidget::setMessage` verwirft jetzt bei einer Meldung das Bild; `StageView::renderNow` löscht zusätzlich Kabelwege und gewählte LED, und der neue `PreviewController::imageLost()` nimmt Auswahl- und Ziehrahmen des letzten Bildes weg. Gilt für alle Fehler beim Bildaufbau (kein Bild ist besser als ein veraltetes). Nur in der CI prüfbar (Qt).
- **CI: Pillow-Warnung im Text-Pixel-Test beseitigt.** `scripts/check_text_pixels.py` nutzte `Image.getdata()`, das Pillow als veraltet meldet (Entfernung in Pillow 14); jetzt `get_flattened_data()` mit Rückfall auf `getdata()` für ältere Pillow-Versionen. Keine Änderung am Prüfergebnis.
- **Warnung bei Überschneidung im Patch – ein falscher Patch bleibt möglich.** Zwei Fixtures mit gleicher Adresse oder teilweise überdeckten Kanälen (auch durch Überlauf ins nächste Universe) wurden bisher mit „Zwei Fixtures belegen dieselben Kanäle“ abgelehnt. Jetzt wird der Patch gesetzt und gesendet (das spätere Fixture überschreibt das frühere), und das Studio warnt: Stage Config → Ausgabe hinterlegt Name und Adressraum der betroffenen Zeilen rot (Tooltip nennt Partner, Universe und Kanäle) und zeigt über der Tabelle eine Warnzeile. Neu `output::findPatchConflicts` und `Player::patchConflicts()`. Selbst gewählt: „dieselbe Adresse“ heißt Kanalüberschneidung auf demselben Ziel/Protokoll/Universe; Überschneidungen mit dem DMX-Kanal-Pool bleiben Fehler, DDP kennt keine Universes. Tests (Plan, Konflikt-Erkennung, Player, Session), Rauchtest der Patch-Tabelle (nur in der CI prüfbar), Doku `docs/output.md`, Übersetzungen en/fr/es/uk.
- **Null Fixtures und null Controller sind erlaubt (leere Bühne).** Bisher ließ sich das letzte Fixture nicht entfernen („Das Projekt enthält kein Fixture“), das letzte gepatchte Fixture nicht auf „Nicht senden“ stellen („Kein Fixture ist gepatcht“) und das letzte Ziel nicht löschen, solange ein Patch darauf zeigte. Jetzt darf ein Projekt keine Fixtures, keinen Patch und keinen Controller haben: `Layout::bake` liefert dann eine Karte ohne LEDs, `buildOutput` baut eine Ausgabe ohne Pakete, `Session::create` legt für die GPU nur einen Platzhalterpuffer an (die Stage überspringt jeden Frame, `ColorTap` fasst bei 0 LEDs keine Farben an), Speichern/Laden und wieder Hinzufügen gehen. Die Vorschau meldet statt eines Bildes „Noch keine Fixtures auf der Bühne (Stage Config → Fixtures → Neu)“. „Fixture hinzufügen“ ersetzt die Vorlage jetzt auch bei „Nicht senden“ ohne Patch. Selbst gewählt: Ein Patch braucht weiterhin ein Ziel, auf das er zeigt (kein Controller geht erst ohne Patch); DMX-Kanal-Pool-Einträge ohne Controller werden wie bisher von `OutputPipeline::create` geprüft. Tests (Layout, Session, Player: leere Bühne, Speichern/Laden, wieder Fixture anlegen), Doku `docs/output.md`; die Qt-Seite ist nur in der CI prüfbar.
- **Fix: Haken „Senden“ und neue Fixtures gingen nicht mehr, wenn die Adressen fortlaufend über Universes liefen.** `Player::suggestPatch` nahm als Vorschlag „Universe hinter dem höchsten belegten, Kanal 1“. Läuft ein Fixture (z. B. 4 × 9×14 mit fortlaufenden Adressen) in das nächste Universe über, lag der Vorschlag mitten in diesem Überlauf und wurde mit „Zwei Fixtures belegen dieselben Kanäle“ abgelehnt: der Haken sprang zurück, „Fixture hinzufügen“ schlug fehl. Jetzt sucht `suggestPatch` den ersten wirklich freien Platz (Universe und Kanal, über `fitChannel`); der Dialog „Fixture hinzufügen“ zeigt „Universe %1 ab Kanal %2“. Test in `tests/runtime/player_layout_test.cpp`, Übersetzungen en/fr/es/uk.
- **Cuelist: Anlern-Knöpfe für GO, GO − und den Fader (MIDI und DMX).** Unter dem Fader im Cuelist-Dock steht jetzt die Zeile „Steuerung belegen“ mit je einem *Lernen*-Knopf für GO, GO − und den Fader (`CuePanel::setLearning`, neue Datei `cue_panel_learn.cpp`; es sind dieselben Knöpfe wie im Live-Fenster, `makeLiveLearnButton`). Knopf drücken, Taste am MIDI-Controller anschlagen, Regler bewegen oder einen DMX-Kanal bewegen: das Hauptfenster schreibt es über `learnLiveControl` in dieselbe Belegung (`LiveBindings`) wie Live-Fenster und Reiter „Steuerung“ (GO → `go`, GO − → `back`, Fader → `crossfade`, der Cue-Fader bei laufender Cuelist). Tipps an Beschriftung und Knopf nennen die aktuelle Belegung (`MainWindow::applyCueLearnHints` in `main_window_cue_learn.cpp`, aktualisiert mit jeder Änderung der Belegung), „Noch nicht belegt“ sonst. Selbst gewählt: Die Zeile steht nur im Dock, nicht im Cuelist-Fenster (das soll im Auftritt ruhig bleiben), und der Fader lernt einen Regler (CC) bzw. DMX-Kanal. Rauchtest `exerciseCueLearn` (Hinweise, Lernen einer angeschlagenen Taste, Abbrechen; nur in der CI prüfbar), Doku `docs/studio.md`, Übersetzungen en/fr/es/uk.
- **Cuelist: Auslöser per Rechtsklick wählen, Klick öffnet nicht mehr den Dialog.** Ein Klick auf den Auslöser eines Cues öffnete bisher sofort das Bearbeiten-Fenster; das entfällt (`CuePanel::clickCell`). Stattdessen zeigt das Kontextmenü auf der Auslöser-Spalte (`CuePanel::buildContextMenu`) die fünf Auslöser GO, Zeit, Taste, DMX-Kanal und Audio-Beat direkt zur Auswahl, der aktuelle ist angehakt; die Wahl setzt nur den Auslöser (`CuePanel::setTrigger`), Wartezeit, Taste und DMX-Werte bleiben. Nur „Taste“ ohne gespeicherte Taste fragt sie im Dialog ab, weil der Auslöser sonst ungültig wäre. *Auslöser bearbeiten …* und *Als nächsten Cue setzen* bleiben im Menü, auf allen anderen Spalten ist es unverändert. Tipp an der Zelle erklärt es. Rauchtest `exerciseCueTriggers` (nur in der CI prüfbar), Doku `docs/studio.md`, Übersetzungen en/fr/es/uk.
- **Cuelist: eigenes Fenster mit Ausgabe und nächstem Cue, Mini-Bild je Cue.** Ansicht → *Cuelist-Fenster* (Strg+F10, `CueWindow`, neue Dateien `cue_window.hpp/cpp`, `main_window_cue_window.cpp`): oben links die Ausgabe, rechts der nächste Cue, darunter die Tabelle (zieht aus dem Dock ins Fenster und beim Schließen zurück; GO und GO − gelten auch mit Fokus im Fenster). Der nächste Cue läuft **lebendig**: bei offenem Fenster lädt der Player ihn im verdeckten Deck vor (`Player::setCuePreview`, neue Datei `player_cue_preview.cpp`; Leerlauf-Vorladen nur bei Ruhe, ein Mal je nächstem Cue, GO löst ohne neues Laden aus); wo das nicht geht (Cuelist läuft nicht, Live-Fenster belegt das zweite Bild), zeigt es das Vorschaubild des Looks (`Player::cueThumbnail`). Das Fenster schaltet die geteilte Vorschau des Players auch bei ausgeschaltetem Haken im Live-Panel ein (`MainWindow::updateSplitPreview`; das Hauptfenster teilt nur nach dem Haken). **Mini-Bild je Zeile:** die Look-Spalte der Cue-Tabelle zeigt das Standbild des Looks (64 × 36, wie der Look-Knopf; `CuePanel::refreshThumbnails` zieht nach dem Speichern eines Looks nach); gemeinsamer Helfer `look_thumbnail.hpp/cpp` (auch vom Live-Raster genutzt). Tests `tests/runtime/cue_preview_test.cpp`, Rauchtest `exerciseCueWindow` (nur in der CI prüfbar), Doku `docs/studio.md`, `docs/entwurf-cuelist.md` (Schritt 5 und 6 von 6, Abschnitt 7), Übersetzungen en/fr/es/uk.
- **Cuelist: GO, GO − und der Fader lassen sich auf MIDI, DMX und Tasten lernen.** Neu die Live-Funktion **GO − (Cue zurück)** (`LiveFunction::Back`): eine Taste auf einem MIDI-Controller oder DMX-Kanal, die bei laufender Cuelist einen Cue zurückgeht (mit der Fadezeit des Ziel-Cues); ihre LED leuchtet, solange es einen Cue davor gibt. Die **manuelle Überblendung** ist bei laufender Cuelist der **Cue-Fader** (`Player::cueFader`, Pult-Fader von 0 auf 100 %); ohne Cuelist blendet sie weiter die Looks von Hand. Die Reglerstellung wird auch vor dem Start der Cuelist gemerkt, ein schon oben stehender Regler muss erst zurück auf 0. Der Schieber im Cue-Panel folgt dem Fader. **Tasten des Rechners:** Im Reiter „Steuerung“ (Abschnitt „Tastatur“) lässt sich für GO (Standard Leertaste) und GO − (Standard keine) je eine Taste lernen (`cues/goKey`, `cues/backKey`; neu `key_learn_button.hpp/cpp`, `LivePanel::setCueKeys`); „Tasten“ als Tasten des Computers ist eine Annahme. Neue Datei `tests/runtime/cue_controls_test.cpp`, Rauchtests `exerciseMidiLive`/`exerciseCues`/`exerciseSettings`, Doku `docs/midi.md`, `docs/studio.md`, `docs/entwurf-cuelist.md` (Schritt 4 von 6), Übersetzungen en/fr/es/uk.
- **Cuelist: manueller Fader (Pult-Fader von 0 auf 100 %).** Der Regler „Fader“ im Cue-Panel blendet von Hand vom aktuellen zum nächsten Cue (ohne dessen Delay); bei 100 % ist er aktuell, danach muss der Fader erst zurück auf 0 („Fader ↓ 0“), ebenso wenn er beim Start oder nach einem anderen Auslöser hoch steht. Zurück auf 0 vor dem Ende lässt den aktuellen Cue stehen. GO während der Überblendung übergibt an die Uhr (Rest der Fadezeit des Cues). Zeit-, Beat- und DMX-Auslöser warten, solange von Hand geblendet wird; während eines Zeit-Fades oder Delays wirkt der Fader nicht. `Player::cueFader` (neue Datei `player_cue_fader.cpp`), `CueRunner::beginManual/cancelManual/completeManual/takeOverManual`, `CueRunnerStatus::manual`; nutzt die vorhandene manuelle Überblendung der Live-Decks. Tests in `cue_runner_test.cpp` und `player_cues_test.cpp`, Rauchtest `exerciseCues`; Schritt 3 von 6 in `docs/entwurf-cuelist.md`.
- **Cuelist: bei laufender Cuelist bearbeiten, per Ziehen umsortieren, Cue vormerken, GO −.** Die Sperren in der Cue-Liste sind weg: Hinzufügen, Löschen, Pfeile, Bearbeiten und Ziehen an der Nummer gehen auch im Ablauf. `Player::setCues(cues, origin)` und `CueRunner::replace` führen aktuellen, wartenden und vorgemerkten Cue mit ihrem Cue mit (neue Cues `-1`); wird der aktuelle Cue gelöscht, gilt der davor erhaltene als aktuell und der Nachfolger der Lücke als nächster. Änderungen gelten ab dem nächsten Auslösen. Ein Klick in ein Feld der Liste öffnet seinen Editor (Name, Look, Delay, Fade, Notiz; Auslöser: Dialog). **Springen nur in zwei Schritten (vom Nutzer so gewählt):** `CueRunner::setNext` / „Als Nächsten“ (Knopf oder Rechtsklick), dann GO; der Doppelklick löst nichts mehr aus. **GO −** (`CueRunner::goBack`, `Player::cueBack`) löst den Cue davor mit dessen eigenem Delay und Fade aus. Neue Dateien `cue_table.hpp/cpp`, `cue_panel_edit.cpp`; Tests in `tests/runtime/cue_runner_test.cpp` und `player_cues_test.cpp`, Rauchtest `exerciseCues`; Entwurf `docs/entwurf-cuelist.md` (Schritt 1 und 2 von 6).
- **Alte Shows mit entfernten Nodes lassen sich wieder laden (Umwandeln + Überspringen, mit Meldung).** Seit der Audio-Zusammenlegung brach das Laden mit „Unbekannter Node-Typ: wh.value.audioband“ ab. Der Parser schreibt jetzt vor dem Lesen um: **Audio Band** → Audio Analyzer (`measure` = Frequenzbereich, Ausgang `value` → `level`), **Audio Waveform** → Audio Signal (`gain` → `waveGain`), **Audio Trigger** (`onset`) und **Beat** → Audio Analyzer (Beat mit `band` = Beat); Kabel, Parameter und Gruppenmitgliedschaft bleiben erhalten, auch in Looks. Nodes ohne Nachfolger (z. B. Tap Tempo, jeder andere unbekannte Typ) werden samt ihren Kabeln weggelassen. Danach zeigt das Studio eine Liste, was angepasst wurde („Alte Datei angepasst“); gespeichert wird die angepasste Fassung. Die Hinweise „lassen sich nicht mehr laden“ in den beiden Einträgen darunter gelten damit nicht mehr. Neue Dateien `project_legacy.hpp/cpp`, `Player::loadNotes()`; Tests `tests/project/project_legacy_test.cpp`; Doku `docs/project-format.md`.
- **Ein einzelner waagrechter Strip liegt jetzt in der Mitte der Leinwand (y = 0,5) statt am unteren Rand (y = 0).** Hat das Layout in einer Richtung keine Ausdehnung (ein Strip allein, ein senkrechter Strip in x), setzt es diese Achse auf 0,5 statt 0. Vorher sah ein Effekt auf einem Strip nur die unterste Höhe (Verlauf: nur die untere Farbe, Audio Bars: voller oder leerer Balken) und sprang, sobald ein zweites Fixture die Achse aufspannte. **Hinweis:** Shows, die nur aus einem flachen Strip bestehen, sehen dadurch anders aus (vom Nutzer entschieden). Die z-Achse flacher Layouts bleibt bei 0. Test in `tests/mapping/layout_test.cpp`.
- **Projektdateien mit UTF-8-BOM ließen sich nicht öffnen.** Speichert ein Windows-Editor (Notepad) eine `.whfx` mit Byte-Order-Mark, lehnte der Leser sie mit „Die Datei muss mit „whitehole-project 1“ beginnen“ ab; der Parser überspringt das BOM jetzt (CRLF ging schon). Test in `tests/runtime/preview_after_fixture_test.cpp`.
- **Fixture umbenennen, dann Rückgängig: Looks verloren das Fixture.** Das Umbenennen zog die Ziele der Output-Nodes in allen Looks mit, das Rückgängig aber nur das Projekt (Looks gehören nicht zum Verlauf): die Looks zeigten danach auf einen Namen, den es nicht mehr gab, und folgten dem Fixture nicht mehr, wenn es verschoben wurde. Rückgängig und Wiederholen ziehen die Look-Ziele jetzt mit dem Namen. Test in `tests/runtime/player_targets_test.cpp`.
- **Auto-Count: Löschen des speisenden Nodes führt `count` jetzt nach.** Beim Trennen eines Kabels passte sich `count` (Color Ramp, Color Map, DMX Out) an den höchsten noch angeschlossenen Eingang an, beim Löschen des Nodes dahinter nicht (blieb auf dem alten Wert, bis man ein Kabel neu zog). Beides verhält sich jetzt gleich; ohne verbleibendes Kabel bleibt der Wert wie bisher stehen. Test in `tests/runtime/auto_count_test.cpp`.
- **Vorschau-Meldung „Die Zahl der Farben passt nicht zur LED-Karte“ blieb stehen; Rückgängig verlor Cues.** (1) Direkt nach einem neuen Fixture (und nach Rückgängig) war die LED-Karte schon neu, die Session-Farben noch nicht: `Player::previewInputs` zeigt in dem Moment Schwarz statt eines Fehlers, und das Studio löscht eine frühere Meldung, sobald wieder ein Bild da ist (bisher blieb sie bis zum nächsten Laden stehen). (2) **Rückgängig/Wiederholen** stellten die Cues aus dem alten Stand wieder her, obwohl die Look-Liste (zu der sie gehören) unberührt bleibt: Cues nach dem Rückgängig-Punkt verschwanden, und nach „Look umbenennen“ + Rückgängig zeigte ein Cue auf einen nicht mehr vorhandenen Look, die gespeicherte Datei war dann unlesbar („Der Look … ist nicht in der Datei“). Die Cues gehören jetzt wie Looks und Live-Raster nicht mehr zum Verlauf. Tests in `tests/runtime/preview_after_fixture_test.cpp`.
- **CI: Actions auf Node 24 umgestellt.** `actions/cache` von v4 auf v5 und `actions/upload-artifact` von v4 auf v7 (`ci.yml` und die Composite-Actions `ccache`, `wgpu-native`); beide liefen noch auf Node 20, das GitHub von den Runnern entfernt hat (Warnung „Node.js 20 is deprecated“). `actions/checkout@v5` war schon auf Node 24. Keine Änderung am Programm.
- **Gruppen: Das Parameterfenster zeigt die nach außen geführten Eingänge, nicht mehr alle Parameter.** Das hier zuvor eingeführte „zeige alles, wenn nichts angehakt ist“ war ein Missverständnis und ist ersetzt. Im Dialog „Gruppe bearbeiten“ gibt es bei Eingängen, die zugleich ein Parameter sind, eine neue Spalte **„In der Parameterliste“**: Haken gesetzt = der Regler erscheint im Fenster „Parameter“, solange die Gruppe zugeklappt ist (Vorgabe: dieselben Eingänge, die auf der Kachel stehen). Ausdrücklich gewählte Regler gelten wie bisher; sind gar keine gewählt, zeigt die Kachel die Regler ihrer herausgeführten Eingänge (Beschriftung wie auf der Kachel), Ausgänge und nicht herausgeführte Parameter nie. Tests in `tests/runtime/player_groups_test.cpp`, Rauchtest `exerciseGroupDialog` (nur in der CI prüfbar), Übersetzungen en/fr/es/uk.
- **Count folgt den angeschlossenen Eingängen; Count überall ab 1.** Bei **Color Ramp**, **Color Map** und **DMX Out** setzt sich `count` beim Verbinden und Trennen von `color1`…/`ch1`… automatisch auf den höchsten angeschlossenen Eingang (mindestens 1; ohne Kabel bleibt der Handwert, danach überschreibbar). **Color Map** geht jetzt ab 1 Farbe (vorher ab 2; `count` 1 färbt alles in `color1`). Neu `auto_count.cpp` im Player (`syncAutoCount`), Tests in `tests/runtime/auto_count_test.cpp`.
- **Hue shift (Color Adjust, Color) ließ sich nicht sinnvoll verstellen.** Der Parameter ist in Umläufen angegeben (1 = einmal rum = gleiche Farbe), hatte aber keinen Bereich: Im Studio gab es keinen Schieberegler, und die Pfeiltasten sprangen um 1,0, also immer genau eine volle Drehung, sodass sich nichts änderte. Parameter mit „(turns)“ im Namen springen jetzt in Schritten von 0,05; Wert eintippen (z. B. 0,33 für Rot → Grün) ging schon immer. Der Shader selbst war in Ordnung.
- **Vorschau: „Die Zahl der Farben passt nicht zur LED-Karte“ nach dem Hinzufügen von Fixtures behoben.** Im Live-Betrieb merkte sich der Player eine Änderung am Layout (neues, verschobenes oder umgepatchtes Fixture) nur und baute die Session nicht neu auf; ihre Farben hatten dann dauerhaft eine andere Länge als die LED-Karte, die 2D-Vorschau blieb leer oder zeigte nur Teile des Bildes. `Player::editProject` löst jetzt in jedem Fall einen Neuaufbau aus; der Live-Betrieb läuft danach weiter. Test: `tests/runtime/preview_after_fixture_test.cpp`.
- **Sound-Nodes aufgeräumt (harter Schnitt, alte Projekte mit diesen Nodes lassen sich nicht mehr laden).** **Beat** (`wh.value.beat`) ist im **Audio Trigger** (`wh.value.onset`) aufgegangen: Quelle `band` = *Beat* (Mindeststärke `threshold`, `manualBpm`, `globalTempo`); `phase` und `bpm` liefert der Node jetzt bei jeder Quelle (aus dem erkannten Tempo), `present` bei *Beat* mit `globalTempo` immer wahr. Aus `wh.value.beat` wird `wh.value.onset` mit `set band 4`. **Tap Tempo** (`wh.value.tap`) ist entfernt; den Tipp-Takt macht der Node **Tempo** mit der Quelle *Eigenes Tempo*. **Audio Level** hat jetzt wie die anderen Audio-Nodes einen Spektrum-Anzeigestreifen. **Namen vereinheitlicht** (nur die Anzeigenamen, die Typen bleiben): Spectrum Bars → *Audio Bars*, Oscilloscope → *Audio Scope*, Hit Flash → *Audio Flash*, Shockwave → *Audio Shockwave*; alle Audio-Nodes heißen jetzt „Audio …“. Beispiele, Doku und Übersetzungen angepasst.
- **Node-Editor zeigt den Wert als Zahl: am Ausgang und an jedem Eingang mit Kabel.** Bisher gab es nur einen Pegelbalken unter dem Namen des Ausgangs, der genaue Wert (zum Beispiel der Zähler „Count“ von Clock, Tempo und Shot) war nicht zu lesen. Jetzt steht die Zahl auf kleinem dunklem Grund vor dem Namen des Ausgangs: ganze Zahlen ohne Komma, Schalter als 0/1, Kommazahlen mit zwei Stellen (und nur etwa achtmal je Sekunde erneuert, sonst flimmern sie); Trigger, Farben und Spektren bekommen keine Zahl. Neu: Eingänge zeigen, was durch ihr Kabel hereinkommt (Balken und Zahl wie am Ausgang am anderen Ende); Eingänge ohne Kabel und Bild-Eingänge bleiben leer. Bleibt neben einem langen Portnamen kein Platz, entfällt die Zahl. Technik: `LiveDisplay` trägt `number`/`style`, `NodeEditor::feedLiveInputs()` gibt die Anzeige ans Kabelende weiter, `drawPortLive` zeichnet auch Eingänge. Rauchtest `exerciseLiveNumbers` (nur in der CI prüfbar), Doku `docs/studio.md`.
- **Node-Editor: Beim Kabelziehen werden keine Anschlüsse mehr hervorgehoben, die einen Zyklus schließen würden.** Bisher leuchteten auch Ports an Nodes auf, die in der Kette vor dem Startnode liegen (Ausgang zurück in einen früheren Eingang); beim Loslassen lehnte der Graph das Kabel dann doch ab. Jetzt bleiben diese Nodes abgedunkelt, die Anzeige entspricht der Regel des Graphen (`graph::isReachable`). Gruppenkacheln sind ausgenommen, dort entscheidet weiter der Graph beim Loslassen.
- **Audio-Nodes auf zwei zusammengefasst (harter Schnitt, alte Projekte mit den entfernten Nodes lassen sich nicht mehr laden), jetzt in der Kategorie „Input“.** **Audio Analyzer** (`wh.value.audiolevel`) vereint Audio Level, Audio Band und Audio Trigger: `measure` wählt zwischen ganzem Signal (RMS) und einem Frequenzbereich (`from`/`to`), dazu immer die Trigger-Ausgänge (`beat`, `pulse`, `strength`, `age`, `phase`, `bpm`) mit `band` = Kick, Snare, Hi-Hat, eigener Bereich oder Beat. **Audio Signal** (`wh.value.audiospectrum`) vereint Audio Spectrum und Audio Waveform: Ausgänge `spectrum` und `wave`; der Wellen-Verstärkungsregler heißt jetzt `waveGain`. Entfernt: `wh.value.audioband`, `wh.value.audiowave`, `wh.value.onset`; Beispiele (`audio`, `techno`, `oszilloskop`), Tests, Doku und Übersetzungen sind angepasst. Die Anzeige-Nodes Audio Bars, Audio Scope, Audio Flash und Audio Shockwave bleiben in „Audio“. Tests in `tests/audio/audio_merged_nodes_test.cpp`, Doku `docs/audio.md`.
- **Neuer Parameter „Count until“ (`countUntil`) an Clock, Tempo und Shot:** Der Ausgang `count` wuchs bisher ohne Grenze und war ab einer gewissen Größe zum Schalten nicht mehr brauchbar. Mit `countUntil` = N (> 0) läuft er 1 … N und beginnt dann wieder bei 1 (z. B. 4 für „der wievielte Beat im Takt“; beim Shot bleibt er vor dem ersten Trigger 0); 0 (Vorgabe) verhält sich wie bisher (ab 0, unbegrenzt). Nur der Ausgang wird begrenzt, interne Zähler und der Wechselausgang `flip` des Shots laufen unverändert weiter. Tests in `sequence_nodes_test.cpp` und `tempo_node_test.cpp`.
- **Neuer Node Mesh (`wh.generator.mesh`): 3D-Modelle aus OBJ oder STL.** Auf einem LED-Würfel als Hülle oder Volumen, auf einer flachen Matrix als schattierte Ansicht von vorn (Sphere Tracing); Füllung aus einer Farbe oder vom Eingang „Fill“, an der 3D-Stelle abgefragt; Größe, Lage, Drehung um drei Achsen, fortlaufendes Drehen. Ohne Datei ein eingebauter Würfel. „Datei laden …“ übernimmt das Modell als OBJ-Text ins Projekt (STL wird umgewandelt, `geometry::writeObj`). Technik: Feldshader haben einen neuen Speicherpuffer `wh_assets` (Binding 2, `CompiledField::assets`, vom FieldPass beim Strukturwechsel hochgeladen, `field_pass_assets.cpp`); der Platzhalter `@mesh` legt das Distanzfeld dort ab (`mesh_bindings.cpp`). Tests `tests/nodes/mesh_node_test.cpp`, GPU-Tests `tests/gpu_device/mesh_on_device_test.cpp` (nur CI).
- **Neuer Node SVG Shape (`wh.generator.svgshape`):** eine einfache Form aus einer SVG-Datei (Zahnrad, Logo), als Fläche oder Kontur, gefüllt mit einer Farbe oder vom neuen Eingang „Fill“ (jeder Generator); Größe, Position, Drehung, fortlaufendes Drehen und weicher Rand einstellbar. Ohne Datei zeigt er ein eingebautes Zahnrad. Die Datei wird im Parameterfenster mit „Datei laden …“ gewählt und ihr Inhalt ins Projekt übernommen (neu: `ParameterDescriptor::fileFilter`, Bedienelement `parameter_file_editor.cpp`). Der Feldcompiler schreibt die Umrisse als Strecken in den Shader (neue Platzhalter `@shape`/`@shapelen`, `shape_bindings.cpp`); der Abstand zum Rand wird im Shader genau gerechnet. Tests `tests/nodes/svg_shape_node_test.cpp`; Darstellung auf der GPU nur in der CI geprüft. Entwurf: `docs/entwurf-3d-und-vektor.md` (Stufe 1).
- **`wh_geometry`: SVG-Leser und 2D-Distanzfeld (Grundlage für den Node SVG-Form, noch ohne Node).** Eigener kleiner Leser statt nanosvg (Fremdquelle war hier nicht erreichbar, und er bleibt Qt- und abhängigkeitsfrei): Pfade (M L H V C S Q T A Z, absolut und relativ), rect, circle, ellipse, polygon/polyline, `g` mit `transform`, Ebenen aus den IDs. Nicht unterstützt: Verläufe, Filter, Text, Masken, Beschneidung. Das Feld nutzt die gerade-ungerade-Regel (Löcher bleiben Löcher) und trägt je Zelle die Ebene des nächsten Umrisses. Tests `tests/geometry/svg_shape_test.cpp`.
- **Output-Node: richtiger Ein/Aus-Schalter statt „Überbrücken“.** Der Schalter im Kopf des Outputs reichte bisher `source` unverändert durch, das Bild lief trotz „aus“ weiter. Jetzt hat der Output den Parameter **`active`** (Haken, Vorgabe an, als Eingang modulierbar, z. B. per Trigger oder DMX/MIDI-Wert); der Kopf-Schalter (Taste B, Menü „Ausschalten/Einschalten“) setzt genau diesen. Ein ausgeschalteter Output steuert nichts bei, `behind` läuft unverändert durch (ohne `behind` bleiben die LEDs dunkel). Der Output zeigt dafür das Ein/Aus-Symbol; **alle anderen Nodes bekommen für „Überbrücken“ ein eigenes Symbol** (Umleitung um ein Kästchen), damit es nicht mehr wie ein Ein/Aus-Schalter aussieht. Ältere Dateien mit `bypass` an einem Output laden als ausgeschaltet (`active` aus). Tests in `tests/runtime/node_bypass_test.cpp` (Rauchtest der Kachel nur in der CI prüfbar), Doku `docs/field-nodes.md`, `docs/studio.md`, Übersetzungen en/fr/es/uk.
- **Neue Bibliothek `wh_geometry` (Grundlage für 3D-Modelle und SVG-Formen, noch ohne Node):** liest OBJ (Gruppen als Teile, Vierecke werden zerlegt, negative Indizes) und STL (binär und ASCII) und rechnet ein Netz in ein vorzeichenbehaftetes Distanzfeld mit Gruppen-Nummer je Zelle um (BVH, Vorzeichen per Zeilenparität). Offene Netze werden gemeldet, wenn die Lücke in x-Richtung liegt (`DistanceField::closed`). Tests in `tests/geometry/`.
- **DMX-Monitor: „Farbe ändern …“ sperrt das Fenster nicht mehr.** Der Farbdialog war ein modaler Aufruf (`QColorDialog::getColor`) mit dem nativen Windows-Dialog; tauchte er hinter dem Monitor auf, ließ sich das Fenster nicht mehr schließen. Jetzt ein nicht-modaler Qt-Dialog, der am Fenster hängt und mit ihm schließt (`pickDmxCellColor`, Eingang und Ausgang); Rauchtest im Eingangs-Monitor ergänzt.
- **Live-Raster: Felder in frei wählbaren Farben.** Rechtsklick auf ein Feld → „Farbe“ (acht Farben oder Standard). Die Fläche trägt die gewählte Farbe, der Rand zeigt den Zustand (grün läuft, gelb blendet ein, orange bereit); der rote Flash-Rahmen entfällt, ein Flash-Feld ohne gewählte Farbe bleibt dunkelrot. Gespeichert je Feld als `cell … color <Name>` (`LiveCell::color`, `kLiveCellColors`); ältere Dateien ohne Farbe laden unverändert. Tests in `tests/project/live_grid_test.cpp`, `tests/runtime/live_grid_test.cpp` und dem Live-Rauchtest (nur in der CI).
- **Jeden N-ten Treffer auswerten: neuer Node Divide und Sequencer-Parameter „every“.** **Divide** (`wh.value.divide`, Kategorie Value) gibt von einer Folge von Triggern nur jeden N-ten weiter (`every`, `offset`, `reset`; Ausgänge `out` als Trigger und `position` 1..N). Der **Sequencer** hat neu `every` („Advance every N hits“, Vorgabe 1 = wie bisher): `advance` schaltet nur bei jedem N-ten Einschalten weiter, `reset` zählt neu. Bisher ging das nur über den Umweg Shot (`countUntil`) → Compare → `advance`. Tests in `tests/nodes/divide_node_test.cpp`, Doku `docs/value-graph.md`, Übersetzungen en/fr/es/uk.
- **Live-Fenster ist nicht mehr „immer im Vordergrund“:** Es hängt nicht mehr als Kindfenster am Hauptfenster und kann daher hinter dieses gelegt werden.
- **Live-Fenster: eigener Knopf „Live im eigenen Fenster“ im Looks-Panel.** Bisher öffnete nur Live → Live-Fenster (Strg+F9) das Fenster, der große Knopf „Live-Modus starten“ und F9 zeigen weiterhin die Dock-Ansicht; der neue Knopf darunter startet direkt im eigenen Fenster. Signal `LookPanel::liveWindowRequested`.
- **Live-Fenster (Stufe 3): Looks im laufenden Live-Betrieb bearbeiten.** Im Live-Fenster (Strg+F9) bleibt das Hauptfenster ein Editor: Nodes, Parameter, Looks-Dock, Rückgängig und „Look speichern“ gehen weiter, ohne die Ausgabe anzuhalten. Die Vorschau des Hauptfensters zeigt dabei den Effekt im Editor, das Live-Fenster oben ein Bild der Ausgabe. Technisch liegt eine Kopie des Editor-Graphen („Werkbank“) ohne Verbindung zur Ausgabe im Live-Graphen und wird als Zusatzausgang gerechnet: Regler wirken sofort, Änderungen am Aufbau nach 0,4 s Ruhe und nie während einer Überblendung. DMX-Ausgangs-Nodes des Editors senden dabei nicht. Gesperrt bleiben Stage Config, Neu/Öffnen, der strenge Modus und Looks löschen/umsortieren; „Vorschau teilen“ gibt es nur im Vollbild-Live-Modus. Neue Datei `live_workbench.cpp`, Tests `tests/runtime/live_workbench_test.cpp`; Rauchtest `exerciseLiveWindow` erweitert (nur in der CI prüfbar).
- **Live-Fenster (Stufe 2): Der Player lässt den Editor-Graphen im Live-Betrieb änderbar.** Änderungen am Editor (Parameter, Nodes, Kabel, Ausgang, Look in den Editor laden, Rückgängig) bauen im Live-Betrieb die Session nicht mehr neu auf und übersetzen den Live-Graphen nicht neu: die Ausgabe und eine laufende Überblendung laufen ungestört weiter, die Änderung wird beim Beenden des Live-Betriebs übernommen. Ein im Live-Betrieb gespeicherter Look ist sofort im Raster abrufbar (ohne neues Vorschaubild). Rückgängig verändert das Live-Raster nicht mehr (auch außerhalb des Live-Betriebs; bisher konnte es eine ältere Belegung zurückholen) und sperrt im Live-Betrieb Schritte an der Bühne. Die Oberfläche gibt den Editor im Live-Betrieb erst mit Stufe 3 frei. Neue Datei `player_edit_live.cpp`, Tests `tests/runtime/live_edit_test.cpp`.
- **Color Ramp: auch nur eine Farbe möglich (`count` 1–4).** Bisher ging es erst ab zwei Farben. Mit `count` = 1 gibt der Node `color1` unverändert aus (`position`, `speed`, `hard`, `advance` ohne Wirkung), „Color 2“ erscheint im Parameterfenster erst ab zwei Farben. Vorgabe bleibt 2, bestehende Projekte laufen unverändert. Tests in `tests/nodes/color_values_test.cpp` und `builtin_nodes_test.cpp`, Doku `docs/value-graph.md`.
- **Live-Fenster (Stufe 1, Entwurf `docs/entwurf-live-fenster.md`).** Neuer Menüpunkt **Live → Live-Fenster** (Strg+F9) zeigt das Live-Panel in einem eigenen Fenster, das auf einen zweiten Bildschirm wandern kann; das Hauptfenster behält Menüleiste und Vorschau. F9 (im Hauptfenster und im Live-Fenster) und das Fensterkreuz beenden den Live-Betrieb, der Vollbild-Live-Modus bleibt unverändert. Der Editor bleibt in dieser Stufe noch gesperrt wie bisher; das Bearbeiten von Looks während des Live-Betriebs folgt in den nächsten Stufen. Neue Dateien `live_window.hpp/cpp` und `main_window_live_window.cpp`, Rauchtest `exerciseLiveWindow` (nur in der CI prüfbar), Übersetzungen in en/fr/es/uk.
- **Tempo-Nodes zusammengelegt.** Der Node **Tempo** hat eine neue Einstellung **Quelle**: *Gemeinsame Uhr* (wie bisher) oder *Eigenes Tempo (Tap / fest)* mit Tap-Schalter und festem BPM-Wert, also genau das, was der Node **Tap Tempo** konnte (inkl. Ausgang Count). **Tap Tempo** erscheint nicht mehr in Palette, Menü und Suche (`NodeDescriptor::hiddenInPalette`), bestehende Projekte laden und laufen weiter. Die gemeinsame Rechnung liegt jetzt in `builtin_tap_tempo.hpp`; Tests in `tests/nodes/tempo_node_test.cpp`, Doku `docs/tempo.md`.
- **Live-Modus: kein blau gestrichelter Rahmen mehr in der Vorschau.** Der Auswahlrahmen eines im Layout gewählten Fixtures (und der Bereichsrahmen eines Region-Nodes) blieb beim Wechsel in den Live-Modus stehen und störte das Bild; im Live-Modus sind diese Bearbeitungsrahmen jetzt ausgeblendet, danach wieder da. `PreviewController::setEditAidsHidden`, Rauchtest im Live-Test ergänzt (nur in der CI prüfbar).
- **Live-Raster: Flash-Felder farblich abgesetzt.** Felder, die nur solange leuchten, wie sie gehalten werden, haben jetzt einen roten Rahmen und im Ruhezustand eine eigene dunkelrote Farbe (wie auf dem Pad); Umschalt-Felder bleiben wie bisher. Beim Einblenden, Laufen oder Bereitstehen behalten sie die gewohnte Zustandsfarbe, nur der Rahmen bleibt. Rauchtest im Live-Test ergänzt (nur in der CI prüfbar).
- **Tempo-Uhr (Stufe 4): Option „Globales Tempo“ an Clock, Beat und Shot.** Ein neuer Haken (`globalTempo`, Vorgabe aus, bestehende Projekte unverändert) lässt Clock (Phase und Zähler, `ratio` gilt weiter), Beat (Beat, Phase, BPM) und Shot (Schlaglänge) der gemeinsamen Tempo-Uhr folgen: alle Looks laufen im selben Takt, auch nach einem Look-Wechsel. Doku: `docs/tempo.md`.
- **Tempo-Uhr (Stufe 3): MIDI-Clock als Quelle.** Eine DAW, ein Sequencer oder ein Pult am MIDI-Eingang kann den Takt vorgeben: 24 Clocks je Viertel ergeben das Tempo, die erste Clock nach Start und jede 24. danach ist ein Beat. Stop oder keine Clock: die Uhr läuft mit dem letzten Tempo weiter. Der MIDI-Eingang lässt dafür Takt-Meldungen durch (eigener Weg, Noten und Regler unberührt). Doku: `docs/tempo.md`.
- **Tempo-Uhr (Stufe 2): Audio-Beat und DMX-Kanal als Quelle.** Einstellungen → Steuerung bietet jetzt auch **Audio-Beat** (jeder erkannte Schlag ist ein Beat, das Tempo kommt vom Erkenner) und **DMX-Kanal** (Wert = BPM, 0 = unverändert; Art-Net oder sACN, das sACN-Universe wird mit abonniert). Ohne Signal läuft die Uhr mit dem letzten Tempo weiter. Doku: `docs/tempo.md`.
- **Gemeinsame Tempo-Uhr (Stufe 1).** Neuer Node **Tempo** (`wh.value.tempo`: Beat, Pulse, Phase, BPM, Zähler), der eine Tempo-Uhr des Programms liest statt eigenen Zustand zu halten: Tempo und Beat überleben Look- und Projektwechsel, alle Looks teilen sie. Quellen in Einstellungen → Steuerung: **Tap** (Taste **TAP** im Live-Fenster, neue Live-Funktion **Tempo-Tap** für MIDI-Taste oder DMX-Kanal) oder ein **fester Wert**. Jeder Tap ist ein Beat; die Phase rastet ein und gleicht sich in 0,25 s an, statt zu springen. Weitere Quellen (Audio, DMX-BPM, MIDI-Clock) und die Option „Globales Tempo“ an Clock/Beat/Shot folgen. Doku: `docs/tempo.md`.
- **Flash als Overlay.** Ein Flash-Feld im Live-Raster lässt sich auf **Overlay** stellen (Haken „Overlay“ unter dem Feld bei offenen Einstellungen, Rechtsklick „Über den laufenden Look legen“, in der Datei `cell … flash overlay`): beim Drücken legt sich der Flash-Look über den laufenden Look, statt ihn zu ersetzen; durchsichtige Stellen zeigen den laufenden Look, der weiterläuft und aktiv (grün) bleibt. Ein- und Zurückblendzeit gelten als Verlauf der Deckkraft; nur das zuletzt gehaltene Flash ist zu sehen. Vorgabe bleibt „Ersetzen“, bestehende Projekte sind unverändert. Dafür hat der Crossfade-Node zwei neue Modi *Overlay B over A* und *Overlay A over B*. Tests: Mischer auf dem Gerät, Decks, Player, Projektdatei; Rauchtest im Studio.
- **Shot löst auch aus, wenn der Trigger schon im ersten Frame anliegt.** Ein One-Shot in einem per MIDI-Note geflashten Look, der dieselbe Note als Trigger liest, feuerte nicht: Der Look entsteht erst beim Note-On, der Trigger ist im ersten Frame schon „an“, und der Shot zählte den ersten Frame nie als Flanke. Jetzt startet der Flankenerkenner mit „vorher war aus“ (wie das Gate der Envelope). Ein Trigger, der beim Laden dauerhaft anliegt, löst dadurch einmal aus. Tests: `tests/nodes/sequence_nodes_test.cpp` (zwei neue Fälle), `docs/value-graph.md`.
- **Einstellungen: Schaltfläche „Übernehmen“.** Der Dialog Einstellungen (Netzwerk, DMX, Audio, MIDI, Steuerung, Node-Standardwerte) hat neben OK und Abbrechen eine dritte Schaltfläche **Übernehmen**: sie wendet die aktuellen Werte sofort an, ohne den Dialog zu schließen (Statuszeile: „Einstellungen übernommen“). So zeigt der MIDI-Monitor („Letzte Nachricht“) für einen frisch gewählten Port sofort etwas. **Abbrechen** nach Übernehmen stellt den Stand wieder her, mit dem der Dialog geöffnet wurde. Rauchtest im Studio-Test.
- **Live-Raster verkleinern: Looks verschwinden nicht mehr.** Beim Verkleinern fielen belegte Felder außerhalb der neuen Größe stillschweigend weg (der Look blieb im Projekt, lag aber auf keinem Knopf). Jetzt behalten Felder, die noch hineinpassen, ihre Zeile und Spalte, die übrigen belegten Felder rücken mit ihren Einstellungen in die ersten freien Felder nach (`project::resizeLiveGrid`). Hätte auch dann ein Look keinen Platz, fragt das Live-Fenster vorher nach (Zahlenfelder unter „Einstellungen“, `LivePanel::requestGrid`); bei „Abbrechen“ zeigen die Felder wieder die alte Größe. Neu: `project::liveGridCellsLost`, `Player::liveGridCellsLost`, `Player::setLiveGridSize(…, allowDrop)`. Programmaufrufe (`setGrid`, Einstellungen) fragen nicht nach. Tests: `tests/project/live_grid_test.cpp`, `tests/runtime/live_grid_test.cpp`, Studio-Rauchtest (`main_window_live_grid.cpp`); Doku `docs/studio.md`; neue Texte in en/fr/es/uk.
- **Flash-Felder: Standardzeit 0,1 s.** Stellst du im Live-Fenster ein Feld neu auf Flash (Haken oder Rechtsklick), blendet es mit 0,1 s ein und zurück, statt die Überblendzeit des Looks zu übernehmen. Beide Zeiten bleiben je Feld einstellbar, auch „Zeit des Looks“. Schon gespeicherte Flash-Felder und ältere Projekte bleiben unverändert. Neu: `project::fillFlashDefaults` und `kDefaultFlashSeconds` (`live_grid.hpp`), aufgerufen von `LivePanel::setLookTrigger` beim Wechsel auf Flash. Test: `tests/project/live_grid_test.cpp`, Doku `docs/midi.md`.
- **Windows-Release-Paket enthält `whitehole_benchmark.exe`.** Der Release-Workflow (`release.yml`) kopierte nur `whitehole_cli.exe` ins ZIP; das Benchmark-Programm aus 1.2.0 fehlte deshalb im Release (das CI-Paket aus `ci.yml` hatte es). Jetzt steht es wie `whitehole_cli.exe` neben `whitehole_studio.exe`.

## 1.2.0

Neue Funktionen seit 1.1.1: **MIDI** (Eingang und Ausgang, Nodes MIDI CC und MIDI Note mit „Lernen“, Akai APC mini im Live-Modus), **Live-Modus** mit frei belegbarem Raster, Flash-Looks, Vorschaubildern, geteilter Vorschau, manueller Überblendung und frei belegbarer Steuerung (MIDI/DMX, Cue-Sprung), ein **Benchmark** (`whitehole_benchmark`, `whitehole_cli --benchmark`). Fehlerbehebungen: Stocken beim Drücken und Laden von Looks, Animationen und Werte-Nodes (Time, LFO, Random) springen beim Verstellen eines Reglers nicht mehr.

- **Auch die Werte-Nodes Time, LFO und Random springen beim Verstellen des Reglers nicht mehr.** Wie bei den Shadern (nächster Eintrag unten, `@phase`) rechneten sie `Zeit * Regler`: Wer Tempo, Frequenz oder Rate verstellte, ließ die Zeit, die Welle bzw. den Zufallswert springen. Neu ist `PhaseOffset` (`libs/wh_core/include/whitehole/core/phase_offset.hpp`), die Rechnung `Versatz + Zeit * Rate`, die der `PhaseTracker` der Shader jetzt mitbenutzt. Bei unberührtem Regler ist das Ergebnis bitgleich zu früher; die Parameter `offset` (Time) und `phase` (LFO) verschieben weiterhin sofort. Ein LFO, dessen Frequenz jeden Frame moduliert wird, summiert dadurch die Phase auf. **Geändertes Verhalten:** Ein Kernel hält jetzt einen kleinen Zustand (den Versatz); Offline-Rendern ab Frame 0 bleibt unverändert, weil der Versatz bei konstantem Regler 0 ist. Tests: `tests/core/phase_offset_test.cpp`, `tests/nodes/builtin_values_test.cpp` (drei Tests, die den Sprung erwarteten, prüfen jetzt mit frischem Lab den absoluten Wert, dazu neue Stetigkeitstests); `docs/value-graph.md` angepasst.
- **Regler verstellen lässt Animationen nicht mehr springen (z. B. Labyrinth: Speed).** Viele Nodes rechneten im Shader `Zeit * Regler` (`@time * @param(speed)`). Wer den Regler verstellte, änderte damit das ganze Produkt auf einmal: Beim Labyrinth tauchten die Läufer an neuen Positionen auf, bei Fire, Plasma, Tunnel & Co. sprang das Bild (Rückmeldung vom 26.11.). Neu gibt es den Platzhalter `@phase(schluessel)`: die aufsummierte Phase des Reglers, also das Integral seines Werts über die Zeit. Beim Verstellen bleibt die Phase im selben Augenblick gleich und läuft mit der neuen Rate weiter; bei unberührtem Regler ist der Wert bitgleich zur alten Formel, bestehende Projekte sehen gleich aus. Technik: `PhaseTracker` (`phase_tracker.hpp/.cpp`, Phase = Versatz + Zeit × Rate, der Versatz ändert sich nur bei einer Änderung der Rate und ist von Sprüngen der Zeit unabhängig, auch beim Zurückspringen auf der Zeitleiste), neue Slot-Art `SlotOrigin::Phase`, `packParameters(..., PhaseSource)`, ein Verfolger je `FieldPass` (überlebt einen Strukturwechsel, solange der Node bleibt; ein neu eingesetzter Node, etwa beim Look-Wechsel im Live-Modus, beginnt wie früher bei `Zeit * Regler`). Umgestellt (25 Stellen in 22 Nodes, dazu Noise, Particles und Text): Labyrinth, Plasma, Plane Wave, Digital Rain, Ripples, Fire, Metaballs, Starfield, Fading Pixels, Random Pixels, Sine Lines, Lightning, Expanding Shapes, Tunnel, Helix, die 1D-Generatoren Comet, Pulse Waves, Strip Gradient, Meteors und Sparkle sowie Strobe und Strobe Gate. Dazu `@phase(schluessel, kurve)` mit einer festen Umrechnung vor dem Integrieren (`abs`, `quadratic`, `reciprocal`), damit auch **Noise** (Speed geht quadratisch ein), **Particles** (Zeit / Lifetime) und **Text** (Betrag von Speed) umgestellt sind (neu: 28 Stellen in 25 Nodes). Grenzen: Bei Particles skaliert die Lebensdauer zusätzlich die Flugstrecke, die Bahnen ändern sich beim Verstellen also weiterhin im selben Augenblick (nur der Zeitpunkt des Neuentstehens springt nicht mehr); beim Text ist der Richtungswechsel per Vorzeichen ein Spiegeln. Nicht angefasst sind die CPU-Nodes mit `Zeit * Rate` (LFO u. ä.). `field_compiler.cpp` bekam dafür Luft: die Platzhalter `@text`/`@textlen` liegen jetzt in `text_bindings.hpp/.cpp`. Tests: `tests/compiler/phase_tracker_test.cpp`, `phase_compile_test.cpp`, `tests/executor/phase_continuity_test.cpp`, auf dem Gerät `tests/gpu_device/phase_on_device_test.cpp`; `docs/field-nodes.md` ergänzt.
- **Live-Modus: Felder werden vorab übersetzt, auch das erste Drücken eines Flash sitzt sofort.** Nach dem Beheben des Zwischenspeichers (nächster Eintrag) musste nur noch die erste Verwendung einer neuen Kombination aus laufendem Look und Feld-Look warten (auf der Grafikkarte des Nutzers etwa 0,3 s, Rückmeldung vom 26.11.). Jetzt bestellt der Player, sobald ein Look steht, für jedes belegte Feld des Live-Rasters genau diese Kombination vorab (neu `player_live_prefetch.cpp`, `Session::prefetchGraph`, `FieldPass::prefetch`): Flash-Felder zuerst, dann die übrigen, eines je Frame (etwa 1 ms im Hauptablauf). Wechselt der Look, verfallen die offenen Aufträge; wird ein Feld gedrückt, bevor seine Kombination fertig ist, wird der Auftrag vorgezogen statt doppelt übersetzt. Das WebGPU-Backend übersetzt dafür mit einem einzigen Thread und einer Warteschlange (dringende vor nachrangigen Aufträgen, `IGpuDevice::prefetchComputePipeline`/`promoteComputePipeline`); damit laufen nie zwei Übersetzungen gleichzeitig, die sich über den geräteweiten Error-Scope ihre Fehler vertauschen könnten. Der Zwischenspeicher fasst 48 statt 24 Pipelines. Grenze: Treiber, die erst beim ersten Einsatz zu Ende übersetzen (etwa der Software-Treiber lavapipe), behalten beim ersten Abruf einer Kombination einen kurzen Ruckler (gemessen 20 bis 50 ms). `Player::nodes()` liegt jetzt in `player_nodes.cpp` (Dateigröße von `player.cpp`). Tests in `tests/executor/background_compile_test.cpp`, `tests/runtime/live_cells_test.cpp`, `tests/gpu_device/webgpu_async_pipeline_test.cpp`; `docs/gpu-backend.md` und `docs/studio.md` angepasst.
- **Live-Modus: Flash-Looks stocken nicht mehr bei jedem Drücken und Loslassen.** Der Zwischenspeicher für übersetzte Shader (siehe nächster Eintrag) traf bisher nie: Sein Schlüssel ist ein Hash über den Shader-Text, und darin standen die Node-Nummern (`wh_f12`, `wh_params.n12_…`). Jedes Vorladen setzt die Nodes eines Looks neu ein, mit neuen Nummern, also ließ jedes Drücken und jedes Loslassen eines Flash-Looks den Treiber neu übersetzen (Rückmeldung vom 26.11.). Der Feldcompiler benennt Funktionen und Parameter jetzt nach ihrer Stelle in der Ausgabe (neu `libs/wh_compiler/src/shader_text.hpp/.cpp`); das Parameter-Layout behält die echten Node-Nummern zum Befüllen. Messung auf Software-Vulkan mit 8 Looks: Das Loslassen eines Flash übersetzt gar nicht mehr (gut 1 ms statt 30 bis 230 ms), ein erneutes Drücken derselben Kombination kommt aus dem Zwischenspeicher (unter 1 ms). Nur die erste Verwendung einer neuen Kombination aus Basis- und Flash-Look übersetzt noch. Test `tests/compiler/shader_names_test.cpp`; `docs/field-nodes.md` und `docs/gpu-backend.md` angepasst.
- **Live-Modus: kein Stillstand mehr beim Vorladen oder Abrufen eines Looks.** Die Ausgabe (und die Vorschau) stand dabei rund 0,3 s still: Das Live-Bild ist ein Shader aus beiden Decks, jeder neu geladene Look ändert ihn, und der Treiber übersetzte den neuen Shader im Hauptablauf (`wgpuDeviceCreateComputePipeline`, gemessen auf Software-Vulkan 50 bis 235 ms je Vorladen). Jetzt übersetzt das WebGPU-Backend im Hintergrund (`IGpuDevice::beginComputePipeline`/`takeComputePipeline`/`cancelComputePipeline`, neu `webgpu_pipeline_async.cpp`); im Live-Betrieb rendert der `FieldPass` solange mit dem bisherigen Shader weiter und schaltet um, sobald der neue fertig ist (Messung: 3,6 ms statt 50 bis 235 ms im Hauptablauf). Die Überblendung wartet bis dahin, statt unsichtbar weiterzulaufen. Zuletzt benutzte Shader (24) bleiben im Zwischenspeicher, ein Wechsel zu einer schon gesehenen Kombination ist sofort da. Außerhalb des Live-Betriebs (Editor) bleibt alles wie bisher. Tests `tests/executor/background_compile_test.cpp`, `tests/gpu_device/webgpu_async_pipeline_test.cpp`, Player-Test in `live_cells_test.cpp`; `docs/gpu-backend.md` ergänzt.
- **Live-Raster: nur das abgerufene Feld leuchtet.** Lag derselbe Look in zwei Feldern, wurden beim Abrufen beide als aktiv gefärbt (Live-Fenster und Pads). Jetzt merken sich die Decks, aus welchem Feld ein Look kam (`LiveStatus::currentCell/armedCell/incomingCell`); nur dieses Feld zeigt aktiv, vorgeladen oder einblendend, und das Loslassen eines Flash-Feldes kehrt zum vorherigen *Feld* zurück. Kam ein Look nicht über ein Feld (Cue, Look-Index), färben sich wie bisher alle Felder mit dem Look. Test in `live_cells_test.cpp`.
- **Live-Raster, Schritt 3: Studio-Oberfläche mit frei belegbaren Feldern.** Das Live-Fenster zeigt ein festes Raster (Spalten × Zeilen, beide unter „Einstellungen“, die Größe steht im Projekt): Jedes Feld trägt einen Look oder ist leer (gestrichelter Rahmen). Klick oder Rechtsklick auf ein leeres Feld: „Look hierher legen“; Rechtsklick auf ein belegtes Feld: Look wechseln, Feld leeren, Umschalten/Flashen und die Zeiten, **je Feld**, so dass derselbe Look einmal flashen und einmal umschalten kann. Nicht jeder Look muss im Raster liegen. Zifferntasten 1 bis 9 und die Knöpfe zählen Felder. Ältere Projekte bekommen das Raster beim Öffnen aus ihren Looks (wie bisher zeilenweise, mit Flash und Zeiten des Looks), ein neu gespeicherter Look kommt ins erste freie Feld. Die Programmeinstellung für Spalten/Zeilen gilt nur noch als Vorgabe für Projekte ohne Raster. Neu: `live_panel_cells.cpp`, `main_window_live_grid.cpp` (Rauchtest), Übersetzungen en/fr/es/uk, `docs/studio.md`.
- **Live-Raster, Schritt 2: Felder auslösen (Player, MIDI, DMX).** Neu im Player: `liveCellDown`/`liveCellUp` (Umschalten oder Flash nach den Einstellungen des *Feldes*, mit Einblend- und Rückblendzeit des Feldes), `liveCellTrigger`, `cellLook`, `setLiveCell` (Feld belegen oder leeren, prüft Look und Zeiten). Dasselbe Look-Paar darf als Umschalten und als Flash in zwei Feldern liegen, jedes Feld hat seine eigene Rückblendzeit. Hat das Projekt ein Raster, lösen die MIDI-Pads Felder aus (das Pad-Raster des Profils liegt links oben im Raster, leere Felder tun nichts und leuchten nicht, ein Look in zwei Feldern leuchtet in beiden als aktiv) und der DMX-Auswahlkanal zählt Felder statt Looks (Flash-Felder schalten dabei um, wie bisher Flash-Looks). Ohne Raster bleibt alles wie vorher. Tests `tests/runtime/live_cells_test.cpp`. Noch offen: Studio-Oberfläche (Schritt 3), Zifferntasten auf Felder.
- **Live-Raster, Schritt 1: Felder mit Looks belegen (Projektformat und Player, noch ohne Oberfläche).** Entwurf `docs/entwurf-live-raster.md`, freigegeben am 25.11. Das Projekt kann ein festes Raster tragen (`livegrid <spalten> <zeilen>`, je belegtem Feld `cell <zeile> <spalte> look "<name>" [flash] [in s] [return s]`): derselbe Look darf in mehreren Feldern liegen, Flash und Zeiten gehören zum Feld. Neu: `project::LiveGrid`/`LiveCell` (`live_grid.hpp`), `Player::liveGrid()`, `ensureLiveGrid` (baut das Raster für ältere Projekte aus den Looks, ohne den Änderungsstand zu berühren), `setLiveGridSize`; ein neu gespeicherter Look kommt ins erste freie Feld, Umbenennen und Löschen ziehen die Felder nach. Programme bis 1.1.x lesen Dateien mit `livegrid` nicht. Tests `tests/project/live_grid_test.cpp`, `tests/runtime/live_grid_test.cpp`; `docs/project-format.md` ergänzt. Noch nicht verdrahtet: Auslösen auf Feldern, MIDI/DMX/Tasten, Studio-Oberfläche (Schritte 2 und 3).
- **Live-Fenster: Vorschaubilder füllen die Look-Knöpfe.** Das Bild auf dem Look-Knopf hatte feste 64 × 36 Pixel neben dem Text und blieb winzig, auch wenn der Knopf durch Fenstergröße oder weniger Spalten viel größer wurde. Der neue `LookButton` (`look_button.hpp/cpp`) zeichnet Bild und Name selbst: Das Bild füllt die Fläche über dem Namen, so groß wie der Knopf erlaubt (Seitenverhältnis bleibt), der Name steht darunter in einer Zeile. Knopf mindestens 96 Pixel hoch. Ohne Bild bleibt der Knopf ein normaler Knopf. Studio-Rauchtest prüft die Größenberechnung (Qt läuft nur in der CI).
- **Look-Vorschaubilder: 96 × 54 statt 32 × 18 Pixel.** Damit das größere Bild nicht verschwommen wirkt, nimmt WhiteHoleFX beim Speichern eines Looks das Standbild jetzt in dreifacher Kantenlänge auf (9-mal so viele Bildpunkte; etwa 31 KB Text je Look in der Projektdatei statt 3,5 KB). Die erlaubte Höchstgröße steigt von 64 auf 128 Pixel je Seite. Alte Standbilder bleiben lesbar und werden beim nächsten Speichern des Looks ersetzt. **Achtung:** Projekte mit neuen Standbildern öffnet ein Programm bis 1.1.x nicht mehr (es lehnt Bilder über 64 Pixel ab). Tests und `docs/project-format.md` angepasst.
- **Benchmark als eigenes Programm: `whitehole_benchmark`.** Konsolenprogramm ohne Qt und ohne Projekt, gedacht für den Doppelklick: ohne Optionen voller Lauf beider Reihen (etwa 6 Minuten) mit Fortschritt, danach `whitehole-benchmark-<Datum>-<Uhrzeit>.md` und `.csv` im aktuellen Ordner und Warten auf Enter, damit das Fenster offen bleibt (nur an einem Terminal, nie in Skripten). Optionen: `--quick`, `--series projection|leds|both`, `--software`, `--out-dir <ordner>` (wird angelegt), `--no-wait`, `--help`. Wird nur mit GPU-Backend gebaut (`-DWHITEHOLEFX_WEBGPU=ON`). Es misst dasselbe wie `whitehole_cli --benchmark` über `wh_benchmark_run`. Der Knopf im Studio ist damit zurückgestellt. Das Windows-Paket (Dispatch-Lauf, Schritt „Paket schnüren“ in `ci.yml`) enthält `whitehole_benchmark.exe` neben `whitehole_cli.exe`. Neue Dateien: `apps/whitehole_benchmark/main.cpp`, `benchmark_args.hpp/cpp`. Tests: `tests/runtime/benchmark_args_test.cpp`. Doku: `docs/benchmark.md`.
- **Benchmark: gemeinsame Bibliothek `wh_benchmark_run` für Konsolen-Programme.** Der Lauf auf der GPU (Gerät anlegen, Plan, Sensoren, Fortschritt) und das Schreiben der Berichtsdateien (Markdown oder CSV, Dateiname mit Datum und Uhrzeit) standen in `whitehole_cli --benchmark`; sie liegen jetzt in `apps/benchmark_run/`, damit das geplante eigene Programm `whitehole_benchmark` sie nutzen kann, statt sie zu kopieren. `whitehole_cli --benchmark` verhält sich unverändert. Neue Dateien: `benchmark_files.hpp/cpp`, `benchmark_job.hpp/cpp`. Tests: `tests/runtime/benchmark_files_test.cpp`.
- **Benchmark: keine GPU-Zeit auf dem Windows-Software-Adapter (D3D12/WARP).** Der Windows-GPU-Job der CI stürzte im Benchmark-Gerätetest mit SIGSEGV ab: Ohne Zeitstempel liefen alle Szenen und beide Reihen auf dem Adapter „Microsoft Basic Render Driver“ durch, mit angefordertem Zeitstempel-Feature schon das Anlegen des Geräts nicht. `WebGpuDevice::create` fordert die Zeitstempel deshalb auf Software-Adaptern unter D3D12 nicht mehr an (neue Entscheidungsfunktion `allowsGpuTimestamps`); der Benchmark misst dort wie bei jedem Adapter ohne Zeitstempel ohne GPU-Spalte weiter. Echte Grafikkarten und die Software-Adapter unter Linux sind nicht betroffen. Der Gerätetest `benchmark_on_device_test.cpp` läuft dazu je Kombination aus Zeitstempel, Szene und Reihe einzeln, damit ein Absturz sie im Protokoll nennt, und schaltet die Abbruchregel „Einzelframe über 500 ms“ ab, weil der CI-Software-Adapter für „Schichten“ rund 500 ms je Frame braucht und der Test sonst zufällig scheiterte. Tests: `tests/gpu_device/webgpu_device_test.cpp`, `benchmark_on_device_test.cpp`.
- **Benchmark, Schritt 1e: GPU-Temperatur und -Takt (erstmal nur NVIDIA).** Während der Messung liest der Benchmark jede Sekunde Temperatur und Grafiktakt der Karte, auf der gemessen wird, und schreibt je Stufe die höchste Temperatur und den niedrigsten Takt in den Bericht (Markdown nur, wenn es Werte gibt; CSV immer mit den Spalten `temp_c` und `clock_mhz`). Die NVIDIA-Bibliothek NVML wird zur Laufzeit geladen (`libnvidia-ml.so.1` bzw. `nvml.dll`), ohne sie bleiben die Spalten leer. Bei Rechnern mit zwei Grafikkarten zählt nur die NVIDIA-Karte, deren Name zum Adapter passt. Neue Dateien: `benchmark_sensors.hpp/cpp`. Tests: `tests/runtime/benchmark_test.cpp`, `benchmark_report_test.cpp`.
- **Benchmark, Schritt 1d: GPU-Zeit und Treiber im Bericht.** Neue Option `WebGpuOptions::timestamps` (nur der Benchmark setzt sie; der normale Betrieb bleibt unverändert): Hat der Adapter Zeitstempel-Abfragen, schreibt der erste Compute-Pass eines Frames den Anfang und der letzte das Ende; `IGpuDevice::takeGpuMilliseconds` liefert die Differenz. Ohne das Feature bleibt die Spalte „GPU ms“ leer. Dazu `WebGpuDevice::deviceName`, `driverInfo` und `backendName` für den Kopf des Berichts. Neue Datei: `libs/wh_gpu_webgpu/src/webgpu_timestamps.cpp`. Tests: `tests/gpu_device/webgpu_device_test.cpp`, `benchmark_on_device_test.cpp` (GPU-Zeit je Stufe, wenn der Adapter sie kann), `tests/runtime/benchmark_gpu_target_test.cpp`.
- **Benchmark, Schritt 1c: `whitehole_cli --benchmark projection|leds|both`** mit `--quick` (Schnelltest) und `--out datei.csv|datei.md`. Braucht kein Projekt und kein Netzwerk, Strg+C bricht ab, Ergebnis als Markdown-Tabelle mit Gerät, Version und Commit. Beschreibung: `docs/benchmark.md`. Die Build-Kennung (Commit, CI-Lauf) steht dafür jetzt in `cmake/WhiteHoleFXBuildId.cmake` und gilt für Studio und CLI. Neue Dateien: `apps/whitehole_cli/cli_benchmark.hpp/cpp`. Tests: Kommandozeile in `tests/runtime/cli_summary_test.cpp`.
- **Benchmark, Schritt 1b: Messziel auf der GPU.** `GpuBenchmarkTarget` baut je Stufe die passende Render-Stage auf und misst Frames synchron: Projektion offscreen über die `CanvasRenderStage` in Zielauflösung (zurückgelesen wird nur ein 16-Byte-Zaun, weil eine Projektion auf der GPU bleibt), LEDs über die `SamplingRenderStage` auf einer Matrix mit der gewünschten LED-Zahl (Farben werden wie im Betrieb zurückgelesen). Zeiten: CPU (Aufzeichnen, Einreichen, CPU-Nodes) und gesamt (bis der Readback fertig ist); GPU-Zeit folgt mit den Zeitstempeln. Hängt die GPU länger als 5 s, meldet das Ziel „GPU antwortet nicht“ und baut die Stufe ab. Die vier Szenen sind fest eingebaut (`makeBenchmarkScene`: Plasma, Partikel, Labyrinth, Schichten aus Plasma + Partikel → Kaleidoskop + Labyrinth). Neue Dateien: `benchmark_gpu_target.hpp/cpp`, `benchmark_scenes.hpp/cpp`. Tests: `tests/runtime/benchmark_gpu_target_test.cpp`, auf dem Gerät `tests/gpu_device/benchmark_on_device_test.cpp` (ohne Zeit-Schwellwerte).
- **Benchmark, Schritt 1a: Kern ohne GPU und ohne Qt** (Entwurf `docs/entwurf-benchmark.md`, freigegeben am 24.11.). Neuer Stufenplan (`benchmarkPlan`: Reihen Projektion, LEDs oder beide, voller Lauf und Schnelltest, je Reihe vom kleinsten zum größten Aufwand), Statistik (Median, 95. Perzentil, CPU- und GPU-Median), Ablauf mit Abbruchregeln (`runBenchmark`: Aufwärmen verwerfen, erster Frame zählt nie, mindestens fünf Messframes, „über Grenze“ bei mehr als 2 × 33 ms überspringt größere Stufen derselben Szene, Hochrechnung überspringt Stufen, die über 500 ms je Frame lägen, Einzelframe über 500 ms bricht ab, Fehler und Abbrechen mit Angabe der Stufe, starke Ausreißer als „am Limit“) und Bericht (`benchmarkCsv`, `benchmarkMarkdown`, Empfehlung „stabil bei 30 fps bis …“). Gemessen wird noch nichts: Das GPU-Ziel und `whitehole_cli --benchmark` folgen. Neue Dateien: `benchmark_plan.hpp/cpp`, `benchmark_runner.hpp/cpp`, `benchmark_report.hpp/cpp`. Tests: `tests/runtime/benchmark_test.cpp`, `tests/runtime/benchmark_report_test.cpp`.
- **Cue-Sprung per MIDI und DMX.** Läuft die Cuelist, springt der DMX-Auswahl-Kanal der Live-Steuerung direkt zu einem Cue (Stufen = Zahl der Cues, 0 = kein Wechsel; der Cue behält Verzögerung und Überblendzeit, der Überblendzeit-Kanal gilt nicht; beim Wechsel zwischen Looks und Cuelist wird der Kanalwert übernommen, ohne auszulösen). Auf dem APC mini feuern die Pads dann Cues (Pad n = Cue n), GO ruft `cueGo()` auf, und die LEDs zeigen den Cue-Stand (aktuell grün, in Verzögerung grün blinkend, nächster gelb blinkend, übrige gelb). Schließt nebenbei eine Lücke: Pads schalteten bei laufender Cuelist Looks direkt und umgingen den Cue-Ablauf. Der APC-mini-Test auf Windows ist erfolgt. Tests: `tests/runtime/live_dmx_test.cpp`, `tests/runtime/midi_live_test.cpp`. Doku: `docs/studio.md`, `docs/midi.md`.
- **Live-Fenster: geteilte Vorschau.** Links die Ausgabe, rechts der vorgeladene Look, beide laufend (während der Überblendung rechts der einblendende Look). Haken „Vorschau teilen“ unter „Einstellungen“ im Live-Fenster, standardmäßig an, gespeichert in den Programmeinstellungen. Technik: Der Shader bekommt zusätzliche Einstiege für die beiden Decks (`compileField(..., extras)`, `wh_field_extra<i>`) und tastet genau eines davon in einen Zusatzbereich des Farbpuffers ab (`SamplingStageConfig::secondary`, `SamplingRenderStage::selectExtra`); die Session liest ihn mit demselben Readback zurück (`SessionOptions::secondaryColors`, `Session::selectSecondary`/`latestSecondaryColors`, `RenderEngine::setCopySizeBytes`) und erkennt veraltete Readbacks an einer Kennung im Kopf. Ohne vorgeladenen Look kostet das nichts; am Ende einer Überblendung wird nichts neu übersetzt. Neue Dateien: `player_live_preview.cpp`, `main_window_split_preview.cpp`. Tests: Compiler, Abtast-Shader und -Stage, Engine, Decks, `tests/runtime/live_split_preview_test.cpp`, auf dem Gerät `tests/gpu_device/split_preview_on_device_test.cpp`, Rauchtest „Live“.
- **Vorschaubilder auf den Look-Knöpfen.** Beim Speichern eines Looks nimmt WhiteHoleFX die aktuelle Ausgabe als Standbild (32 × 18 Pixel, nicht animiert) auf; das Live-Fenster zeigt es auf dem Look-Knopf. Das Bild steht im Projekt (`thumb <breite> <höhe> <hex>` im `look`-Block, siehe `docs/project-format.md`); ältere Projekte ohne Bild bleiben gültig, ihre Knöpfe zeigen nur den Namen (neu speichern holt das Bild nach). Neue Dateien: `project_thumbnail.hpp/cpp`, `look_thumbnail.hpp/cpp`. Tests: `tests/runtime/look_thumbnail_test.cpp`, Rauchtest „Live“.
- **APC-mini-LEDs neu belegt.** Belegtes Pad gelb, aktiver Look grün (auch beim Einblenden), Flash-Look rot, vorgeladener Look gelb blinkend. Vorher war ein belegtes, nicht aktives Pad aus. Tests: `tests/runtime/midi_live_test.cpp`.
- **Live-Fenster: Rasterbreite einstellbar.** Bei mehr als 16 Looks wurden die Knöpfe ab der fünften Zeile abgeschnitten. Das Raster liegt jetzt in einem Scrollbereich (diesen Teil enthält schon 1.1.1), und die Spaltenzahl (1 bis 16, Standard 4) stellst du unter „Einstellungen“ im Live-Fenster ein (wird beim Nutzer gespeichert, nicht im Projekt). Das Live-Fenster bekommt zwei Drittel der Höhe, die Vorschau darüber wird kleiner.
- **MIDI, Stufe 1: Grundlage (noch ohne Nodes und ohne APC-Belegung).** Neue Bibliothek `wh_midi`: `MidiStore` (letzter Stand von
  Reglern und Noten, begrenzte Ereignisliste), `MidiReceiver`, Geräteschnittstelle `IMidiInput`/`IMidiOutput` und Portsuche über
  den Namen (überlebt Ab- und Anstecken). Die Geräte spricht RtMidi 6.0.0 an (ALSA unter Linux, WinMM unter Windows;
  `-DWHITEHOLEFX_MIDI_DEVICES=OFF` oder fehlendes `libasound2-dev` ergibt einen Stub ohne Ports). Studio: neue Seite **MIDI** in
  den Einstellungen (Eingang, Ausgang, letzte Nachricht); `midi/input` und `midi/output` gehören zum Programm, nicht zum Projekt.
  CI: `libasound2-dev` in den Linux-Jobs mit Studio und Paket. Plan: `docs/entwurf-midi.md`, Beschreibung: `docs/midi.md`.
  Tests: `tests/midi/midi_test.cpp`.
- **MIDI, Stufe 2: Nodes und „Lernen“.** Neue Nodes **MIDI CC** (`wh.value.midicc`: Regler als Zahl mit Out min/max, Schwelle, Zeitlimit,
  Halten) und **MIDI Note** (`wh.value.midinote`: `On`, `Velocity`, `Signal`). Im Parameterfenster trägt der Knopf **Lernen** Kanal und
  Reglernummer bzw. Note der nächsten Controller-Nachricht ein (`midi::MidiLearn`, berührt die Ereignisliste des Speichers nicht).
  `MidiStore` merkt sich dafür die letzte Reglernachricht und den letzten Note-On samt laufender Nummer. `BuiltinLibrary::midi` ist der
  gemeinsame Speicher von Nodes und Einstellungsseite. Tests: `tests/midi/midi_nodes_test.cpp`, `tests/midi/midi_learn_test.cpp`.
- **MIDI, Stufe 3: Live-Modus auf dem Akai APC mini (mk1).** Im Live-Fenster rufen die Pads die Looks ab (Raster wie im Fenster,
  erste Zeile oben) und zeigen den Zustand (grün läuft, gelb blinkend vorgeladen, gelb blendet ein); Seitentaste 1 = GO,
  Seitentaste 2 = Live beenden, Fader 9 = Master, Fader 1 = Überblendzeit 0–10 s, Fader 2 = **manuelle Überblendung** (neu
  `LiveDecks::setManualProgress`/`Player::liveManualFade`, mit Mitnahme). Profile (`midi::LiveProfile`) in den
  Programmeinstellungen: zwei vorgefertigte („Looks 4 x 8 mit GO und Fadern“, „Looks 8 x 8 ohne Steuertasten“), eigene per
  Kopieren, Umbenennen, Löschen auf der Seite MIDI. Logik in `runtime::MidiLiveController`. Tests:
  `tests/runtime/midi_live_test.cpp`, `tests/runtime/live_manual_fade_test.cpp`. Beschreibung: `docs/midi.md`.
- **Looks flashen.** Jeder Look kann umschalten (wie bisher) oder flashen: nur solange gehalten, beim Loslassen zurück zum
  vorherigen Look, mit der Zeit des Looks oder eigener Zeit. Einstellbar per Rechtsklick im Live-Fenster, gespeichert im Projekt
  (`look … trigger flash in 0.2 return 0.5`). Auch die Zeit zum **Einblenden** beim Drücken (`in`, `Player::setLookFlashIn`) ist je
  Look einstellbar; ohne Angabe gilt wie bisher die Überblendzeit des Looks bzw. die eigene Zeit des Live-Fensters, eine
  Einblendzeit am Look geht vor. Umstellen auf „umschalten“ löscht sie. Flash hat Vorrang vor „Mit GO“; gilt für Knöpfe und MIDI-Pads gleich
  (`Player::liveDown`/`liveUp`/`setLookTrigger`). Look-Knöpfe reagieren jetzt beim Drücken statt beim Loslassen. Tests:
  `tests/runtime/live_flash_test.cpp`.
- **Live-Steuerung frei belegbar, MIDI und DMX.** Neuer Reiter Einstellungen → **Steuerung** und Zeile „Steuerung belegen“ in den
  Einstellungen des Live-Fensters (siehe nächster Eintrag): GO, Live beenden, Master, Überblendzeit und manuelle Überblendung per
  **Lernen** auf MIDI-Tasten/-Regler oder DMX-Kanäle (`runtime::LiveBindings`, `input::DmxLearn`); das MIDI-Profil bleibt
  Startbelegung. Tests: `tests/runtime/live_bindings_test.cpp`.
- **Live-Fenster: Schaltfläche „Einstellungen“.** Die Zeile „Steuerung lernen“ unten ist weg (verwirrend). Stattdessen blendet die
  Schaltfläche **Einstellungen** oben rechts neben „Zurück zum Editor“ ein und aus: unter jedem Look den Haken **Flash** samt
  Zeiten zum Ein- und Zurückblenden (bisher nur per Rechtsklick auffindbar), die Zeile „Steuerung belegen“ mit den Lernen-Knöpfen und die
  **Menüleiste** des Hauptfensters. Im Live-Modus startet alles ausgeblendet (aufgeräumte Auftrittsansicht, ohne Menüs Ansicht,
  Wiedergabe, Speichern, Testmodus usw.); beim Verlassen des Live-Modus ist die Menüleiste immer wieder da. F9 gilt auch bei
  ausgeblendeter Menüleiste. Der Zustand wird nicht gespeichert. „Zurück zum Editor“ sitzt jetzt oben statt unten. Rauchtest:
  `MainWindow::exerciseLive`.

## 1.1.1

Nur Fehlerkorrekturen gegenüber 1.1.0, keine neuen Funktionen. Veröffentlicht vom Branch `release/1.1.x`; die Fehlerkorrekturen stehen auch in 1.2.0.

- **Live-Fenster: Look-Raster scrollt.** Ab 17 Looks (mehr als vier Zeilen) wurden die unteren Knöpfe abgeschnitten und waren nicht erreichbar; das Raster liegt jetzt in einem Scrollbereich. Neue Prüfung im Studio-Rauchtest (`main_window_live.cpp`).
- **Stillstand im Node-Editor behoben (Beispiel techno, Windows).** Bei bestimmten Fenstergrößen schaukelten sich das automatische Einpassen der Ansicht und die Scrollbalken gegenseitig auf: Einpassen ändert den Bereich, Qt blendet einen Scrollbalken ein oder aus, der Viewport wird schmaler oder breiter, der Editor passt neu ein, und so weiter. Der Hauptthread kam aus der Ereigniswarteschlange nicht mehr heraus (Stillstandsberichte vom 24.11., Version 1.1.0). Jetzt passt der Editor nur neu ein, wenn sich die verfügbare Fläche ohne Scrollbalken (`maximumViewportSize()`) ändert. Rauchtest „Node-Palette“ prüft, dass ein reiner Viewport-Wechsel nicht neu einpasst.

## 1.1.0

Neue Funktionen seit 1.0.0: „Projektion“ (Fixtures als 2D-Fläche, Box-Würfel, Studio-Auswahl), Glow in der 3D-Vorschau standardmäßig aus. Fehlerbehebungen: Datei → Öffnen unter Windows, Absturz beim Fokuswechsel, übersprungene Pixel auf 0 setzbar, Output-Node duplizieren, Testmodus-Knopf. Die Einzelheiten stehen unten.

- **Vorbereitung „Projektion“ (Kern, noch ohne Oberfläche und ohne Projektdatei):** Jedes Fixture kann in `wh_mapping` als 2D-Fläche
  abgebildet werden (`Fixture::projection`: `Volume` = wie bisher, `Faces` = eigenes Bild je Fixture, `Box` = von außen auf die
  Box aller Box-Fixtures projiziert, z. B. ein hohler Würfel aus sechs Matrizen). `Layout::bake` rechnet pro Fixture,
  `Layout::setProjection` stellt um. Projekte ohne projizierte Fixtures bleiben unverändert. Entwurf:
  `docs/entwurf-flaechenabbildung.md`. Tests: `tests/mapping/projection_test.cpp`. Projektdatei: `fixture … projection
  volume|faces|box` (nur geschrieben, wenn nicht `volume`). Es folgen Player-Befehle und die Auswahl im Studio.
- **„Projektion“: Shader-Werte folgen der Projektion.** `@aspect`/`@aspectZ`/`@columns`/`@rows` kommen jetzt aus
  `LedMap::frameBox`/`frameSpacing` (Bezugsgruppe: Volume-Fixtures, sonst Box-Fixtures, sonst erstes Faces-Fixture;
  `docs/field-nodes.md`). Ein Würfel aus sechs 32x32-Matrizen mit Projektion *Box* meldet damit Verhältnis 1 und 32 x 32,
  Labyrinth & Co. zeichnen auf jeder Fläche quadratische Zellen. Ohne projizierte Fixtures unverändert. Tests:
  `tests/mapping/projection_test.cpp`, `tests/executor/sampling_render_stage_test.cpp`, auf der GPU
  `tests/gpu_device/projection_on_device_test.cpp` (Würfel rendert je Fläche wie eine flache 8x8-Matrix).
- **„Projektion“: Player-Befehle.** `Player::setFixturesProjection` stellt mehrere Fixtures auf einmal um,
  `Player::setGroupProjection` tut dasselbe für alle Fixtures einer Gruppe (Namen werden im Layout aufgelöst). Jeder
  Aufruf ist ein Undo-Schritt. Fehler: leere Auswahl, unbekannte Id, Gruppe oder Fixture-Name. Tests:
  `tests/runtime/player_projection_test.cpp`.
- **„Projektion“: Auswahl im Studio.** Das Fixture-Formular (Stage Config → Layout) hat ein Feld **Projektion** (Volumen,
  Flächen, Box); im Gruppen-Menü gibt es **Projektion einer Gruppe**, das alle Fixtures der Gruppe auf einmal umstellt
  (je ein Undo-Schritt). Übersetzungen en/fr/es/uk. Rauchtest: `FixtureForm::exerciseTyped` stellt die Projektion um und zurück.
- **3D-Vorschau: Glow standardmäßig aus.** Kamera, Form-Vorschau und 3D-Vorschau im Hauptfenster starten ohne Schein um leuchtende LEDs; er bleibt in der Kamera-Einstellung zuschaltbar. Test: `tests/preview/view3d_test.cpp`.
- **„Projektion“: Beispiel und Doku.** `examples/3d/wuerfel-hohl.whfx` nutzt jetzt `projection box` an allen sechs Flächen (Test prüft das); `docs/studio.md` erklärt die Auswahl.
- **Neues Beispiel `examples/3d/wuerfel-hohl.whfx`:** hohler Würfel aus sechs Matrizen zu je 32×32 LEDs (Außenhaut, innen leer),
  per `at`/`rotate` zusammengesetzt, Plasma mit Tiefe. Test: `tests/nodes/example_projects_test.cpp` (alle 6144 LEDs liegen auf der Haut).
- **Fix: „Übersprungene Pixel“ lassen sich auf 0 setzen** (Stage Config → Ausgabe). Das Feld hatte das Minimum 1, und der
  Ausgabeplan lehnte 0 bei gesetztem „Überspringen nach je N“ als Fehler ab. Jetzt bedeutet 0 „nichts überspringen“, ohne
  Fehlermeldung. Test: `tests/output/output_plan_test.cpp`.
- **Fix: Datei → Öffnen beendete das Studio unter Windows sofort, ohne Absturzbericht.** Wie schon bei „Speichern unter“ und
  beim Fixture-Export/-Import nutzt auch „Projekt öffnen“ (und die WAV-Auswahl in den Einstellungen) jetzt den Qt-eigenen
  Dialog statt des Windows-Dialogs, dessen Erweiterungen von Fremdprogrammen den Prozess ohne Bericht beenden konnten (nur
  die Sitzungsmarke `crash/session.txt` blieb liegen). Der Quelltext-Test `tests/core/file_dialog_pause_test.cpp` verlangt
  das jetzt für jeden Datei-Dialog des Studios.
- **Fix: Studio ließ sich nach dem Testmodus-Knopf nicht mehr bauen.** `main_window_view3d.cpp` benutzt `TestPanel`, ohne
  `test_panel.hpp` einzubinden (fehlender Include, auf `main` seit dem Merge von #41). Betraf die Qt-Jobs der CI.
- **Zellenzahl automatisch an die Leinwand anpassen.** Die Nodes **Labyrinth** (`cells`, „Cells across“), **Starfield**
  und **Fading Pixels** (`cells`, „Cells per axis“) sowie **Funkeln (1D)** (`cells`) haben jetzt `cells` = 0 als neuen
  Standard: Das Raster entsteht automatisch aus der echten Auflösung (`@columns`/`@rows`), ein Wert > 0 bleibt als
  manueller Override erhalten (wie bei Random Pixels und Digital Rain). Auf einer 32x16-Matrix hat das Labyrinth damit
  ohne Handarbeit 32 x 16 Zellen (eine Zelle je LED); Starfield und Fading Pixels bekommen Spalten × Zeilen Felder statt
  einer festen Zahl je Achse; Funkeln nimmt bei Achse x die Spalten, bei Achse y die Zeilen (Achse z und unbekannte
  Auflösung: 60). Ohne bekannte Auflösung gelten die bisherigen Richtwerte (8 beim Labyrinth, 16 bei Starfield/Fading
  Pixels). **Bestehende Projekte ändern sich**, wo `cells` nie verstellt wurde (der alte Standard war 8, 16 bzw. 60);
  gespeicherte Werte bleiben unverändert. Das Labyrinth rechnet höchstens 64 Zellen über die Breite (wie bisher).
  Tests: `tests/nodes/builtin_nodes_test.cpp`, `tests/gpu_device/cells_auto_on_device_test.cpp`.
- **Knopf „Testmodus“ in der Ansichtsleiste.** Rechts neben 2D/3D/3D Front/Seite/Oben schaltet ein Knopf das Testbild ein
  und aus (bisher ging das Abschalten nur im Fenster Stage Config; in der Vorschau stand nur das Banner „TESTMODUS“).
  Ein: das zuletzt benutzte Testbild, beim ersten Mal der Laufbalken; aus: wie „Testmodus beenden“. Der Knopf folgt auch
  dem Testfenster und dem Laden eines Projekts. Neue Texte in en/fr/es/uk. Prüfung: Rauchtest `exerciseTestButton`
  (CI, Teil von `exerciseView3d`); `TestPanel::active`/`setActive` neu.
- **Fix: Absturz beim Fokuswechsel (Windows-Berichte 17. und 19.11.).** Der Stapel lag nur in Qt
  (`QWidget::setFocus` → `QObject::inherits` liest ein schon freigegebenes Widget). Wahrscheinliche Ursache: Ein Klick
  nimmt einem Eingabefeld den Fokus, ein Signal baut daraufhin das Formular neu auf und löschte den Widget-Baum mit
  dem fokussierten Feld sofort. `ShapeForm::build` (Fixture-Bibliothek) und `ParameterPanel::rebuild` löschen den
  alten Inhalt jetzt erst nach der Ereignisbehandlung (`deleteLater`), wie es `FixtureForm` schon tat. Nicht mit einer
  `.pdb` bestätigt (der Build der Berichte hatte keine); der Rauchtest von `ShapeForm` baut jetzt bei fokussiertem Feld
  neu auf.
- **Fix: falscher „Stillstand“-Bericht beim Fixture-Export/-Import.** Beide Datei-Dialoge liefen ohne `StallPause`; der
  Wächter meldete währenddessen einen Stillstand. Sie laufen jetzt mit Pause und (wie „Projekt speichern unter“) mit
  dem Qt-eigenen Dialog. Neuer Test `tests/core/file_dialog_pause_test.cpp` verlangt eine `StallPause` bei jedem
  `QFileDialog::get…` im Studio.
- **Berichte nennen den Build.** Die erste Zeile der Absturz- und Stillstandsberichte lautet jetzt zum Beispiel
  `WhiteHoleFX 1.0.0 (commit-5a6da9d507_lauf-44056022233)`: Commit und (in der CI) Lauf-Nummer. Damit lässt sich ein
  Bericht dem richtigen Build und der richtigen `.pdb` zuordnen; die Versionsnummer allein unterschied CI- und
  Release-Lauf desselben Stands nicht.
- **Fix: Output-Node duplizieren machte das Bild dunkel.** Ein eingefügter oder duplizierter Output-Node wurde
  immer zum Ausgang des Projekts, auch wenn er (als bloße Kopie) keine eigene Quelle hatte. Jetzt bleibt der bisherige
  Ausgang, wenn er schon ein Output-Node ist: Die Kopie läuft als zusätzlicher Node parallel (alle Outputs mit
  Effekt werden ohnehin zusammengefasst, siehe „Mehrere Outputs“). Nur ohne bisherigen Ausgang, oder wenn dieser
  kein Output-Node ist (altes Projekt), übernimmt der eingefügte Output wie bisher. Tests:
  `tests/runtime/output_duplicate_test.cpp`, angepasst `tests/runtime/node_clipboard_test.cpp`.
- **Fix: neue Projekte zeigten die Vorlagen-Bauform „Matrix 16x8“ in der Fixture-Bibliothek.** Wer im leeren Studio
  ein Fixture hinzufügte, eine Bauform neu anlegte oder eine Fixture-Datei importierte, legte damit still ein Projekt
  aus der Vorlage an. Deren Fixture wurde zwar ersetzt, die Bauform „Matrix 16x8“ blieb aber in der Liste und stand
  neben dem Neuen. Jetzt entfernt `Player::dropSoleFixtureType` die Bauform der Vorlage (das Vorlagen-Fixture behält
  seine Form), bevor etwas Eigenes entsteht. Test: `tests/runtime/start_template_test.cpp`.
- **Englische README und Screenshot.** Neue Datei `README.en.md` (vollständige Übersetzung der README, mit
  Link zurück zur deutschen Fassung); die deutsche `README.md` verlinkt sie oben. Der Screenshot der Oberfläche
  liegt unter `docs/images/studio-color-ramp.png` und ist in beiden README eingebunden.

## 1.0.0

- **Aus der Testphase heraus: Versionssprung auf 1.0.0.** Keine inhaltliche Änderung gegenüber 0.92.0 (siehe
  unten) - nur die Aussage, dass WhiteHoleFX jetzt als nutzbar statt als Testversion gilt. Offene
  Backlog-Punkte (MIDI, Sequencer-Port-Ausblenden, Zonen-Node, Projektions-Ausgabe, Remote-Web-UI,
  Headless/Pi-Support) bleiben davon unberührt und werden weiterhin erst nach ausdrücklicher Freigabe
  angegangen (siehe CLAUDE.md).

## 0.92.0

- **Lizenzwechsel: PolyForm Shield 1.0.0 → GNU General Public License Version 3 (GPL-3.0).** Grund: eine
  kostenlose Code-Signierung für Windows (zum Beispiel über SignPath) setzt eine von der OSI anerkannte
  Open-Source-Lizenz voraus - PolyForm Shield zählt nicht dazu. GPL-3.0 ist davon die mit copyleft am
  strengsten wirkende OSI-Lizenz: kommerzielle Nutzung bleibt ausdrücklich erlaubt, wer die Software aber
  (verändert oder unverändert) weitergibt, muss den Quellcode mitgeben und das Ergebnis ebenfalls unter der
  GPL-3.0 stellen - ein Closed-Source-Fork ist damit nicht mehr möglich. Geprüft: alle gebundenen
  Drittbibliotheken (Qt 6 LGPL-3.0, wgpu-native MIT/Apache-2.0, miniaudio Public Domain/MIT-0, Catch2 nur in
  Tests) sind mit GPL-3.0 verträglich; einzige Autorin bisher ist diese Session, also keine offenen
  Zustimmungen Dritter nötig. `LICENSE` (Volltext), `NOTICE`, README, `packaging/linux/copyright`,
  `packaging/windows/LIESMICH.txt`/`RELEASE_NOTES.md` sowie der Info-Text im Programm ("Über WhiteHoleFX",
  inkl. Übersetzungen) angepasst. Versionen bis 0.21.0 bleiben unter Apache License 2.0, Versionen 0.22.0 bis
  0.92.0 bleiben unter PolyForm Shield 1.0.0 - nur künftige Versionen stehen unter der GPL-3.0.
- **Vier Rückmeldungen zur eben erschienenen Fixture/Layout-Umstellung (siehe unten), alle in einem Schritt
  umgesetzt** (vom Nutzer so gewünscht: "mach alles auf einmal, ich will aus der testversion endlich raus").
  1. **Reiter Fixtures: keine Bibliothek mehr, nur noch Export/Import.** Die automatisch geladene, im
     Hintergrund mit der Show zusammengeführte Fixture-Bibliothek (`fixture-library.whfx`,
     `fixture_catalog.hpp/cpp`, `mergedFixtures()`) ist komplett entfernt - die Liste zeigt jetzt wieder nur
     die Fixtures dieser einen Show. Stattdessen **Export** (schreibt das gewählte Fixture als eigene Datei,
     `*.whfx-fixture`, frei gewählter Pfad per Dateidialog) und **Import** (liest eine solche Datei, legt ihre
     Fixtures in dieser Show an; ein Namenskonflikt wird automatisch eindeutig gemacht statt zu überschreiben).
     Neu in `wh_project`: `writeFixtureExport`/`parseFixtureExport` (vorher `writeFixtureLibrary`/
     `parseFixtureLibrary`, gleiches Format). Die Controller-Bibliothek (`controller-library.whfx`) ist davon
     **nicht** betroffen und bleibt wie bisher.
  2. **Layout-Tab: Fixture-Liste aktualisiert sich jetzt beim Öffnen des Tabs** - ein eben im Reiter Fixtures
     angelegtes Fixture taucht sofort oben im Layout-Tab auf, nicht erst nach "Patchen". Neues
     `LayoutPanel::refreshTypes()` (dirty-Flag plus `showEvent()`, analog zu `FixtureLibraryPage`/`OutputPage`),
     aufgerufen aus `MainWindow::refreshStageViews()`.
  3. **Layout-Tab: beide Listen (Fixtures, Fixtures auf der Bühne) per Ziehgriff höhenverschiebbar** statt
     fest auf wenige Zeilen begrenzt (`QSplitter`, vertikal, zwischen den beiden Bereichen).
  4. **Neuer Controller: Adresse immer `127.0.0.1` (localhost) vorbelegt**, um nicht versehentlich an ein
     echtes Gerät zu senden - gilt für jeden neu angelegten Controller ("Controller +" im Reiter Ausgabe); das
     Beispielprojekt bei Strg+N nutzte bereits `127.0.0.1`.
- **Fixtures und Layout: eine gemeinsame Fixture-Liste statt getrennter „Bauform“/„Fixture“-Begriffe, Patchen
  mit Anzahl** (vom Nutzer anhand des GrandMA3-Vorbilds gewünscht: eine Fixture-Bibliothek, aus der man direkt
  mit Anzahl patcht und jedes Exemplar eine eigene ID bekommt, statt vorher eine „Bauform“ in die Show zu holen).
  Umgesetzt wie in drei Rückfragen festgelegt: (1) **Terminologie** - durchgängig „Fixture“ für Definition und
  platziertes Exemplar, kein eigenes Wort mehr für die Definition; Unterscheidung nur noch über den
  Zusammenhang (z. B. „in der Bibliothek“ vs. „im Layout gepatcht“). (2) **Eine gemeinsame Liste** - neuer
  Helfer `fixture_catalog.hpp/cpp` (`mergedFixtures()`) führt die Fixtures dieser Show und die der
  Benutzerbibliothek nach Name eindeutig zusammen; sowohl der Reiter Fixtures (`fixture_library_page.cpp`,
  vorher zwei getrennte Listen „Fixtures“/„Gespeicherte Fixtures“) als auch der Reiter Layout
  (`layout_panel_types.cpp`) zeigen jetzt dieselbe eine Liste. Ein nur in der Bibliothek gespeichertes Fixture
  lässt sich ansehen, aber nicht bearbeiten; jede Bearbeitung (Umbenennen, Maße ändern im Reiter Fixtures,
  Patchen im Reiter Layout) übernimmt es dafür zuerst automatisch in diese Show (`ensureInProject()` bzw.
  `LayoutPanel::ensureTypeInProject()`) - der frühere eigene Schritt „In Show übernehmen“ (und „Alle
  übernehmen“) entfällt, ebenso die zugehörige Datei `fixture_library_user.cpp`. „Entfernen“ (Show) und „Aus
  Bibliothek löschen“ bleiben zwei unabhängige, je nach Herkunft aktivierte Knöpfe. (3) **Patchen mit Anzahl**
  - der Reiter Layout hat jetzt ein Anzahl-Feld neben der Liste; „Patchen“ (vorher „Auf die Bühne“, ein
  Exemplar pro Klick) legt so viele Exemplare an, wie die Anzahl angibt, jedes mit eigenem Namen und freiem
  Patch (`LayoutPanel::addFromType(name, count)`). Durchgängige Umbenennung „Bauform“ → „Fixture“ in Oberfläche
  und Doku (`docs/studio.md`, `docs/tutorial/de.md`, `docs/mapping.md`, `docs/project-format.md`), inklusive
  der Formular-Felder im Reiter Layout („Fixture“ statt „Bauform“, „Neues Fixture aus dieser Form …“).
- **Layout-Tab: Fixture-Bibliothek nicht mehr von hier aus erreichbar, nur noch im Reiter Fixtures** (vom
  Nutzer gewünscht: Bauformen dürfen ausschließlich im Reiter Fixtures entstehen bzw. aus der Bibliothek
  geholt werden). Die zweite, abkürzende „Fixture-Bibliothek“-Liste im Reiter Layout (`layout_panel_catalog.cpp`,
  `takeOverFromCatalog`) ist entfernt; „Fixtures in Show“ bleibt dort als einzige Liste zum Platzieren von
  Exemplaren einer schon vorhandenen Bauform.
- **Eigener Node-Name steht jetzt zusätzlich zum Automatiknamen, nicht statt ihm** - z. B.
  "DMX Channel 2 (Eingangstür)" statt nur "Eingangstür" (vom Nutzer gewünscht: der Automatikname sollte auf
  einen Blick sichtbar bleiben, auch wenn der Node umbenannt wurde). Format "Automatikname (Beschriftung)",
  betrifft alle Stellen, die den Anzeigenamen eines Nodes zeigen (Graph-Editor, Parameter-Dock,
  DMX-Monitor-Tooltip/"Node"-Menü) - zentral in `node_display_name.cpp` (`nodeDisplayNames`). Der
  Umbenennen-Dialog (`NodeEditor::renameNodeInteractive`) füllt sich jetzt mit dem reinen, eigenen Namen
  vor (`Graph::findNode`) statt mit dem (jetzt kombinierten) Anzeigenamen - sonst hätte ein unverändertes
  Bestätigen den Automatiknamen in den eigenen Namen zurückgeschrieben. Neue Tests
  (`node_display_name_test.cpp`).
- **DMX-Monitor: Zellenfarbe/Tooltip blieben nach einem Umpatchen anderswo veraltet stehen, bis man das
  Universe neu auswählte** (vom Nutzer gemeldet: "wenn ich den Node versetze, wird die Farbe nicht mit
  geändert"). Beide Monitore (`dmx_monitor_panel.cpp`, `dmx_output_monitor_panel.cpp`) berechneten
  Tooltip und Zellenfarbe bisher nur bei einem Protokoll-/Universe-Wechsel neu, nicht aber wenn sich die
  Belegung eines Kanals anderswo änderte (Parameterfenster, Umpatchen über das jeweils andere Monitor-
  Fenster, Entfernen eines Nodes). `refresh()` (läuft schon jeden Frame, solange der Reiter sichtbar ist)
  berechnet Tooltip/Farbe jetzt bei jedem Aufruf neu, statt nur `onSelectionChanged()` das zu überlassen.
- **DMX-Monitor: vier vom Nutzer gemeldete Fehler/Wünsche behoben.**
  1. **Zellentext zeigt nur noch die reine Zahl** (0–255) statt zusätzlich des Namens der Belegung in einer
     zweiten Zeile - der Name führte bei langen Namen zu abgeschnittenem Text ("…") in der schmalen Zelle.
     Betrifft beide Monitore (`dmx_monitor_panel.cpp`, `dmx_output_monitor_panel.cpp`); der Name steht
     weiterhin ausschließlich im Tooltip (unverändert). Die zuvor für die Namensanzeige in der Zelle
     gepflegten `listenerNames_`/`occupantNames_`-Felder sind damit entfallen.
  2. **Entfernter DMX-Kanal-Pool-Patch blieb im DMX-Ausgangs-Monitor (und am echten Ausgang) auf dem alten
     Wert stehen**, statt auf 0 zurückzufallen: `OutputPipeline` sendete einen internen Kanal-Pool-Slot
     bisher nur, solange tatsächlich jemand hineinschrieb, und verstummte danach einfach, ohne je einen
     Nullen-Frame zu schicken - das ließ sowohl echte Hardware als auch `SentDmxStore` (und damit den
     Monitor) für immer beim letzten Wert stehen. Neues `wasUsed`-Feld an `OutputPipeline::ChannelSlot`
     (`output_pipeline.hpp`) sorgt jetzt für genau einen zusätzlichen Nullen-Frame beim Verstummen
     (`sendAll()`, `output_pipeline.cpp`), danach bleibt der Slot wie gewohnt stumm. Betrifft nicht nur den
     Monitor, sondern auch echte angeschlossene Geräte (werden jetzt wirklich dunkel statt den letzten Wert
     zu halten).
  3. **Neu: "Patch aufheben" für einen DMX-Kanal-Pool-Patch direkt aus dem DMX-Ausgangs-Monitor** -
     Rechtsklick auf eine vom Pool belegte Zelle → Untermenü "Node" (dasselbe Untermenü, das auf einer
     freien Zelle das Patchen anbietet) → "Patch bearbeiten (Pool-Kanal N)…" (bisheriges Verhalten, jetzt im
     Untermenü) oder neu "Patch aufheben" - entfernt den Patch sofort, ohne den Umweg über die DMX-Kanal-
     Pool-Tabelle (neues Signal `requestRemovePoolPatch`, verdrahtet in `MainWindow::buildDmxMonitor` nach
     demselben Filter-Muster wie `DmxPatchTable::removeSelectedPatch`, nur nach `poolChannel` statt
     Zeilenindex).
  4. **"Neues Fixture hier patchen…" aus dem DMX-Ausgangs-Monitor entfernt** - eine freie Zelle bietet jetzt
     nur noch das Untermenü "Node" (Patchen eines `wh.output.dmx`/`wh.output.dmxcolor`-Nodes); Fixtures
     patcht man ausschließlich über den Reiter Fixtures bzw. die Fixture-Patch-Tabelle. Der dafür gebaute
     Weg (`LayoutPanel::addFromDialogAt`, `AddFixtureDialog::prefillManualPatch`, das Signal
     `requestManualPatch`) ist komplett entfernt, ebenso die dafür nötige Disconnect/Reconnect-Behandlung im
     Rauchtest (`MainWindow::exerciseDmxOutputMonitor`) - keiner der verbleibenden Menüpunkte öffnet noch
     einen modalen Dialog.
- **Layout-Tab umgebaut: Fixture-Bibliothek oben, „Hinzufügen“- und „Vorlagen“-Knopf entfernt** (vom
  Nutzer vorgegeben, vier Punkte). Oben im Reiter Layout steht jetzt zuerst die **Fixture-Bibliothek**
  (alle gespeicherten Bauformen, dieselbe Benutzerbibliothek wie im Reiter Fixtures unter „Gespeicherte
  Fixtures"; neue Datei `layout_panel_catalog.cpp`, `LayoutPanel::fillCatalogList`/`takeOverFromCatalog`);
  Doppelklick oder „In Show übernehmen" holt eine Bauform von dort in die Show. Darunter, umbenannt von
  „Bauformen in dieser Show" zu **Fixtures in Show**, die bisherige Liste der Bauformen der Show
  unverändert in ihrer Funktion (Doppelklick/„Auf die Bühne" legt ein Exemplar an). Beide Listen zeigen
  hinter dem frei vergebenen Namen zusätzlich die Original-Bezeichnung der Form (z. B. „Kachel 5x3 —
  2D-Matrix"; neue Datei `fixture_shape_label.hpp/.cpp`), damit ein frei gewählter Name nicht verschleiert,
  was dahintersteckt. Der Knopf „Hinzufügen …" ist aus dem Layout-Tab entfernt (Anlegen geht jetzt nur noch
  über eine Bauform oder über den Dialog im Menü Stage Config - `AddFixtureDialog`/`addFromDialog` sind
  unangetastet; den damaligen zweiten Zugang, den Rechtsklick im DMX-Ausgangs-Monitor, gibt es seitdem
  ohnehin nicht mehr, siehe weiter unten „DMX-Monitor: 'Neues Fixture hier patchen…' entfernt").
  Der Knopf „Vorlagen" ist komplett entfernt (`layout_panel_library.cpp` gelöscht): Die alte, separate
  Vorlagen-Bibliothek (`project::FixtureTemplate`/`FixtureLibrary`, je eine `.whfx`-Datei pro Vorlage im
  Ordner `fixtures`) war seit der Benutzerbibliothek (`user_library.hpp`, eine gemeinsame Datei
  `fixture-library.whfx`) nur noch für dieses eine, jetzt gestrichene Menü in Gebrauch - Backend
  (`fixture_template.hpp/.cpp`) und sein eigener Test (`fixture_template_test.cpp`) sind mit entfernt.
- **Layout: Bauform wird Pflicht, Form nur noch im Reiter Fixtures bearbeitbar** (vom Nutzer entschieden:
  Fixtures sollen "nur im Fixtures-Tab bearbeitet werden können"). Bisher legten „Matrix“, „Strip“ und der
  Dialog „Fixture hinzufügen“ ein typloses Fixture mit „eigener Form“ an - bearbeitbar direkt im Reiter
  Layout, aber unsichtbar im Reiter Fixtures (daher wirkte die Bauform-Bibliothek dort oft leer, obwohl
  schon Fixtures im Layout standen). Jetzt entsteht beim Anlegen (Matrix/Strip-Knopf, Dialog, Punktwolken-
  Import) immer zuerst eine neue Bauform in der Bibliothek, das Fixture ist von Anfang an nur noch ein
  Exemplar davon. Das Formular im Reiter Layout zeigt dafür nur noch Name, Lage, Drehung und die Bauform
  (als Verweis) - die Felder zur Form selbst (Spalten/Zeilen, LED-Zahl, Verkabelung …) sind daraus komplett
  entfernt; ändern lässt sich die Form nur noch an der Bauform im Reiter Fixtures. Ein Fixture aus einer
  älteren Projektdatei ohne Bauform zeigt einen Hinweis statt der Formfelder; der neue letzte Eintrag im
  Bauform-Feld, „Neue Bauform aus dieser Form …“, legt aus der aktuellen Form eine benannte Bauform an und
  weist sie zu - der Weg zurück in die Bibliothek für solche Altfälle, und zugleich ein Fork für ein schon
  zugewiesenes Fixture.
- **Fix: "Patch +" im DMX-Kanal-Pool (Ausgabe → DMX-Kanal-Pool) funktionierte nur beim ersten Klick**
  (vom Nutzer gemeldet: „ich kann nur einmal einen Patch hinzufügen... danach funktioniert der Button
  nicht mehr"). `DmxPatchTable::addPatch()` fügte jeden neuen Eintrag mit dem Standard-Pool-Kanal 1 ein
  (`output::DmxChannelPatch{}`); ab dem zweiten Klick überschnitt sich der neue Eintrag damit immer mit
  dem schon bestehenden ersten, `setDmxPatches` scheiterte an der Überschneidungsprüfung
  (`OutputPipeline::create`) und `addPatch()` rief dann `rebuild()` gar nicht erst auf - der Button
  schien ab da nichts mehr zu tun. Jetzt sucht `addPatch()` den nächsten freien Pool-Kanal nach den
  schon bestehenden Einträgen.
- **Nodes benennbar** (vom Nutzer gewünscht: "dmx nodes mussen benamt werden können, (anderer nodes am
  besten auch) sonst gerät man schnell durcheinander wenn man 32 dmx nodes hat"). Rechtsklick auf einen
  Node im Node-Editor → "Node umbenennen …" gibt ihm einen eigenen Namen statt des Node-Typs; erscheint
  überall, wo der Node namentlich auftaucht (Node-Editor, Parameter-Dock, das Menü "Node" im DMX-Monitor).
  Leerer Name löscht den eigenen Namen wieder - ohne ihn zeigt die Oberfläche weiterhin den Anzeigenamen
  des Typs, durchnummeriert bei mehreren Nodes desselben Typs (bisher nur fürs Parameter-Dock und den
  Node-Editor berechnet, jetzt auch fürs "Node"-Menü im DMX-Monitor - zwei `wh.output.dmx`-Nodes ohne
  eigenen Namen heißen dort jetzt "DMX Out 1"/"DMX Out 2" statt beide "DMX Out"). Gespeichert als neue,
  optionale `label`-Zeile im node-Block der Projektdatei; bleibt beim Kopieren/Duplizieren erhalten
  (`node_clipboard.cpp`, dieselbe Baustelle wie der `targets`-Fix oben).
- **DMX-Monitor: Name des gepatchten Objekts direkt in der Zelle** (vom Nutzer gewünscht: „den Namen des
  gepatchten Objekts anzeigen, nicht nur die Farbe"). Beide Monitore (Eingang und Ausgang, Ansicht →
  DMX-Monitor) zeigen eine belegte Zelle jetzt mit Wert **und** Name, statt den Namen nur im Tooltip beim
  Hovern zu nennen: Eingang zeigt Node-Name, „Master-Helligkeit", „Live-Look-Auswahl" oder
  „Live-Überblendzeit"; Ausgang zeigt den Fixture-Namen bzw. „Pool-Kanal N" (ein DMX-Kanal-Pool-Eintrag hat
  selbst keinen Namen). Wird wie Tooltip und Zellenfarbe nur bei einem Protokoll-/Universe-Wechsel neu
  berechnet, nicht jeden Frame. Eine freie Zelle zeigt weiterhin nur den Wert bzw. „–".
- **Layout: Fixture per Rechtsklick entfernen** (vom Nutzer gewünscht, Teil einer größeren Stage-Config-
  Auffrischung). Rechtsklick auf einen Eintrag der Fixture-Liste im Reiter Layout entfernt genau das
  Fixture unter dem Mauszeiger, unabhängig von der aktuellen Auswahl - ergänzt den bestehenden
  "Entfernen"-Knopf, der nur die aktuelle Auswahl löscht.
- **Fix: Ziel (Fixture/Gruppe/Region) eines Output-Nodes ging beim Kopieren/Duplizieren verloren.** Ein
  `wh.output.canvas`-Node mit zugewiesenem Ziel (`Player::setOutputTargets`) zeichnete nach dem Duplizieren
  oder Kopieren/Einfügen (Strg+D bzw. Strg+C/Strg+V) stillschweigend auf die volle Leinwand statt auf das
  ursprüngliche Ziel - die Zwischenablage (`ClipboardNode`, `node_clipboard.cpp/.hpp`) kopierte bisher nur
  `typeId`, Position und Parameter, nie das separate `targets`-Feld. Jetzt wird `targets` mitkopiert und beim
  Einfügen über `Graph::setTargets` wiederhergestellt; betrifft auch Node-Presets, die auf derselben
  Zwischenablage aufbauen. Neuer Test in `node_clipboard_test.cpp`.
- **Beispiele aufgefrischt** (vom Nutzer angestoßen: „Beispiele sind kaputt/veraltet"). Eine Prüfung ergab,
  dass kein Beispiel tatsächlich fehlerhaft ist - alle kompilieren weiterhin, der Test `Beispiele: jede Datei
  in examples/ …` bleibt grün -, aber drei Dinge waren veraltet: (1) Kommentar-Kopfzeilen mit dem
  Aufrufbefehl zeigten noch auf den alten flachen Pfad (`examples/<datei>.whfx` statt `examples/<gruppe>/
  <datei>.whfx`) aus der Zeit vor der Aufteilung in Unterordner - betraf `einstieg/looks.whfx`,
  `einstieg/regler.whfx`, `einstieg/wand.whfx`, `effekte/funken.whfx`, `effekte/gewitter.whfx`,
  `effekte/kaleidoskop.whfx`, `effekte/laufschrift.whfx`, `audio/audio.whfx`, `audio/oszilloskop.whfx`,
  `audio/takt.whfx`; (2) `kaleidoskop.whfx`, `labyrinth.whfx`, `laufschrift.whfx`, `pong.whfx` und
  `pong-takt.whfx` setzten noch von Hand `aspect 2` für ihre 32×16-Wand - seit dem automatischen
  `@aspect`-Standard (0.92.0, siehe oben) ist das redundant, entfernt und die erklärenden Kommentare
  entsprechend umformuliert; per Snapshot-Vergleich bestätigt, dass der automatische Standard optisch
  identisch bleibt; (3) `docs/examples.md` fehlten zwei Zeilen (`einstieg/zwei-ausgaenge.whfx`,
  `audio/techno.whfx`) - ergänzt. Inhaltlich unverändert bleiben alle anderen Beispiele (Spiele-Logik,
  DMX-Beispiel, alle fünf 3D-Beispiele, die Bogen-CSV) - dort war nichts veraltet.
- **Vereinheitlichte Node-Adressierung im DMX-Monitor, Richtung passend zum Monitor** (vom Nutzer gewünscht:
  DMX-Ein/-Aus/-Color-Nodes per Rechtsklick im Monitor adressieren können, Fixtures dabei ausdrücklich außen
  vor lassen). Das Rechtsklick-Untermenü im Reiter „Eingang", das die Adresse eines schon vorhandenen
  `wh.value.dmx`/`wh.value.dmxcolor`-Nodes patcht, heißt jetzt **„Node"** statt „DMX Out" - umbenannt, weil
  ein Node im Graphen selbst „DMX Out" heißen kann (`wh.output.dmx`), was beim Nutzer zu der (berechtigten)
  Rückmeldung führte, der Monitor „findet keine zuweisbaren Nodes", obwohl ein solcher Node im Projekt stand:
  er suchte nach dem falschen „DMX Out" (siehe vorheriger Eintrag in dieser Liste zur Look-Suche). Der Reiter
  „Ausgang" bekommt ein neues, gleichnamiges Untermenü **„Node"** für die Schreib-Richtung: listet alle
  `wh.output.dmx`/`wh.output.dmxcolor`-Nodes des Projekts (neues `runtime::findDmxOutputValueNodes`/
  `Player::dmxOutputValueNodes()`, look-aware wie die Lese-Richtung) und patcht beim Anklicken den internen
  Pool-Bereich des gewählten Nodes auf die angeklickte Adresse (neues `Player::patchDmxOutputValueNode()`,
  legt einen `DmxChannelPatch` an oder aktualisiert den bestehenden - `destination` bleibt dabei erhalten).
  Bewusst zwei getrennte Untermenüs/Signale statt eines gemeinsamen: Empfangs- und Sende-Adressraum sind
  unterschiedliche Dinge, auch bei gleicher Universe-Nummer, und Fixtures patchen weiterhin ausschließlich
  über „Neues Fixture hier patchen…" bzw. die bestehende Fixture-Patch-Tabelle, nie über das neue Untermenü -
  diese Trennung war dem Nutzer ausdrücklich wichtig. Eigene Tests in `dmx_listener_test.cpp` und
  `player_dmx_listener_test.cpp` (Laufzeit-Ebene), Rauchtest-Erweiterung in `DmxOutputMonitorPanel::exercise()`.
- **DMX-Monitor als eigenes Fenster statt zwei Docks** (vom Nutzer gewünscht). Eingangs- und Ausgangs-Monitor
  liegen jetzt als Reiter „Eingang"/„Ausgang" in einem eigenen, nicht-modalen Fenster (Ansicht → DMX-Monitor,
  F6) - nach demselben Muster wie „Stage Config" (`stage_setup_window.hpp`): lässt sich auf einen zweiten
  Bildschirm ziehen, bleibt bedienbar, während die Vorschau im Hauptfenster läuft, Geometrie wird gemerkt.
  Anders als Stage Config schließt der Live-Modus dieses Fenster nicht, da ein reiner Monitor die Bühne nicht
  verändert. Neue Datei `dmx_monitor_window.hpp/cpp`; die beiden Panels selbst (und ihre Rechtsklick-Logik)
  sind unverändert, nur ihr Dock-Rahmen ist weg.
- **Fix: „DMX Out" fand einen `wh.value.dmx`/`wh.value.dmxcolor`-Node nicht, der nur in einem gespeicherten
  Look steckt.** Ein Look (siehe [Looks und Live-Betrieb](docs/studio.md)) hat einen eigenen, kleinen Graphen
  (`project::Look::graph`) statt des gerade im Editor offenen Hauptgraphen; `Player::dmxValueNodes()` hat
  bisher nur Letzteren abgesucht, darum zeigte „DMX Out" fälschlich „Keine DMX-Wert-Nodes im Projekt", sobald
  der betreffende Node nur in einem (gerade nicht geladenen) Look vorkam. Durchsucht jetzt zusätzlich jeden
  gespeicherten Look (`DmxValueNodeRef::lookIndex` sagt, aus welchem), und das Patchen eines solchen Nodes
  schreibt über neues `Player::setLookNodeParameter()` gezielt in den Graphen des betroffenen Looks statt in
  den (dafür falschen) Hauptgraphen - Node-IDs sind je Graph eigenständig, ein Look bekommt beim Speichern
  frische IDs (`captureLook`). `DmxMonitorPanel::requestPatchNode`/`MainWindow::patchDmxValueNode` reichen den
  Look-Index entsprechend weiter. Eigene Tests in `player_dmx_listener_test.cpp`.
- **DMX-Monitor (Ansicht → DMX-Monitor), Schritt 1 des DMX-Patch/Monitor-Gitters.** Neues Dock, reine
  Anzeige: alle 512 Kanäle eines wählbaren Protokolls und Universe als Gitter (16 Spalten, 32 Zeilen),
  Zellwert = zuletzt empfangener DMX-Wert oder „–" ohne Paket; eine Statuszeile sagt, ob das Signal aktiv
  ist oder vor mehr als 5 Sekunden zuletzt kam. Beim Start versteckt, aktualisiert sich nur, solange
  sichtbar (512 Zellen jeden Frame kostet nur, wenn man hinschaut). Dafür neues `DmxStore::readAll`
  (ganzes Universe in einer Sperre statt 128 einzelner `read()`-Aufrufe) mit eigenen Tests
  (`tests/input/dmx_store_test.cpp`). Noch keine Zuordnung per Rechtsklick zu Fixture-Patch oder
  DMX-Kanal-Pool (Schritt 3 des größeren Vorhabens) und noch kein eigener Ausgangs-Monitor (Schritt 2).
- **DMX-Ausgangs-Monitor (Ansicht → DMX-Ausgangs-Monitor), Schritt 2 des DMX-Patch/Monitor-Gitters.**
  Dasselbe Gitter wie der DMX-Monitor, aber für die zuletzt gesendeten statt empfangenen Art-Net/sACN-Werte;
  DDP bleibt außen vor (byteweise statt per Universe adressiert, kein Universe-Raster). Dafür neues
  `output::SentDmxStore` in `wh_output` (thread-sicherer Zwischenspeicher nach demselben Muster wie
  `input::DmxStore`, aber unabhängig davon und mit eigenen Tests, `tests/output/sent_dmx_store_test.cpp`),
  geschrieben von `OutputPipeline::sendSlot` über ein neues `OutputConfig::sentDmx` (eigener Test in
  `output_pipeline_test.cpp`) und durchgereicht über `SessionDeps`/`buildOutput` bis zum `Player`, der ihn
  session-übergreifend hält (`Player::outputMonitor()`).
- **Rechtsklick-Zuordnung in beiden DMX-Monitoren und „Wer hört zu"-Overlay, Schritte 3 und 4 des
  DMX-Patch/Monitor-Gitters.** Eingang (DMX-Monitor): der Tooltip jeder Zelle nennt jetzt, wer sie liest —
  ein Node im Graphen oder, ohne eigenen Node, Master-Helligkeit/Live-DMX (neue `runtime::DmxInputListener`/
  `findDmxListenerInGraph`, `Player::dmxListenerAt`, eigene Tests); Rechtsklick auf eine freie Zelle bietet
  an, sie als Master-Helligkeit-, Live-Look-Auswahl- oder Live-Überblendzeit-Kanal zu verwenden (wirkt wie
  die gleichnamige Einstellung und wird genauso gespeichert), eine belegte Zelle zeigt nur den Tooltip-Text,
  deaktiviert. Ausgang (DMX-Ausgangs-Monitor): Rechtsklick zeigt bei einer schon gepatchten Zelle, was dort
  sendet (Fixture oder DMX-Kanal-Pool, neue `runtime::DmxOutputOccupant`/`findDmxOutputOccupant`,
  `Player::dmxOutputOccupantAt`, eigene Tests), bei einer freien Zelle „Neues Fixture hier patchen…" —
  öffnet den bestehenden Dialog „Fixture hinzufügen" vorbefüllt (neues `AddFixtureDialog::prefillManualPatch`,
  `LayoutPanel::addFromDialogAt`). Beide Rauchtests lösen die echten Menüpunkte aus, ohne den blockierenden
  `exec()` eines Menüs oder Dialogs selbst aufzurufen.
- **DMX-Ausgangs-Monitor: „Wer hört zu"-Overlay und Bearbeiten eines bestehenden Patches per Rechtsklick**
  (zwei nachträglich freigegebene Erweiterungen des DMX-Patch/Monitor-Gitters, über Schritt 3/4 hinaus).
  Jede Zelle zeigt jetzt per Tooltip, was dort gepatcht ist (Fixture mit Namen oder DMX-Kanal-Pool mit
  erstem Pool-Kanal) — analog zum „Wer hört zu"-Overlay des Eingangs, ebenfalls nur bei einem Protokoll-/
  Universe-Wechsel neu berechnet. Der Rechtsklick auf eine schon gepatchte Zelle bietet jetzt „Fixture-
  Patch bearbeiten …" bzw. „DMX-Kanal-Pool-Patch bearbeiten …" an, statt nur anzuzeigen, wer belegt: das
  öffnet Stage Config auf der Seite Ausgabe und springt dort zur passenden Zeile (neues
  `PatchTable::selectFixture`/`DmxPatchTable::selectPoolChannel`, `OutputPage::selectFixture`/
  `selectPoolChannel`, `StageSetupWindow::openOutputFixture`/`openOutputPool`). Dafür trägt
  `runtime::DmxOutputOccupant` jetzt auch die `FixtureId` des gefundenen Fixtures. Rauchtest legt dafür
  vorübergehend einen DMX-Kanal-Pool-Patch auf einem sonst ungenutzten Universe an und entfernt ihn danach
  wieder.
- **DMX-Monitor: Rechtsklick-Menü neu gegliedert (Master/Live Kanal/DMX Out) und neue Kategorie „DMX Out"**
  (nachträglich freigegebene Erweiterung des DMX-Patch/Monitor-Gitters). Das bisher flache Menü einer
  freien Zelle gliedert sich jetzt in drei Untermenüs: „Master" (Masterdimmer-Kanal — bestehende Funktion,
  nur umsortiert) und „Live Kanal" (Live-Look-Auswahl/-Überblendzeit-Kanal — ebenfalls bestehend, nur
  umsortiert) sowie neu „DMX Out": listet alle `wh.value.dmx`/`wh.value.dmxcolor`-Nodes des Projekts
  namentlich auf, Klick patcht die Adresse (Protokoll/Universe/Kanal) der angeklickten Zelle direkt auf
  den gewählten Node — dieselben drei Parameter, die auch das Parameterfenster setzt. Dafür neues
  `runtime::findDmxValueNodes`/`Player::dmxValueNodes` (listet die Nodes, eigene Tests) und
  `MainWindow::patchDmxValueNode` (schreibt über `Player::setParameter`, Fehler über die Statuszeile, wie
  beim bestehenden Node-Parameterfenster). Rauchtest legt dafür vorübergehend einen `wh.value.dmx`-Node an,
  löst den neuen Menüpunkt aus und prüft die echte Adressänderung, bevor der Node wieder entfernt wird.
- **DMX-Monitor und DMX-Ausgangs-Monitor: Zellenfarben nach Belegungsart, überschreibbar per Rechtsklick**
  (nachträglich freigegebene Erweiterung, erster Teil des 15.11.-Vorschlags „farbig hinterlegen"). Eine
  belegte Zelle bekommt automatisch eine Standardfarbe nach Kategorie: Eingang - Master (Orange), Live Kanal
  (Violett), Node (Gelb, auch für per "DMX Out" gepatchte Nodes); Ausgang - Fixture (Blau), DMX-Kanal-Pool
  (Grün). Wie der Tooltip nur bei einem Protokoll-/Universe-Wechsel neu berechnet, nicht jeden Frame. Neue
  Rechtsklick-Aktion "Farbe ändern…" auf einer belegten Zelle öffnet einen Farbwahl-Dialog und überschreibt
  die Farbe dieser einen Zelle; die Überschreibung ist rein optisch (kein Projekt- oder Einstellungswert)
  und geht beim nächsten Protokoll-/Universe-Wechsel wieder verloren. Dafür neue, kleine Datei
  `dmx_cell_colors.hpp/cpp` (Kategorie-Farb-Zuordnung, von beiden Panels genutzt) und ein neues
  `DmxInputListener::Kind` (Node/Master/LiveSelect/LiveFade, eigene Tests) als Grundlage für die
  Eingangs-Kategorien - die Ausgangs-Kategorien nutzt das schon bestehende `DmxOutputOccupant::Kind`.
- **DMX-Fernsteuerung für Live-Modus, Teil 1: Look-Auswahl per DMX-Kanal.** Einstellungen, Seite
  DMX-Eingang: ein Kanal wählt im laufenden Live-Betrieb den aktiven Look (wie an einem
  Szenen-Wahl-Kanal — er teilt sich in so viele gleich große Stufen auf, wie das Projekt Looks hat; 0 =
  kein Wechsel), ein zweiter, optionaler Kanal überschreibt die Überblendzeit (0..255 -> 0..10 s; ohne
  diesen Kanal gilt die im Look gespeicherte Zeit). Ausgelöst wird nur bei einem Wechsel des Werts, nicht
  auf jedem Frame erneut (sonst würde eine laufende Überblendung ständig neu beginnen); bleibt das Signal
  länger als 5 Sekunden weg, bleibt der zuletzt gezeigte Look stehen — genau wie beim bestehenden Master
  über DMX, dessen Muster diese Funktion übernimmt (neues `runtime::LiveDmxSource`,
  `Player::setLiveDmx`/`pollLiveDmx`). Zweiter Teil des Backlog-Punkts „DMX-Fernsteuerung für Live-Modus"
  (per DMX direkt zu einem Cue springen) folgt in einem eigenen Schritt.
- **DMX-Kanal-Pool: eigene Tabelle in der Ausgabe-Seite.** Zweiter und letzter Teil des Backlog-Punkts
  „DMX-Output-Nodes": Der interne DMX-Kanal-Pool (`dmxpatch`-Einträge, auf echte Controller/Universe/Kanäle
  abgebildet) ließ sich bisher nur per Hand in der Projektdatei pflegen. Jetzt gibt es dafür eine eigene
  Tabelle unter der Fixture-Patch-Tabelle (`dmx_patch_table.hpp/cpp`): Zeilen für Pool-Bereiche per „Patch
  +"/„Gewählten Patch −" anlegen und entfernen, Pool-Kanal, Anzahl, Controller, Universe und Kanal direkt
  bearbeiten (Protokoll folgt dem gewählten Controller, wie bei Fixtures). Neuer `Player::setDmxPatches`
  dafür; Validierung (Ziel muss existieren, kein DDP, Bereiche, keine Überschneidungen) kommt unverändert
  aus `OutputPipeline::create`.
- **DMX Out, DMX Color Out: Live-Wertanzeige im Node.** Beide Senken-Nodes (kein eigener Ausgang) zeigen
  jetzt im Node-Körper einen Anzeigestreifen mit einem Balken je gerade gesendetem DMX-Byte (Kanalnummern
  statt der sonst üblichen Frequenzachse) — analog zum Spektrum-Streifen der Audio-Nodes, nur ohne
  Ausgangsport als Anker (neuer `graph::LiveView::Channels`). Reine Anzeige, ohne Einfluss auf die
  gesendeten Werte.
- **Random Pixels, Digital Rain: `columns`/`rows` standardmäßig automatisch.** Letzter Schritt der
  „echte Leinwandgröße"-Umstellung: `columns`/`rows` (Random Pixels) bzw. `columns` (Digital Rain) stehen
  jetzt standardmäßig auf 0 und nehmen dann automatisch die echte Spalten-/Zeilenzahl der Leinwand
  (`@columns`/`@rows`, siehe Compiler-Kern-Eintrag); ein Wert größer 0 bleibt als manueller Override
  erhalten. Löst dieselbe Grundlücke wie der `aspect`-Umbau: ein Mismatch führte hier nicht zu Verzerrung,
  sondern zu einem zu groben oder zu feinen Raster (mehrere LEDs je Zufallsfeld bzw. je Regentropfen-Spalte,
  oder umgekehrt). **Mögliche Verhaltensänderung:** Ein Projekt, das `columns`/`rows` nie gesetzt hat, zeigt
  jetzt automatisch die echte Auflösung statt des alten festen Standards (Random Pixels: 32 x 16; Digital
  Rain: 16 Spalten) — bei Digital Rain außerdem wie gewünscht neu **1 Pixel pro Spalte** als automatisches
  Standardverhalten (statt grobkörniger 16 Spalten unabhängig von der echten Breite). Ein Projekt mit
  ausdrücklich gesetztem `columns`/`rows` ist unverändert.
- **Kaleidoscope, Tunnel, Vortex, Text, Pong, Labyrinth: `aspect` standardmäßig automatisch.** Der
  Parameter `aspect` (Seitenverhältnis Breite/Höhe der Leinwand) steht jetzt standardmäßig auf 0 und nimmt
  dann automatisch das echte Verhältnis der Leinwand (`@aspect`, siehe Compiler-Kern-Eintrag unten); ein
  Wert größer 0 bleibt als manueller Override erhalten (z. B. für eine bewusste Verzerrung). Löst den
  eigentlichen Auslöser dieses Umbaus: Labyrinth (und die anderen genannten Nodes) verzog sich bisher, wenn
  man `aspect` nach einer Auflösungsänderung zu pflegen vergaß. **Mögliche Verhaltensänderung:** Ein Projekt,
  das `aspect` nie gesetzt hat (alter Standardwert 1.0 bzw. bei Text 2.0), zeigt jetzt automatisch das echte
  Verhältnis statt der alten festen Zahl — bei den meisten Projekten eine stille Korrektur eines bisherigen
  Verzerrungsfehlers; ein Projekt mit ausdrücklich gesetztem `aspect` ist unverändert. Random Pixels und
  Digital Rain (Spalten-/Zeilenzahl statt Seitenverhältnis) folgen in einem eigenen Schritt, siehe oben.
- **Compiler-Kern: echte Leinwandgröße als `@aspect`/`@aspectZ`.** Erster Schritt zum Verschwinden der
  manuell gepflegten `aspect`-Parameter (Kaleidoscope, Tunnel, Vortex, Text, Pong, Labyrinth): Zwei neue,
  für Node-Autoren eingebaute Shader-Werte (analog zu `@time`/`@volume`) liefern das tatsächliche
  Breite/Höhe- bzw. Breite/Tiefe-Verhältnis der Leinwand — bei einer LED-Karte aus der umschließenden Box
  aller Fixtures in Weltkoordinaten, bei der Canvas-Textur/Vorschau exakt aus deren Pixelauflösung. Ohne
  bekannte Ausdehnung auf einer Achse bleibt das Verhältnis bei 1 (unverändertes Verhalten). Dieser Schritt
  führt die Werte nur im Compiler/Executor ein und ändert noch keinen bestehenden Node — keine Breaking
  Change. Die Umstellung der einzelnen `aspect`-Nodes (und von Random Pixels/Digital Rain auf eine echte
  Spalten-/Zeilenzahl) folgt in eigenen, kleineren Schritten.
- **Compiler-Kern: echte Spalten-/Zeilenzahl als `@columns`/`@rows`.** Zweiter Schritt derselben Umstellung
  (siehe `@aspect`/`@aspectZ` oben): zwei weitere eingebaute Shader-Werte liefern die tatsächliche Zahl der
  LEDs über Breite und Höhe — bei der Canvas-Textur/Vorschau exakt aus der Pixelauflösung, bei einer echten
  LED-Karte geschätzt aus der Box-Größe und dem feinsten LED-Abstand über alle Fixtures. Ohne bekannten
  Abstand (z. B. eine reine Punktwolke) oder Ausdehnung bleibt der Wert 0 (unbekannt) — anders als bei
  `@aspect`, wo die unbekannt-Konvention 1 ist, da 0 dort kein gültiges Seitenverhältnis wäre. Führt die
  Werte nur im Compiler/Executor ein und ändert noch keinen bestehenden Node — keine Breaking Change.
- **Labyrinth: Along-walls-Modus.** Neuer Parameter `mode`: „Random walk" (Standard, bitgenau wie bisher)
  sowie „Along walls" — die Läufer laufen dabei nicht mehr zufällig mit Epochen-Neustart durchs Raster,
  sondern gleichmäßig auf einem festen, geschlossenen Rundweg am Rand entlang (die Form ändert sich nie,
  nur die Position) — darum „statisch". `turn`/`straight`/`space` wirken in diesem Modus nicht; bleibt
  auch bei `space` = Volume 2D (feste mittlere Ebene). Keine Breaking Change — neuer Parameter mit
  Standardwert 0 (Random walk), bisheriges Verhalten unverändert.
- **Fix: automatische Node-Anordnung berücksichtigt jetzt die echte Kartenhöhe.** Beim ersten Öffnen eines
  Projekts ohne gespeicherte Node-Positionen (zum Beispiel von Hand geschriebene `.whfx`-Dateien) ordnet der
  Editor die Nodes automatisch in Spalten an. Der Abstand innerhalb einer Spalte war bisher fest (150px) und
  hat die tatsächliche Höhe der Node-Karte ignoriert — bei Nodes mit vielen Parametern (jeder bekommt
  automatisch einen Eingangsport) konnte die Karte den nächsten Node in derselben Spalte überlappen; durch
  Plasmas neue Farbparameter (siehe unten) sichtbar geworden, betrifft aber grundsätzlich jeden Node-Typ.
  Der Abstand wird jetzt aus der geschätzten Kartenhöhe (Portzahl) plus einer kleinen festen Lücke berechnet.
- **Expanding Shapes: Spiral, Squircle, Hollow core.** Zwei neue Formen: „Spiral" (Ringe mit stetigem
  Winkel-Versatz von bis zu einem `spacing` pro Umdrehung — der Sprung bei ±180° ist dadurch unsichtbar,
  ergibt eine echte durchgehende Spirale statt Kreise) und „Squircle" (Lp-Norm-Morph zwischen Kreis und
  Quadrat, neuer Parameter `squareness` 0..1, der Regler erscheint im Parameterfenster nur bei dieser
  Form). Neue Füllung „Hollow core": wie Solid, aber mit einem hohlen Kern — `color` außen, zweite Farbe
  `colorB` im Kern, neuer Parameter `core` (0..1) bestimmt die Kerngröße (0 = ganz voll wie Solid, 1 = nur
  noch ein dünner Rand wie Ring); `colorB`/`core` erscheinen im Parameterfenster nur bei dieser Füllung.
  Keine Breaking Change — neue Form-/Füllungs-Einträge und Parameter mit Standardwerten, die das bisherige
  Aussehen aller anderen Formen/Füllungen exakt erhalten.
- **Starfield: Warp-Effekt.** Neuer Parameter `motion`: „Twinkle" (Standard, bitgenau wie bisher) sowie
  „Warp (streaks from center)" — die Sterne laufen dabei radial von der Bildmitte nach außen und werden
  zu Streifen, wie beim Sprung auf Warp-/Hyperraum-Geschwindigkeit. `cells` teilt dafür den Kreis in
  gleich viele Winkel-Spuren (statt Zeilen/Spalten), neue Parameter `warpSpeed` (Tempo) und `trail`
  (Streifenlänge relativ zum Abstand von der Mitte). Rein 2D (ignoriert `space`/`drift`/`twinkle`/`size`).
  Keine Breaking Change — neue Parameter mit Standardwerten, die das bisherige Aussehen exakt erhalten.
- **Plasma: Farben erweitert.** Neuer Parameter `palette`: „Classic" (Standard, bitgenau wie bisher) sowie
  drei fertige Verläufe („Fire", „Ocean", „Neon") und „Custom" für vier eigene Farbeingänge
  (`color1`–`color4`), durch die das Plasma dann zyklisch blendet statt durch den klassischen
  Fixverlauf. Keine bestehenden Projektdateien betroffen (neue Parameter mit Standardwerten, die das
  bisherige Aussehen exakt erhalten).
- **Color Ramp: UX-Überarbeitung.** `color3`/`color4` blendet das Parameterfenster aus, solange `count`
  kleiner ist (wie bei den Sequencer-Step-Reglern). Standard-`speed` jetzt 0 statt 0,2, damit der Node
  beim Einfügen erst mal stillsteht. Der Haken „Loop back to first color" ist jetzt die Auswahl **`mode`**
  (Pendulum/Loop) — macht das bisher implizite Pendel-Verhalten bei „aus" explizit. Neuer Trigger-Eingang
  **`advance`**: schaltet per Taster einen Schritt weiter, unabhängig von `position`/`speed`, immer hart
  (kein Überblenden); spielt dabei genauso mit `mode` zusammen (Loop/Pendulum am Ende). **Achtung
  Projektdateien:** Der Parameter `loop` (Boolean) heißt jetzt `mode` (Ganzzahl, 0 Pendulum/1 Loop) —
  bestehende `.whfx`-Dateien mit `set loop ...` auf `wh.value.colorramp` lassen sich nicht mehr laden,
  vor dem nächsten Öffnen anpassen (`loop false` → `mode 0`, `loop true` oder kein `loop` → `mode 1`).
- **Sequencer: ungenutzte Step-Regler ausblenden.** Im Parameterfenster zeigt der Sequencer-Node „Step 2"
  bis „Step 8" jetzt nur noch, solange `steps` mindestens so groß ist — Schritte über der eingestellten
  Schrittzahl werden ohnehin nie angespielt. Technisch ein neues, allgemeines Feld
  `ParameterDescriptor::visibleWhenAtLeastKey`/`visibleWhenAtLeast` (nur Oberfläche, der Kernel ignoriert
  es), das später auch bei Color Ramp (`color3`/`color4` je nach `count`) wiederverwendet werden kann.
- **Node „Color" umbenannt zu „Color (HSV)".** Reine Anzeigeänderung bei `wh.value.color` (Node-ID und
  Verhalten unverändert, bestehende Projekte sind nicht betroffen). Grund: Der Node macht eine HSV-Verstellung
  (Farbton/Sättigung/Helligkeit) auf einer Grundfarbe, nicht nur eine reine Farbwahl — der alte Name war
  leicht mit Color Ramp zu verwechseln. „Color Adjust" war bereits durch den gleichnamigen Field-Node
  (`wh.modifier.coloradjust`, Effects) belegt, darum der abweichende Name gegenüber dem ursprünglichen Plan.

## 0.91.0

- **DMX-Ausgabe: interner Kanal-Pool statt Controller im Node.** `wh.output.dmx` und `wh.output.dmxcolor`
  kennen jetzt keinen Controller und kein Universe mehr (Parameter `destination`/`universe` entfallen);
  `channel` ist nur noch der erste Kanal in einem internen, projektweiten Kanal-Pool (1..512). Welcher
  Pool-Bereich wirklich wohin geht, legt die neue Projektdatei-Zeile `dmxpatch <Pool-Kanal> <Anzahl>
  <Protokoll> destination <Nummer> universe <Universe> channel <Kanal>` fest (top-level, wie `destination`) —
  frei aufteilbar auf mehrere Controller/Universen, genau wie beim Fixture-Patch. Pool-Kanäle ohne `dmxpatch`
  werden einfach nicht gesendet; zwei `dmxpatch`-Einträge dürfen sich im Pool-Bereich nicht überschneiden
  (Fehler beim Erstellen der Ausgabe statt wie bisher eine Prüfung pro Frame). **Bricht bestehende
  Projektdateien**, die `destination`/`universe` auf `wh.output.dmx`/`wh.output.dmxcolor` setzen — diese
  Zeilen entfernen und stattdessen eine `dmxpatch`-Zeile ergänzen (siehe `examples/dmx/fader.whfx`). Eine
  Einstellungen-Seite zum Patchen per Oberfläche (statt nur per Textdatei) ist der nächste Schritt.

## 0.90.0

- **Sine Lines: Phasenversatz in Grad, eigene Farbe pro Linie.** `spread` ist jetzt in Grad angegeben (vorher Perioden/Umdrehungen; Standard 54° statt 0,15, entspricht derselben Phasenverschiebung wie bisher) — wie bei der Rotation bei Expanding Shapes. Statt `colorA`/`colorB` (nur Überblendung erster/letzter Linie) haben jetzt alle acht möglichen Linien eine eigene, fest einstellbare Farbe (`color1`…`color8`); bei `count` kleiner als 8 werden einfach die ersten `count` Farben benutzt. **Achtung Projektdateien:** Bestehende `.whfx`-Dateien, die `spread`, `colorA` oder `colorB` auf `wh.generator.sinelines` setzen, lassen sich nicht mehr laden (Parameter umbenannt/entfernt) — vor dem nächsten Öffnen in diesen Projekten anpassen (`spread` in Grad, `colorA`/`colorB` durch `color1…color8` ersetzen).

## 0.89.0

- **Color Ramp: harte Schritte.** Neuer Schalter `hard` (Studio: „Hard steps"): Statt zwischen den Farben zu überblenden, springt der Node wie ein Sequencer-Schritt direkt auf die jeweils aktuelle Farbe. Gilt für Loop- und Pendel-Betrieb gleichermaßen; Standard ist aus (bestehende Projekte bleiben unverändert).

## 0.88.0

- **DMX-Ausgabe aus dem Graph.** Zwei neue Nodes (Kategorie „Output“) schreiben Werte des Node-Graphs direkt als DMX-Kanäle, unabhängig von LEDs: **DMX Out** (acht Eingänge `ch1`…`ch8`, 0..1 auf `low`…`high` skaliert, auf Wunsch 16 Bit je Kanal) und **DMX Color Out** (eine Farbe als RGB oder RGBW, davor auf Wunsch ein Dimmer-Kanal). `destination` ist die Controller-Nummer wie im Patch, Universe und erster Kanal sind frei wählbar. Beide Nodes haben keinen Ausgang und werden darum jeden Frame ausgewertet. Die Werte gehen je Frame mit in den Ausgabe-Thread; liegt ihr Kanal im Bereich eines gepatchten Fixtures, wird der Eintrag verworfen und als Sendefehler gezählt (die LED-Daten bleiben unberührt); sonst bekommt das Universe ein eigenes Paket mit laufender Sequenznummer, solange jemand darauf schreibt. Beispiel `dmx/fader.whfx` (Nebel-Dimmer und RGB-Wash ohne eigenes Fixture), Tests für Kernel und Ausgabe-Pipeline, Doku in `docs/value-graph.md` und `docs/output.md`.

## 0.87.0

- **Pixel überspringen (Signalverstärker).** Im Patch lassen sich Pixel am Kabel auslassen, die nicht leuchten: vor der ersten LED (`Vorweg überspringen`) und nach je N LEDs (`Überspringen nach je` / `Übersprungene Pixel`, bei einer Matrix zum Beispiel die Spaltenzahl). Sie bekommen Schwarz, belegen aber ihre Kanäle; Adressraum, LED-Adresse beim Klick und die Prüfung auf Überlappung rechnen das mit. Projektdatei: `skip-first`, `skip-every`, `skip-count` (nur geschrieben, wenn gesetzt). Tests für Plan, Adressen, Adressraum und Projektdatei.
- **Neue Show: die Matrix steht jetzt unter Fixtures → „In dieser Show“** (als Bauform „Matrix 16x8“ angelegt), statt als lose Form nur im Layout.
- **Fixture aus der Bibliothek übernehmen:** Danach zeigte die Seite kein Formular, wenn die Show-Liste vorher leer war (die gespeicherte Zeile blieb gewählt). Jetzt ist die geholte Bauform gewählt und ihre Parameter sind zu sehen; Rauchtest ergänzt.
- **Layout: Bauformen der Show direkt im Reiter.** Oben steht die Liste „Bauformen in dieser Show“; Doppelklick oder „Auf die Bühne“ legt ein Exemplar an (ersetzt den Menüknopf „Aus Bauform“).
- **Test: eigene Auswahl im Testfenster.** „Auswahl hervorheben“ und „Nur auf gewählten Fixtures“ beziehen sich jetzt auf die Fixture-Liste im Testfenster und auf Klicks auf LEDs in der Test-Ansicht (Strg+Klick für mehrere), nicht mehr auf die Layout-Liste.

## 0.86.0

- **Expanding Shapes: mehr Formen, Füllung, One shot.** Neue Formen Triangle, Hexagon, Polygon und Star (Eckenzahl `points`), Cross, Bars horizontal/vertical, dazu `rotation`. Neue Füllungen: *Solid* (innen voll; fortlaufend Streifen mit Tastgrad `thickness`), *Gradient inward* und *Gradient outward* (an der Kante hell, ausklingend), mit `softness` für die Kanten und `invert`. Neuer Lauf *One shot*: eine einzelne Form, deren Größe der Eingang `progress` (0..1) bestimmt, bei 0 und 1 ist nichts zu sehen; `reach` ist die Größe bei 1, `inward` lässt sie von außen zusammenfallen. Den Trigger macht der Shot-Node zum Fortschritt (ein Kabel `progress` → `progress`), weil Field-Nodes keine Flanke merken können. Alte Projekte sehen unverändert aus. Beispiel `effekte/formen.whfx`, Gerätetests, Doku.

## 0.85.0

- **Neuer Node „Labyrinth“ (`wh.generator.maze`, Generators).** Leuchtende Läufer ziehen rechtwinklige Bahnen über ein Raster, mit hellem Kopf (Leuchthof) und einem Schweif, der von Farbe A nach Farbe B verblasst. Einstellbar: Zellen über die Breite und Seitenverhältnis (bei `cells` = LED-Breite läuft jede Bahn über ganze LED-Reihen), Läufer (bis 8), Tempo in Zellen pro Sekunde, Schweiflänge, Dicke und Leuchthof in Zellen, Kopfhelligkeit, Abbiegewahrscheinlichkeit und Mindestlänge einer Geraden, Abklingkurve, Palette (entlang des Schweifs, je Läufer, Regenbogen), Hintergrundraster, Seed, Space (im Würfel räumlich). Zustandslos wie Particles: gleiches Bild bei jedem Abspielen. Beispiel `effekte/labyrinth.whfx`, Gerätetests, Doku in `docs/field-nodes.md`.

## 0.84.1

- **Absturz bei „Speichern unter …“ unter Windows entschärft.** Der Absturz erreichte den Absturz-Handler nicht und hinterließ darum keinen Bericht (vermutlich der Windows-Dialog samt Erweiterungen von Fremdprogrammen). „Speichern unter“ nutzt jetzt den Qt-eigenen Dialog. Sollte es weiter krachen, bitte kurz melden, was im Dialog geschah (Ordner, Cloud-Laufwerk).
- **Unsauberes Ende wird beim nächsten Start gemeldet,** auch ohne Absturzbericht: eine Sitzungsmarke (`crash\session.txt`) bleibt nur liegen, wenn das Studio nicht ordentlich beendet wurde. Dann erscheint „Unerwartetes Ende beim letzten Mal“. Prüfung: `whitehole_studio --session-test` (Linux- und Windows-CI).
- **Projektdateien in Ordnern mit Umlauten** (zum Beispiel ein Benutzername mit „ü“) ließen sich unter Windows nicht öffnen oder speichern, weil der UTF-8-Pfad als ANSI-Pfad gedeutet wurde. Jetzt gehen Lesen und Schreiben über UTF-8-Pfade; Test mit Umlaut-Ordner.

## 0.84.0

- **Beim Kabelziehen werden unpassende Ports abgedunkelt.** Sobald man ein Kabel von einem Port aufzieht, sind alle Ports gedimmt, die es nicht annehmen würden (falsche Seite, falscher Typ, derselbe Node). Ports, die nur nach einer Umwandlung passen (Boolean an ein Zahlenfeld, Trigger an einen Schalter, Integer an Scalar), sind etwas dezenter als exakt passende, damit man sie überhaupt entdeckt. Der Port unter der Maus bekommt einen weißen Ring, wenn er das Kabel annimmt. Die Palette hebt wie bisher passende Node-Typen hervor. Die Entscheidung kommt aus `graph::isConnectable`, derselben Regel wie beim Loslassen. Reine Anzeige.

## 0.83.0

- **Beispiel `effekte/schuss.whfx` für den Shot-Node:** Eine Scan-Linie läuft bei jedem Schlag einmal über die Matrix, ein Kreis dehnt sich bei jedem vierten Schlag aus (Sequencer `Trigger 1` als Signal). Beide sind nur sichtbar, solange ihr Shot läuft: `active` steuert den `amount` des Blend-Nodes (beim Kreis `active` mal `reverse`), vor dem ersten Trigger und nach dem Ende ist nichts zu sehen. Als Signal dient eine Clock; mit Musik tauscht man sie gegen den Audio Trigger (Kick).
- Beispiel `effekte/schlag-kreis.whfx` angepasst: Vor dem ersten Trigger war ein kleiner Kreis zu sehen, jetzt blendet `active` ihn aus.

## 0.82.1

- **Absturz behoben: Node aus der Palette in den leeren Editor ziehen.** Direkt nach dem Start ist noch kein Projekt geöffnet. Ließ man dort einen Node aus der Palette los, griff der Editor auf das nicht vorhandene Projekt zu (Zugriffsverletzung, gemeldet unter Windows). Jetzt passiert nichts außer dem Hinweis „Zuerst ein Projekt anlegen (Strg+N) oder öffnen (Strg+O).“; dasselbe gilt für Einträge aus der Bibliothek. Mit Strg+N oder einem geöffneten Projekt ging es schon vorher. Der CI-Test `--ctrl-n` prüft den Fall jetzt vor dem Anlegen des Projekts.

## 0.82.0

- **Compare: Between und Equal.** Die Auswahl „On when value is“ kennt zusätzlich *Between* (an zwischen `threshold` und der neuen oberen Grenze `upper`) und *Equal* (an bei `threshold` ± `tolerance`, zum Beispiel für die Schrittnummer eines Sequencers). Die Hysterese gilt an beiden Kanten (zum Einschalten enger, zum Ausschalten weiter). *Above* und *Below* verhalten sich wie bisher, alte Projekte laufen unverändert.

## 0.81.0

- **Audio Trigger mit eigenem Frequenzbereich.** Der Node „Kick / Snare / Hat“ heißt jetzt **Audio Trigger** (Typ `wh.value.onset`, alte Projekte laufen unverändert). Neu in der Auswahl *Instrument*: **Eigener Bereich** mit `From (Hz)` und `To (Hz)`. Der Node führt dafür einen eigenen Einsatz-Erkenner (gleiches Verfahren wie Kick/Snare/Hat: Anstieg im Vergleich zur letzten Sekunde, Mindestabstand 0,1 s); der Bereich im Anzeigestreifen folgt automatisch. Verdrehte Grenzen werden sortiert.

## 0.80.0

- **Shot-Node (Value): ein Durchlauf pro Trigger, im Tempo der Musik.** Jeder Trigger startet einen Durchlauf von 0 nach 1 (`progress`, dazu `reverse` von 1 nach 0). Die Dauer ist `beats` Schläge; die Schlaglänge kommt aus `bpm` oder wird aus dem Abstand der letzten Trigger gemessen und geglättet. `repeats` spielt bis zu 16 Durchläufe hintereinander (auf Wunsch jeder zweite rückwärts), `curve` formt den Verlauf (linear, langsam am Ende für sich ausdehnende Formen, langsam am Anfang, weich). Weitere Ausgänge: `active`, `done`, `run`, `count` und `flip` (wechselt bei jedem Trigger, für abwechselnde Seiten). Der Node animiert nichts selbst: `progress` wird mit Map auf Radius, Position, Helligkeit oder jeden anderen Regler gelegt, deshalb gilt er für Balken, Formen und Blitze gleichermaßen.
- Beispiel `effekte/schlag-kreis.whfx`: ein Kreis dehnt sich bei jedem Schlag aus und verblasst.

## 0.79.0

- **Sequencer: Ausgänge je Schritt.** Neu sind `Trigger 1` bis `Trigger 8` (feuern im Moment, in dem der Schritt betreten wird) und `Active 1` bis `Active 8` (an, solange der Schritt gilt). Damit braucht man für „Schritt N“ keinen Compare-Node mehr. Reset und Start lösen keinen Trigger aus. Die Schlüssel heißen `trigN` und `onN`, weil `stepN` die Werte-Regler sind. Alte Projekte laufen unverändert. Ob acht plus acht Ausgänge im Node praktisch sind, wird sich zeigen; ausblenden je nach Schrittzahl ist als eigener Schritt vorgemerkt.

## 0.78.1

- **Automatisch OpenGL auf Kepler-Karten (#13).** Auf NVIDIA GeForce GTX 600/700 (ohne 745 und 750) blieb der Text-Node unter Vulkan unsichtbar. WhiteHoleFX erkennt diese Karten am Namen und nimmt OpenGL; schlägt das fehl, bleibt es bei Vulkan. `WHITEHOLEFX_GPU_BACKEND` hat weiter Vorrang. Andere Karten sind nicht betroffen. Gesehen wurde das Problem bisher nur auf einer GTX 760; weitere betroffene Karten bitte als Issue melden.

## 0.78.0

- **Anzeigestreifen in den Audio-Nodes.** Audio Spectrum, Audio Band, Kick/Snare/Hat und Audio Waveform zeigen ihre 32 Balken (beziehungsweise die Welle) jetzt in einem eigenen Streifen unten im Node statt hinter der Schrift; der Node wird dafür etwas höher. Eine Frequenzachse (100 Hz, 1 kHz, 10 kHz) hilft beim Zuordnen.
- **Aktiver Bereich farbig:** Bei Audio Band und Kick/Snare/Hat ist der ausgewertete Bereich hinterlegt und seine Balken leuchten, der Rest ist gedämpft – auch bei Stille. Der Bereich kommt aus dem Node selbst (`from`/`to`, die Kick-/Snare-/Hat-Bereiche des Analysators), nicht aus einer zweiten Rechnung in der Oberfläche.
- Technik: neuer Datenkanal `MonitorView` (Core → ValueStore → Live-Signale), `NodeDescriptor::liveView`, Konstanten der Instrumentenbereiche im Analysator; Tests `[monitor]` und Selbsttest `--exercise` des Streifens.

## 0.77.0

- **Pong.** Zwei neue Nodes: **Pong** (Kategorie „Game“, Rechen-Node) hält das Spiel und gibt Ball, Schläger, Punkte und Ereignisse (`hitPaddle`, `hitWall`, `point`) als Werte aus; **Pong Display** (Generators) zeichnet sie. Die Trennung ist nötig, weil Bild-Nodes zustandslos sind, und lässt die Werte auch anderswo nutzen (ein Treffer lässt das Bild blitzen).
- **Spielarten:** *Computer* spielt (mit `skill` 0..1 als Chance, den Ball zu erreichen, und einstellbarer Schlägergeschwindigkeit), oder ein Schläger folgt einem Eingang (Regler, DMX, später die Fernbedienung). **Taktmodus:** Eine Überquerung dauert genau `beats` Schläge bei `bpm`, der Aufschlag wartet auf den Schlag am Eingang `beat` (zum Beispiel Clock-Tick oder Kick). Tempo-Zuwachs je Treffer, Abgangswinkel, Aufschlagverzögerung, Siegerpause mit Neustart, `seed` für wiederholbare Spiele.
- **Punktanzeige als einzelne LEDs:** je Spieler eine Reihe von `maxScore` Punkten, erreichte hell, offene schwach; Lage, Richtung (Winkel), Größe und Abstand frei einstellbar; beim Sieg blinken die Punkte des Gewinners.
- **Zeichnung:** weiche Ränder (`soft`, auf kleinen Matrizen etwa eine LED, dann gleitet der Ball zwischen den Pixeln), `aspect` hält Ball und Punkte rund; der Rest ist durchsichtig und lässt sich über anderes legen.
- **Beispiele** unter *Datei → Beispiele → Spiele*: `pong.whfx` und `pong-takt.whfx` (128 BPM, Treffer erhellen das Bild). Die Spielregeln stecken in `pong_sim` ohne Node und GPU und sind mit Tests abgedeckt (Ball bleibt im Feld, Ballwechsel, Punkte, Spielende, Takt auf 3 % genau); der Shader hat Tests auf dem GPU-Gerät.

## 0.76.0

- **Pegel im Editor: Balken in den Nodes und leuchtende Kabel.** Solange die Wiedergabe läuft, zeigt jeder Ausgang eines Rechen-Nodes (LFO, Audio-Pegel, Beat, Mathe, Map, Smooth …), was gerade anliegt: **Zahlen, Schalter und Trigger** als schmaler Balken unter dem Namen des Ausgangs, **Spektrum und Wellenform** als 32 kleine Balken hinter dem Namen, **Farben** als Farbstreifen. Das **Kabel** vom Ausgang wird heller, dicker und bekommt einen Schein, je höher der Pegel ist; ohne Signal ist es gedämpft. Zahlen zwischen 0 und 1 zeigen direkt ihren Wert, größere oder negative Werte weiten den Bereich auf, der danach langsam zurückfällt. Spitzen bleiben kurz stehen, damit ein einzelner Trigger zu sehen ist. Zugeklappte Gruppen zeigen die Pegel an ihren herausgeführten Ausgängen. Bild-Nodes (GPU) bleiben unverändert, ebenso Nodes, die niemand verbraucht (sie werden nicht gerechnet). Ein-/ausschalten unter **Ansicht → Pegel im Editor** (wird gemerkt). Technik: `Player::liveSignals()` liest den ValueStore des letzten Frames (`runtime/live_signals.hpp`, mit Tests), der Editor holt ihn nach jedem Frame; Rauchtest `exerciseLive` in der CI.

## 0.75.0

- **Gruppen-Regler im Parameterfenster.** Wählt man die Kachel einer zugeklappten Gruppe, zeigt das Parameterfenster einen Eintrag mit dem Namen der Gruppe und genau den Reglern, die im Dialog „Gruppieren“ (oder „Gruppe bearbeiten …“) angehakt wurden, mit der dort vergebenen Beschriftung. Die Regler wirken auf die Parameter der Nodes in der Gruppe (Schieber, Farbe, Ja/Nein wie sonst, auch Zurücksetzen); Anheften und Suchen funktionieren. Aufgeklappt erscheinen die Nodes einzeln wie bisher. Zum Hineinschauen: Doppelklick auf die Kachel klappt auf. Die Rechnung steht in `runtime/group_infos.hpp` (`applyGroups`, Schlüssel `@<NodeId>/<Parameter>`), mit Test; Rauchtest „Gruppen-Regler“.
## 0.74.0

- **Bibliothek: Gruppen und Presets in der Palette.** Die Palette links zeigt über den Node-Kategorien die Rubriken **Gruppen** und **Presets** (Suche und Ziehen wie bei Nodes). Doppelklick oder auf die Fläche ziehen fügt ein; Rechtsklick fügt ein oder löscht. Eine Gruppe wird eingefügt als zugeklappte Kachel (Name wird bei Bedarf „Name 2“).
- **Gruppen speichern:** Im Dialog „Gruppieren“ gibt es das Häkchen „In der Bibliothek speichern“ (voreingestellt an); später über Rechtsklick → „Gruppe in Bibliothek speichern“. Eine Gruppe ist eine Datei im Preset-Format (`groups` im Datenordner), samt `nodegroup`-Block; sie lässt sich im Texteditor lesen.
- **Port einer Gruppe nach außen führen oder ausblenden:** Rechtsklick auf einen Ein- oder Ausgang eines Mitglieds (aufgeklappt) oder auf der Kachel. Ein Anschluss mit Kabel nach außen bleibt sichtbar.
- **Zwischenablage, Duplizieren und Presets nehmen vollständige Gruppen mit** (`ClipboardGroup`); eine Gruppe, von der nur ein Teil ausgewählt ist, bleibt zurück. Tests in `player_groups_test.cpp`, Rauchtest für Bibliothek und Port-Menü.
## 0.73.0

- **Gruppen von Nodes, Schritt 2 von 4: Kachel im Node-Editor.** Mehrere Nodes auswählen, **Strg+G** oder Rechtsklick → „Gruppieren …“: Der Dialog fragt Name, Farbe und die Schnittstelle (Haken bei den Ein-/Ausgängen und Parametern, die auf der Kachel erscheinen sollen, mit änderbarer Beschriftung). Die Gruppe erscheint zugeklappt als **Kachel** mit doppeltem Rand; ihre Ports stehen für die echten Ports der Mitglieder, Kabel nach außen laufen an der Kachel (ein Anschluss mit Kabel nach außen erscheint immer, damit kein Kabel unsichtbar wird). Doppelklick auf die Kachel oder Rechtsklick → „Gruppe aufklappen“ zeigt die Nodes einzeln in einem Rahmen mit dem Namen (an der Stelle der Kachel); „Gruppe zuklappen“, „Gruppe bearbeiten …“ und „Gruppe auflösen“ im Rechtsklick-Menü. Kachel ziehen verschiebt die Gruppe, Entf auf der Kachel löscht die Gruppe samt Nodes (Rückgängig holt sie zurück), Kopieren/Duplizieren nimmt die Nodes der Gruppe mit. Alles Rückgängig-fähig (`Player::addNodeGroup/replaceNodeGroup/removeNodeGroup/setNodeGroupCollapsed/moveNodeGroup`, mit Tests). Rauchtest `exerciseGroups` in der CI. Die Regler der Gruppe im Parameterdock und das Speichern in der Bibliothek folgen.
## 0.72.0

- **Gruppen von Nodes, Schritt 1 von 4: Datenmodell und Datei.** Eine Gruppe (`NodeGroup`) fasst Nodes zu einer Kachel mit selbst gewählter Schnittstelle zusammen: ausgewählte Ein-/Ausgänge und Parameter, mit Beschriftung. Sie ist nur ein Behälter über normalen Nodes; Kabel, Compiler, Rückgängig und Kopien des Graphen bleiben unverändert. `Graph::addGroup/replaceGroup/removeGroup/setGroupCollapsed/setGroupPosition/findGroup/groupOf`, alle mit Prüfungen (Name einmalig, ein Node nur in einer Gruppe, Ports und Parameter existieren). Ein gelöschter Node verlässt seine Gruppe, eine leere Gruppe verschwindet. In der Projektdatei als Block `nodegroup "Name" … end` (Hauptgraph und `look`), siehe `docs/project-format.md`. Noch ohne Oberfläche: Kachel, Pop-up und Bibliothek folgen in den nächsten Versionen.

## 0.71.0

- **Ausgabe: Spalte „Adressraum“ in der Patch-Tabelle.** Zeigt je Fixture, welche Kanäle es belegt (`U1: 1–297`, bei Überlauf `U1: 1 – U3: 180`, bei DDP die Bytes). Die Rechnung steht in `output/patch_space.hpp` und folgt den Regeln des Ausgabeplans.
- **Ausgabe: mehrere Fixtures in einem Universe.** Das ging im Plan schon, scheiterte aber in der Tabelle: Jede Änderung wird sofort geprüft, und „Universe 1“ mit Kanal 1 liegt auf der Matrix. Jetzt rückt ein Fixture beim Wechsel auf ein Universe oder Controller, in dem sein Kanal belegt ist, automatisch hinter das letzte belegte Fixture (`Player::fitPatch`). Der Vorschlag für neue Fixtures bleibt das nächste freie Universe.

## 0.70.1

- **Node-Editor: Nodes verschwinden nach dem Ablegen aus der Palette (Windows).** Der Sichtbereich bleibt jetzt bei *jedem* Neuaufbau des Editors an seiner Stelle (bisher nur beim Laden; der Fix aus 0.64.0 griff nur dort). Nach dem Ablegen prüft der Editor, ob noch ein Node im Bild ist, und passt sonst alles ein (`ensureNodesVisible`); der Fensterumbau danach wird erneut geprüft. Die Ansicht folgt der Fenstergröße nicht mehr von selbst, sobald man etwas abgelegt hat, und ein Einpassen auf eine fast leere Fläche wird übersprungen (ergab Maßstab null). Die Ablegestelle bleibt innerhalb des Editors. Der Rauchtest prüft die leere Ansicht (Maßstab null, weggescrollt). Die eigentliche Ursache unter Windows ließ sich ohne Windows nicht nachstellen: bitte mit dem Windows-Paket testen.

## 0.70.0

- **Programmsymbol für Windows und Startbildschirm.** Die `.exe` trägt jetzt das Symbol (wie das Linux-Paket), das Studio setzt es zusätzlich als Fenstersymbol. Beim Start zeigt ein Startbildschirm Logo, Version und den aktuellen Schritt; abschaltbar mit `--no-splash` oder `WHITEHOLEFX_NO_SPLASH=1`. Das Symbol erzeugt `scripts/make_icons.py` aus der SVG-Vorlage. Der Rauchtest prüft das Startbild und die eingebetteten Symbole.

## 0.69.0

- **Neuer Node Strobe Gate (#121).** Wie Strobe, aber nur solange `Gate` den Schwellwert `Threshold` erreicht, zum Beispiel der Puls einer Hi-Hat-Erkennung, ein Fader oder eine DMX-Taste; darunter geht das Bild unverändert durch. Rezept in `docs/audio.md`. Test auf der GPU (Software-Adapter) und im Katalogtest. „Beat Counter“ entfällt: Phrasen zählt der Sequencer (Rezept „Phrasen zählen“).

## 0.68.0

- **Layout: Einrasten an anderen Fixtures (#117).** Beim Ziehen rasten Kanten und Mitten der gezogenen Fixtures an Kanten und Mitten der übrigen ein (6 Bildpunkte Reichweite, hat Vorrang vor dem Raster), violette Hilfslinien zeigen woran. Neuer Schalter „An Fixtures“ neben „Einrasten“ (Alt: ohne). Rechnung getestet: `preview/fixture_snap.hpp`; der Rauchtest zieht ein Fixture neben einen Nachbarn.

## 0.67.0

- **Parameterfenster übersichtlicher (#118).** Oben im Dock „Parameter“: Ansicht **Gewählter Node** (Standard, zeigt nur den gewählten Node) oder **Alle Nodes** (alle Gruppen, aufgeklappt nur der gewählte), dazu ein **Suchfeld** nach Node- und Parameternamen. **Anheften** hält einen Node im Fenster, auch wenn man im Editor weiterklickt; der Pfeil in jeder Gruppe klappt auf und zu. Die Scrollleisten sind schon seit 0.53.0 abgesetzt. Der Rauchtest prüft Ansichten, Anheften und Suche.

## 0.66.0

- **Drehringe am Achsen-Griff.** In der 3D-Bühnenansicht liegen um das gewählte Fixture drei Ringe (x rot, y grün, z blau). Ziehen an einem Ring dreht alle gewählten Fixtures um die feste Weltachse, jedes um die eigene Mitte, in 5°-Schritten (Alt: frei). Von der Kante gesehene Ringe sind nur angedeutet. Der Griff sitzt jetzt im Drehpunkt (Mitte des Fixtures) statt am Ursprung. Rechnung getestet: `preview/gizmo.hpp` (Ringe, Treffer, Winkel), `mapping::rotationAfterWorldTurn` (neue Winkel x/y/z nach einer Weltdrehung), `Player::rotateFixtures` (ein Undo-Schritt).

## 0.65.0

- **Update-Benachrichtigung.** Hilfe → **Auf Updates prüfen …** fragt bei GitHub nach dem neuesten Release und bietet die Seite zum Öffnen an. Beim ersten Start fragt das Programm einmal, ob es das beim Start selbst tun darf („Hilfe → Beim Start nach Updates suchen“ ändert die Wahl); ohne Zustimmung geht nie eine Anfrage hinaus. Gesendet werden nur Programmname und Version. Es wird nichts heruntergeladen oder installiert. Die Prüfung läuft im Hintergrund (Zeitgrenze 10 s); Links außerhalb von github.com, Entwürfe und Vorabversionen werden verworfen. Kern und Tests: `core/update_check.hpp`. Siehe docs/studio.md.
- **CI schneller (gleiche Jobs, gleiche Tests).** ccache auf den Linux-Jobs, Cache für wgpu-native und Qt (Windows), `/MP` für MSVC, `ctest --parallel 4` in den Jobs gcc und clang. Gemeinsame Schritte stehen in `.github/actions/ccache` und `.github/actions/wgpu-native`.

## 0.64.0

- **Echte Säule.** Neben der Spirale (bisher „Säule“, jetzt „Spirale (Säule)“) gibt es die Bauform **Säule (Ringe)**: Ringe mit je n LEDs übereinander, das Kabel läuft Ring für Ring von unten nach oben, auf Wunsch jeder zweite Ring rückwärts (Serpentine). Dateisyntax `cylinder <leds-je-ring> <ringe> [radius] [height] [start] [ccw] [straight]`; neu in `wh_mapping`: `CylinderShape`.
- **Fixtures: zwei Listen.** Im Fenster Fixtures stehen oben die **Fixtures dieser Show** und darunter die **Gespeicherten Fixtures** (die Benutzerbibliothek). Die zweite Liste ist auch ohne geladenes Projekt da. **In Bibliothek speichern**, **In Show übernehmen** (Doppelklick), **Alle übernehmen** und **Aus Bibliothek löschen** verbinden sie bewusst; nichts wird mehr heimlich gespiegelt oder in neue Projekte kopiert. Neue Projekte beginnen ohne Bauformen.
- **Cuelist: Notizen.** Jeder Cue hat ein Notizfeld (Dialog „Cue bearbeiten“, Spalte „Notiz“ in der Liste, Dateiangabe `note`).
- **Menü:** Die doppelte Leiste „Datei“ (Neu, Öffnen, Speichern neben Start/Ausgabe senden) ist weg; die Einträge gibt es nur im Menü Datei. Im Live-Modus sind Neu, Öffnen, Zuletzt geöffnet und Beispiele dort gesperrt.
- **Windows: Drag & Drop aus der Palette.** Nach dem Ablegen eines Nodes blieb der Node-Editor leer, bis man zoomte. Der Sichtbereich bleibt jetzt beim Neuaufbau an seiner Stelle, und das Bild wird nach dem Drag neu gezeichnet. (Konnte nur ohne Windows geprüft werden: bitte mit dem Windows-Paket testen.)

## 0.63.0

- **Achsen-Griff in der Bühnenansicht (Reiter Layout).** Am ersten gewählten Fixture erscheinen drei Pfeile (x rot, y grün, z blau). Pfeil fassen und ziehen verschiebt alle gewählten Fixtures entlang der Achse, wie bei Slicern; Einrasten auf 0,1 (Alt: aus). Achsen, die zur Kamera zeigen, sind nur angedeutet. Das Drehen mit Ringen folgt als nächster Schritt. Neu in `wh_preview`: `gizmo.hpp` (Geometrie, Treffer, Zugweite; getestet).

## 0.62.1

- **Controller-Bibliothek: „Auf gewählten anwenden".** Überschreibt Name, Protokoll, Adresse und Port des gewählten Controllers mit einem gespeicherten Eintrag. Damit betreibst du dasselbe Gerät mit anderen Einstellungen (zum Beispiel Art-Net oder sACN) und lädst sie per Klick; die Patches bleiben auf dem Controller, bei Protokollwechsel verschiebt sich das Universe wie gewohnt.

## 0.62.0

- **Controller-Bibliothek.** Wie bei den Bauformen lassen sich Controller (Name, Protokoll, Adresse, Port) im Reiter Ausgabe speichern und in jedem Projekt wieder holen: **In Bibliothek speichern** legt den gewählten Controller unter seinem Namen ab (ohne Namen fragt das Studio danach; gleicher Name ersetzt den alten Eintrag), **Aus Bibliothek +** fügt einen gespeicherten Controller als neuen Controller ein, **Aus Bibliothek löschen** entfernt einen Eintrag aus der Bibliothek (das Projekt bleibt unverändert). Die Datei heißt `controller-library.whfx` und liegt neben `fixture-library.whfx` im Benutzerverzeichnis; die Umgebungsvariable `WHITEHOLEFX_CONTROLLER_LIBRARY` ersetzt den Pfad. Neu in `wh_project`: `writeControllerLibrary`, `parseControllerLibrary`.
- **CI:** Der Paketbau (.deb) kompiliert mit höchstens drei Aufträgen gleichzeitig, weil der Runner bei unbegrenzter Parallelität im Speicher ausging.

## 0.61.0

- **Das Protokoll gehört zum Controller.** Im Reiter Ausgabe wählst du Art-Net, sACN oder DDP in der Controller-Tabelle (neue Spalten Name und Protokoll), nicht mehr je Fixture. Die Patch-Tabelle wählt den Controller und zeigt das Protokoll nur an; **Universe und Erster Kanal** sind bei Art-Net und sACN aktiv, der **DDP-Offset** nur bei DDP. Die Universe-Spalte nennt die Zählweise (**Art-Net ab 0, sACN ab 1**) und begrenzt den Bereich je Protokoll. sACN-Priorität und Quellname erscheinen nur, wenn ein Controller sACN spricht.
- **Protokollwechsel verschiebt das Universe.** Wechselt ein Controller zwischen Art-Net und sACN (oder ein Fixture auf einen Controller mit anderem Protokoll), wird die Universe-Nummer der Patches um 1 verschoben, damit das „gleiche“ Universe gemeint bleibt. Die Statuszeile nennt es, Rückgängig nimmt es zurück.
- **Dateiformat:** `destination <n> <adresse|multicast> [port] [protocol artnet|sacn|ddp] [name "…"]`. Ältere Dateien laden wie bisher: jeder Controller bekommt das Protokoll seiner Patches, bei gemischten Protokollen auf einer Adresse entstehen zusätzliche Controller. Neue Dateien lassen sich in Programmen vor 0.61 nicht öffnen.
- **Fix: falscher „Stillstand“-Bericht beim Speichern.** Der Wächter hielt den offenen Windows-Dialog „Speichern unter“ (oder „Öffnen“) nach fünf Sekunden für ein Einfrieren und schrieb einen Bericht. Während dieser Dialoge ist der Wächter jetzt angehalten.

## 0.60.0

- **Neue Gruppe „Generators 1D“ für Strips.** Sechs Generatoren, die mit einer Koordinate entlang einer wählbaren Achse (`axis` X/Y/Z) rechnen: **Comet** (Lauflicht mit Schweif, auch Ping-pong), **Pulse Waves**, **Strip Gradient** (drei Farben, durchlaufend), **Meteors** (bis zu acht), **Sparkle** (Funkeln, `cells` = LED-Zahl) und **Level Bar** (Pegelbalken, `level` per Kabel, zum Beispiel von „Audio Level“). Sie laufen auf jedem Fixture, das in der Achsenrichtung ausgedehnt ist.
- **Rechtsklick auf einen Ein- oder Ausgang** im Node-Editor zeigt Nodes mit passendem Port; der gewählte Node entsteht daneben und wird sofort verbunden (wie beim Rechtsklick auf freie Fläche, nur mit passender Auswahl).

## 0.59.1

- **Localhost in der Netzwerkkarten-Auswahl (#35).** Einstellungen → Netzwerk bietet zum Senden und Empfangen jetzt auch „Localhost“ (127.0.0.1) an, zum Testen auf demselben Rechner.
- **Auswahlfelder zeigen die Zahl.** Bei Parametern mit Liste (zum Beispiel die Form bei „Expanding Shapes“) steht vor jedem Eintrag der gespeicherte Wert („0 – Circle“, „1 – Square“ …). Das ist die Zahl, die in der Projektdatei steht.
- **Audio-Nodes besser einzuordnen.** Die Beschreibungen von „Kick / Snare / Hat“ und „Audio Level“ sagen, wann man welchen nimmt (Einzelschläge, Gesamtlautstärke, Takt). Die Nodes bleiben getrennt: Kick / Snare / Hat hat eigene Ausgänge (Treffer, Pulse, Age) und eine eigene Schwelle.

## 0.59.0

- **Benutzerbibliothek für Bauformen.** Bauformen aus dem Reiter Fixtures bleiben jetzt über neue Programmversionen und neue Projekte erhalten: Das Studio spiegelt jede Änderung (anlegen, ändern, umbenennen, duplizieren, entfernen) in `fixture-library.whfx` im Benutzerverzeichnis (Linux `~/.local/share/WhiteHoleFX`, Windows `%APPDATA%\WhiteHoleFX`). Neue Projekte beginnen mit diesen Bauformen; der Knopf **Aus Benutzerbibliothek ergänzen** holt fehlende in ein geöffnetes Projekt. Die Datei wird atomar geschrieben; ist sie defekt, bleibt sie unangetastet und es gibt eine Meldung. Die Projektdatei bleibt eigenständig (die Bauformen stehen weiter darin). Neu in `wh_project`: `writeFixtureLibrary`, `parseFixtureLibrary`.

## 0.58.1

- **Ausgabe: Port-Spalte sichtbar.** In der Zieltabelle sind jetzt beide Spalten (Adresse, Port) in der Breite ziehbar und verschiebbar; die Port-Spalte war vorher nur ein schmaler Streifen.
- **Neues Beispiel `examples/einstieg/zwei-ausgaenge.whfx`:** zwei Output-Nodes parallel, jeder mit eigenem Ziel (`target fixture`), unsichtbar addiert. Die bisherigen Beispiele haben nur einen Output im Hauptgraphen (`looks`/`cuelist`: je Look ein eigener Graph mit einem Output), deshalb zeigte keines mehrere Outputs.

## 0.58.0

- **Reiter Test mit Bühne.** Neben den Testbildern (Farbe, Auswahl, Laufbalken, Farbreihenfolge, Lauflicht) zeigt der Reiter Test die ganze Bühne in 3D mit den Farben des Testbilds und lässt es laufen, auch wenn „Ausgabe senden“ aus ist. Ohne Testbild zeigt sie die Anlage.
- Tutorial (alle fünf Sprachen) und Studio-Handbuch beschreiben die vier Reiter Fixtures, Layout, Ausgabe, Test.
- CI: Der Studio-Lauf unter Linux baut mit höchstens 3 Compilern gleichzeitig (der unbegrenzte Lauf wurde bei den vielen neuen Dateien vom Runner abgebrochen, „Exit code 143“).

## 0.57.0

- **Stage Config hat vier Reiter: Fixtures, Layout, Ausgabe, Test.** Die Bühnenansicht liegt jetzt im Reiter Layout neben der Fixture-Liste (die eigene Seite „Ansicht“ und die kleine Ansicht entfallen). Neuer Reiter **Ausgabe** mit Zieltabelle und einer **Patch-Tabelle** (eine Zeile je Fixture: Senden, Protokoll, Ziel, Universe, Kanal, DDP-Offset, Farbreihenfolge, Gamma, Helligkeit). Der Patch steht nicht mehr im Fixture-Formular.
- **Jedes Ziel lässt sich entfernen**, nicht nur das letzte (`Player::removeDestination`). Fixtures auf höheren Zielen rücken mit ihrer Nummer nach; ein noch benutztes Ziel bleibt stehen, die Meldung nennt das Fixture.
- **Spalten der Tabellen sind verschiebbar** (Ziele und Patch); die Reihenfolge der Patch-Tabelle wird gemerkt. Menü Stage Config: Fixtures …, Fixture hinzufügen …, Layout … (F4), Ausgabe …, Testmodus ….

## 0.56.0

- **Fixtures im Layout: Bauform und Drehung.** Im Formular eines Fixtures (Stage Config → Layout) gibt es jetzt **Drehung x y z** in Grad (um die Mitte des Fixtures; Ring, Säule, Matrix, Strip, Cube) und die Auswahl **Bauform** aus der Bibliothek. Fixtures aus einer Bauform zeigen keine eigenen Formfelder mehr (die Form ändert man im Reiter Fixtures für alle Exemplare zugleich); „(eigene Form)“ löst ein Fixture von der Bibliothek, seine Form bleibt. Neuer Knopf **Aus Bauform** legt ein Exemplar samt Patchvorschlag an. Das Verteilen der Exemplare auf der Bühne (Verschieben, Ausrichten, 3D-Ansicht) geht wie bisher.

## 0.55.0

- **Stage Config: neue Seite „Fixtures“ (Bibliothek der Bauformen).** Bauformen anlegen (2D-Matrix, 3D-Matrix, Kreis, Strip, Säule), Maße und Verkabelung einstellen, Vorschau in 3D und ein Test-Knopf, der ein Muster über die Form laufen lässt (Lauflicht, Balken x/y/z, Farbfolge). Ändern wirkt auf alle Exemplare im Layout. Neues Menü Stage Config → Fixtures …; das Fenster ist breiter. Die Seiten Layout (Verteilen und Drehen), Ausgabe und Test werden in 0.56 und 0.57 neu gebaut.

## 0.54.0

- **Datenmodell für das neue Stage-Config-Fenster.** Neue Formen **Ring** (`ring`) und **Säule** (`helix`), **Drehung** von Fixtures um drei Achsen (`rotate x y z`) und eine **Fixture-Bibliothek** im Projekt (`fixturetype "Name"` … `end`, Verwendung mit `type "Name"`). Ändert man eine Bauform, folgen alle Exemplare. Abtastung und Vorschau berücksichtigen die Drehung. Die Bedienung im Studio folgt mit den nächsten Versionen; bestehende Projekte laden unverändert.

## 0.53.0

- **Mausrad ändert keine Werte mehr.** Im ganzen Programm scrollt das Mausrad nur noch die Fläche; Zahlenfelder, Auswahlfelder und Schieber ändern ihren Wert nur durch Klick, Ziehen, Tippen oder Pfeiltasten. Der Rauchtest der CI prüft das.
- **Deutlichere Scrollbalken.** Breiter (16 Pixel), mit abgesetztem Griff und Hervorhebung unter der Maus.
- **„LED-Positionen importieren“ entfernt** (Menü Stage Config und Knopf im Layout). Das Einlesen von Punktwolken aus Projektdateien bleibt; der Import kehrt mit dem neuen Stage-Config-Fenster zurück.

## 0.52.0

- **Skalierung am Kabel.** Eine Verbindung kann ihren Wert umrechnen: `Wert × Faktor + Offset`, danach begrenzt auf den Bereich des Parameters. Im Parameter-Dock erscheint unter jedem gesteuerten Zahlenparameter eine Zeile „Kabel:“ mit Faktor und Offset; „An Bereich anpassen“ spannt einen Wert von 0 bis 1 über den ganzen Bereich (Winkel ohne Bereich: 0 bis 360), ↺ setzt zurück. Gespeichert wird `connect a.out -> b.angle scale 360 offset 0` (nur wenn nicht 1 und 0); Kopieren, Einfügen, Presets und Rückgängig nehmen die Skalierung mit. Ohne Angaben ändert sich nichts.

## 0.51.0

- **Ukrainisch als Sprache.** Oberfläche (alle Menüs, Dialoge und Hinweise) und eingebautes Tutorial gibt es jetzt auch auf Ukrainisch (Hilfe → Sprache / Language → Українська; `--lang uk`). Namen von Nodes, Parametern und Ports bleiben englisch.

## 0.50.1

- Alte Projekte: Die frühere automatische `behind`-Kette zwischen Output-Nodes wird beim Laden entfernt (zur Sicherheit auch beim Übersetzen aufgetrennt). Vorher riss dort ein Output ohne Quelle alle nachfolgenden mit ab.

## 0.50.0

- **Mehrere Outputs laufen echt parallel (unsichtbarer Adder).** Die gespeicherte Verkettung der Output-Nodes (`behind`) entfällt. Stattdessen fasst die Engine beim Übersetzen alle Output-Nodes mit angeschlossener `source` selbst über versteckte Add-Nodes zusammen; im Projekt und im Editor erscheint davon nichts. Nimmt man einer Kette den Generator weg, bleiben die anderen Outputs unberührt; ein frischer Output ohne Effekt bleibt dunkel. Überlappen sich zwei Ziele, addieren sich die Bilder (statt „später gewinnt“). Looks nehmen alle Outputs mit.
- Wird der Ausgang des Projekts gelöscht und war ein Output, rückt er auf einen anderen Output.

## 0.49.1

- Die automatische Verkettung der Output-Nodes wird nicht mehr als Kabel gezeichnet: Mehrere Outputs wirken im Editor unabhängig voneinander, bleiben aber alle aktiv.

## 0.49.0

- **Legende der Ports.** Hilfe → „Legende der Ports …“ öffnet ein schwebendes Fenster mit Farben und Formen aller Porttypen und ihrer Bedeutung (Ausgang gefüllt, Eingang als Ring, Ausgang des Projekts, überbrückt).
- **Mehrere Output-Nodes sind immer alle aktiv.** Bisher lief nur der, an dem der Ausgang hing. Jetzt verkettet das Studio jeden Output mit dem vorigen (`behind`) und hält den Ausgang am letzten; auch beim Laden alter Projekte.
- **Region-Dialog verständlich.** Prozentangaben statt 0 bis 1, Schnellwahl (Links, Rechts, Oben, Unten, Mitte) und eine kleine Bühnenvorschau mit dem Rechteck.
- **Nodes ohne Parameter im Parameter-Dock.** Nodes wie Add fehlten dort bisher; sie erscheinen jetzt mit dem Hinweis „Dieser Node hat keine einstellbaren Parameter“.

## 0.48.0

- **Mehrere Outputs mit Ziel.** Ein Output-Node kann Fixtures, Gruppen von Fixtures oder benannte Regionen der Bühne als Ziel haben (Rechtsklick auf den Output-Node → „Ziel zuweisen“). Sein Rechteck wird aus dem Ziel berechnet und folgt dem Layout (Verschieben, Umbenennen, Rückgängig). So gibt es getrennte Effektketten je Fixture oder Gruppe; LEDs ohne Output bleiben dunkel, bei Überlappung gewinnt der spätere Output.
- Im Layout der Knopf **Gruppen**: Gruppe aus gewählten Fixtures speichern, Region anlegen, beide löschen. Projektdatei: neue Zeilen `group`, `region` und `target` im node-Block.
- Der Import von LED-Positionen heißt jetzt „LED-Positionen importieren (CSV/JSON) …“ (vorher „Punktwolke importieren“).

## 0.47.0

- **Stage Config übersichtlicher.** Zusammengehörige Felder stehen nebeneinander (Spalten/Zeilen, Kabelstart/Richtung, Protokoll/Ziel, Universe/Kanal, Gamma/Helligkeit), Zahlenfelder sind schmal.
- **Verkabelung in der Vorschau.** Die kleine Vorschau neben dem Formular zeigt den Kabelweg mit Pfeilen, die Start-LED und die LED-Nummern; der Schalter „Verkabelung“ blendet alles aus.
- **LED anklicken.** Ein Klick auf eine LED zeigt Fixture, LED-Nummer, Protokoll, Ziel, Universe und Kanäle (z. B. „sACN Ziel 0 · Universe 2 · Kanal 109–111“). Die Rechnung nutzt dieselben Regeln wie die Ausgabe.
- **Fixture-Bibliothek.** Knopf „Vorlagen“ im Layout: ein Fixture als Vorlage speichern (Form, Maße, Verkabelung, Protokoll, Farbreihenfolge, Gamma, Helligkeit; ohne Universe und Kanal), später mit einem Klick neu anlegen, Vorlagen löschen. Die Vorlagen liegen als `.whfx`-Dateien im Ordner `fixtures` im Programmordner des Nutzers.
- CLI: alle 2 s eine Zeitmessung (echte fps, größte Lücke zwischen Frames, Rechenzeit je Frame) zur Fehlersuche bei ruckelnder Ausgabe.

## 0.46.0

- **Absturz- und Stillstandsbericht für Windows.** Bisher gab es den Wächter (#26) nur unter Linux. Jetzt schreibt das Studio unter Windows bei einem Absturz (nicht abgefangene Ausnahme, `abort()`, `std::terminate`) einen Textbericht (Version, Ausnahme, Adresse als Modul+Offset, Aufrufstapel, geladene Module, GPU-Adapter, Windows-Version) und einen Minidump (`.dmp`) nach `%LOCALAPPDATA%\WhiteHoleFX\cache\crash\`. Beim nächsten Start weist ein Hinweis darauf hin, mit Knopf „Ordner öffnen“. Steht der Hauptthread länger als 5 Sekunden, entsteht ebenfalls ein Bericht (`stall-…`), das Programm läuft weiter. `--crash-test` stürzt absichtlich ab (Selbsttest der CI). Die CI legt die `.pdb` als Artefakt „Symbole“ ab, damit sich Adressen später in Funktionsnamen auflösen lassen.

## 0.45.0

- **Audio: Kick, Snare und Hi-Hat getrennt (#121).** Die Analyse hat jetzt je Instrument einen Erkenner (`wh_audio/onset_detector.hpp`): eigener Frequenzbereich, relative Schwelle (auch leise Schläge werden erkannt), Auslösen schon beim Anstieg. Der neue Node **Kick / Snare / Hat** liefert Treffer, Pulse, Stärke und „Age“ (Sekunden seit dem Treffer).
- **Neue Nodes für dunkle, monochrome Treffer:** **Hit Flash** (Fläche, Scheibe, Rahmen oder Balken mit „Level“) und **Shockwave** (Ring, der nach dem Treffer nach außen läuft). Beispiel: `examples/audio/techno.whfx` (Weiß und Rot, sonst schwarz). Phrasen zählt der vorhandene Sequencer (Rezept in `docs/audio.md`).

## 0.44.0

- **Layout-Editor: Raster und Einrasten.** Unter den Anordnen-Knöpfen im Layout gibt es „Raster“ (Linien in der 2D-Vorschau, jede zehnte kräftiger), „Einrasten“ und die Rasterweite (0,1 bis 10 Layout-Einheiten). Beim Ziehen rastet die linke untere Ecke der gezogenen Fixtures am Raster ein, bei mehreren die der Gesamtbox; mit gedrückter Alt-Taste wird ohne Einrasten gezogen. Bei kleinem Zoom wird das Raster automatisch gröber. Die Einstellungen werden zwischen Sitzungen gemerkt. Die Rechnung steht in `preview/grid.hpp` und ist getestet; der Rauchtest prüft Linien und Einrasten.

## 0.43.0

- **Fixtures nebeneinander reihen:** „Verteilen“ im Layout ist ersetzt durch „Nebeneinander ↔“ und „Übereinander ↕“. Die gewählten Fixtures werden in der Reihenfolge ihrer Lage dicht aneinandergesetzt, das erste bleibt stehen; ein Feld „Abstand“ erlaubt eine Lücke. Es genügen zwei Fixtures, und es kann sich nichts mehr überlappen. Kern: `Player::packFixtures` (ersetzt `distributeFixtures`), getestet.
- CI: Der GCC-Job mit ASan baut mit 3 Prozessen, weil der Runner beim Bauen wiederholt beendet wurde.

## 0.42.0

- **Einrasten: Platzierung ohne Überlappung:** Ein in ein Kabel eingefügter Node sitzt jetzt mittig zwischen Quelle und Ziel; fehlt der Platz, rücken das Ziel und alles, was dahinter hängt, nach rechts. Links vor einem Zielnode steht der neue Node direkt davor, rechts dahinter direkt dahinter (auch hier machen Nachbarn bei Bedarf Platz). Das Verschieben gehört zum selben Schritt Rückgängig. Die Rechnung steht in `graph/node_placement.hpp` und ist getestet; der Rauchtest prüft, dass sich nach dem Einfügen kein Node überdeckt.
- **Space auf Auto:** Ripples, Metaballs, Starfield, Fading Pixels und Expanding Shapes haben wie Sphere und Box die Auswahl „Auto (by layout)“ als Standard: Auf flachen Matrizen rechnen sie in 2D, bei einem räumlichen Aufbau (LEDs mit Tiefe) in 3D. Gespeicherte Projekte mit gesetztem „Space“ bleiben unverändert; nur Nodes, die den Standard nutzten, folgen jetzt dem Aufbau.

## 0.41.0

- **#30 Info-Zeichen:** Jeder Node hat im Kopf ein kleines „i“. Mit der Maus darüber erscheint eine Beschreibung des Node-Typs als Tooltip, ein Klick zeigt sie sofort. Dieselbe Beschreibung steht im Tooltip der Palette. Die 69 Texte gibt es auf Deutsch und Englisch (Französisch und Spanisch zeigen vorerst den englischen Text). Der Rauchtest (`--exercise`) meldet jeden Node-Typ ohne Beschreibung, neue Typen brauchen also einen Eintrag in `node_info_texts.cpp`.

## 0.40.1

- **#32 Scale-Node:** Der Regler für „Factor“ und „Factor Z“ reichte von 0,01 bis 100 und war damit unbrauchbar (der sinnvolle Bereich lag auf den ersten Pixeln). Jetzt 0,1 bis 5 (10-fach verkleinern bis 5-fach vergrößern). Ältere Projekte mit Werten außerhalb werden auf den Bereich begrenzt.

## 0.40.0

- **Einrasten beim Ziehen aus der Palette:** Zieht man einen Node auf ein **Kabel**, wird er dazwischen eingefügt (A → neu → B). Zieht man ihn auf einen **Node**, speist er in der linken Hälfte einen Eingang des Ziels, in der rechten Hälfte hängt er hinter dessen Ausgang. Den Port wählt die Höhe der Maus; bei mehreren Eingängen gilt der erste freie des passenden Typs. Ein belegter Eingang bekommt den Node dazwischen. Vor dem Loslassen zeigt der Editor das Ziel hellblau (Rahmen, Kabel, Port) und die neuen Kabel gestrichelt. **Alt** gedrückt halten schaltet das Einrasten ab; Esc bricht den Drag ab. Alles ist ein Schritt Rückgängig. Der Ausgangs-Node rastet nirgends ein. Die Regeln stehen in `graph/node_docking.hpp` (`planDocking`) und sind getestet; `Player::addNodeDocked` führt sie in einem Schritt aus. Pfeiltasten zum Umschalten von Port und Seite folgen später (ein Qt-Drag reicht Tasten nicht durch).

## 0.39.0

- **Palette farbig:** Vor jedem Node in der Palette steht ein Punkt in der Farbe dessen, was er liefert (Bild blau, Wert grün, Farbe rosa, Audio himmelblau, sonst grau). Ansicht → „Palette farbig“ schaltet ihn ab.
- **Passende Nodes hervorheben:** Beim Ziehen eines Kabels aus einem Port werden in der Palette die Nodes abgedunkelt, die sich nicht anschließen lassen. Die Regeln stehen in `graph/port_family.hpp` und sind getestet.

## 0.38.1

- **Scalar → Integer:** Zahlen-Ausgänge (LFO, Math, Map …) lassen sich jetzt auch an ganzzahlige Eingänge und Auswahlfelder anschließen (türkise Rauten, z. B. Mode, Strands, Count). Der Wert wird gerundet und auf den Bereich des Parameters begrenzt; Werte, die keine Zahl sind, bleiben wirkungslos.

## 0.38.0

- **Node überbrücken (Bypass):** Field-Nodes haben im Kopf einen Schalter (Kreis mit Strich), dazu Taste B und Rechtsklick → „Überbrücken“. Der Node bleibt im Graphen, reicht aber seinen ersten Field-Eingang unverändert durch (Generatoren ohne Eingang: transparent). Überbrückte Nodes erscheinen abgeblendet mit gestrichelter Durchleitung. Mehrere ausgewählte Nodes lassen sich zugleich schalten, ein Schritt Rückgängig. Gespeichert wird es als Zeile `bypass` im node-Block der Projektdatei.
- **Kategorien:** „Modifier“ und „Transform“ sind jetzt eine Kategorie „Effects“ (nur die Anzeige im Palettenfenster; Node-Typen und gespeicherte Projekte bleiben unverändert).

## 0.37.8

- **#29:** Ein per Doppelklick (oder Suche, Menü, Palette) angelegter Node ist danach der einzige ausgewählte. Vorher blieben die bisher gewählten Nodes gewählt, und der nächste Zug mit der Maus verschob alle mit. Mit Prüfung im Rauchtest.
- **#27:** Das Studio merkt sich Fenstergröße, Lage und die Anordnung der Docks und Leisten und stellt sie beim nächsten Start wieder her. Ansicht → „Fensteranordnung zurücksetzen“ vergisst sie wieder. Im Live-Modus wird nur die Geometrie gemerkt.
- Intern: Node-Überbrückung (Bypass) im Kern, noch ohne Schalter im Editor (Zeile `bypass` in der Projektdatei).

## 0.37.7

- **Fix:** Node-Editor: Das Mausrad blockierte komplett, wenn die Ansicht außerhalb von 0,25..3-fach lag (etwa nach „Alles zeigen“ bei vielen Nodes). Jetzt zoomt es immer in Richtung dieses Bereichs. Neuer Zoom-Test im Rauchtest (`--exercise`).

## 0.37.6

- **Fehlersuche #26:** Der Wächter nimmt bei einem Stillstand nach einer Sekunde eine zweite Stapelprobe und zeigt, welche Qt-Ereignisse (Klasse und Typ) in dieser Zeit am häufigsten waren. Der erste Stapel aus dem Freeze zeigte eine Ereignisschleife beim Ein-/Ausblenden von Widgets; so lässt sich das betroffene Widget benennen.

## 0.37.5

- **Fehlersuche #26 (Freeze/Absturz):** Das Studio hat unter Linux einen Wächter. Steht die Hauptschleife länger als 2 s, gibt er den Aufrufstapel des Hauptthreads aus (stderr und `~/.cache/WhiteHoleFX/stack.txt`); dasselbe bei einem Absturz (SIGSEGV, SIGABRT …). Abschalten mit `WHITEHOLEFX_NO_WATCHDOG=1`. Selbsttest: `whitehole_studio --hang-test` (läuft auch in der CI).

## 0.37.4

- **Fix:** Sphere und Box zeigten auf einer 2D-Matrix nichts (dort ist `p.z = 0`, die Körper lagen bei `cz = 0.5`). Neuer Parameter `space` mit *Flat*, *Volume* und *Auto* (Standard): Auto wählt selbst — flache LED-Karte → Kreis/Rechteck, räumliche → Kugel/Quader.
- Intern: neuer Shader-Platzhalter `@volume` (aus `WhFrame.volume`, gesetzt von der Sampling-Stage, sobald eine LED z > 0 hat).

## 0.37.3

- **Build:** 0.37.2 ließ sich auf Ubuntu 22.04 nicht bauen (fehlendes `#include <QAction>` in `main_window_exercise.cpp`).

## 0.37.2

- **Strg+N gleich nach dem Start (#26):** Neue Prüfung `whitehole_studio --ctrl-n` löst „Neu“ ohne geladenes Projekt aus, wie ein
  Tastendruck direkt nach dem Start. Die CI führt es (auch mit Wiedergabe) aus und zeigt bei einem Absturz den Aufrufstapel.

## 0.37.1

- **Fehlersuche Einfrieren (#26):** Im Terminal meldet das Studio jetzt, wenn die Hauptschleife länger als 0,5 s stand, ein Frame
  länger als 0,25 s dauerte (getrennt nach Player und Bild/Panels) oder der Grafiktreiber länger als 0,3 s für einen Shader brauchte.

## 0.37.0

- **Fehlende Eingänge (#25):** Bei Blend, Mix, Crossfade, Add und Mask gilt ein unverbundener Eingang jetzt als durchsichtiges
  Schwarz statt die Ausgabe zu sperren (bei Blend/Over bleibt A sichtbar, wenn B fehlt). Bearbeiten → Strenge Eingänge schaltet
  das alte Verhalten wieder ein (`settings ... strict-inputs on`, ein Rückgängig-Schritt). Nodes mit nur einem Eingang bleiben streng.
  Ältere Programme lehnen Dateien mit `strict-inputs` ab.

## 0.36.5

- **Einfrieren (#26):** Der GPU-Start ist wieder genau wie vor 0.36.2: Ohne `WHITEHOLEFX_GPU_BACKEND` bekommt die Bibliothek keinen
  Instanz-Deskriptor mehr und wählt ihre Voreinstellung. 0.36.2 hatte immer einen (leeren) Deskriptor übergeben; das ist
  der einzige Unterschied beim GPU-Start zwischen 0.36.0 und 0.36.3, und das Studio fror erst danach ein.

## 0.36.4

- **Messvarianten für den Text-Node (#13):** `WHITEHOLEFX_TEXT_VARIANT` kennt jetzt zusätzlich `s` (feste Startposition), `g`
  (jedes Zeichen ein „A“), `h` (jeder Schriftpunkt gesetzt), `k` (ganzes Bild in der Textfarbe) und `q` (ganzes Bild rot).
  Auf einer GTX 760 (Vulkan) zeigten die Umschreibungen a, b und c keine Wirkung; so wird sichtbar, welche Stufe versagt.

## 0.36.3

- **Fehlersuche Text auf NVIDIA (#13):** Der Text-Node läuft auf Software-Vulkan und OpenGL, bleibt aber auf einer GeForce GTX 760
  (Vulkan) unsichtbar. Mit `WHITEHOLEFX_TEXT_VARIANT` (`a`, `b`, `c` oder kombiniert, zum Beispiel `abc`) lassen sich drei
  gleichwertige Umschreibungen des Shaders einschalten, um die Stelle zu finden, die der Treiber falsch übersetzt
  (siehe `builtin_text_variants.hpp`). `whitehole_cli --snapshot` zeigt jetzt die Zahl heller LEDs.

## 0.36.2

- **Grafikschnittstelle wählbar (#13):** Mit der Umgebungsvariable `WHITEHOLEFX_GPU_BACKEND` (`vulkan`, `gl`, `dx12`, `metal`)
  lässt sich die Schnittstelle erzwingen, zum Beispiel `WHITEHOLEFX_GPU_BACKEND=vulkan whitehole_studio`. Der Adapter-Name
  zeigt jetzt auch die Schnittstelle. Die CI führt die Text-Prüfung zusätzlich auf OpenGL aus.

## 0.36.1

- **GPU-Adapter sichtbar (#13):** Studio (Hilfe → Über und Terminal) und `whitehole_cli` zeigen, auf welchem Adapter gerechnet
  wird. Bei Fehlern, die nur auf echter Hardware auftreten (Schrift fehlt), ist das der erste Hinweis.

## 0.36.0

- **Random Pixels (#24):** Neuer Generator `wh.generator.randompixels`: leuchtet zufällige Pixel auf, ein Feld je LED
  (`columns` x `rows`, Standard 32 x 16), Dichte, Takt, Blink oder Fade, Farbe zwischen A und B.
- **Text (#13):** Die CI prüft jetzt das fertige Fensterbild der Laufschrift (`scripts/check_text_pixels.py`), nicht nur
  die Session. So zeigt sich, ob die Schrift auf dem Weg Player, Vorschau, Zeichnen verloren geht.

## 0.35.0

- **Cuelist (#21):** Looks in fester Reihenfolge mit Auslöser (GO, Zeit, Taste, DMX, Audio-Beat), Delay und Überblendzeit.
  Neues Dock Ansicht → Cuelist, `cue`-Zeilen in der Projektdatei, Beispiel `examples/einstieg/cuelist.whfx`.
  Hinweis: Ältere Programme lehnen Projekte mit Cues ab.
- **Build:** Die GPU- und Windows-Tests übersetzen wieder (Hilfsfunktion in `text_session_on_device_test.cpp` hieß wie ein
  Namensraum).

## 0.34.0

- **Master per DMX (#17):** Einstellungen → DMX-Eingang: Ein DMX-Kanal (Art-Net oder sACN, Universe, Kanal) steuert die
  Gesamthelligkeit. Der Master-Regler folgt dem Pult; fällt das Signal 5 Sekunden aus, hält der Master seinen Wert.
- **Farbwahl (#20):** Eine gewählte Farbe wird nicht mehr durchsichtig. Der Dialog startete bei Farben mit Alpha 0 (zum Beispiel
  dem Text-Hintergrund) mit Alpha 0 und gab es zurück. Jetzt startet er sichtbar, und ein Ergebnis mit Alpha 0 wird sichtbar;
  durchsichtig macht der Schalter „Transparent“. Das kann auch die „fehlende“ Schrift im Text-Node erklären (#13): eine so
  gewählte Textfarbe war unsichtbar.
- **Zahlenfelder (#22):** Felder im Parameter-Panel sowie bei Überblendzeit und Testmuster übernehmen den Wert erst bei Enter
  oder beim Verlassen. Vorher schrieb jede Taste den Wert zurück ins Feld, und halb getippte Zahlen („0,“) wurden mitten im
  Tippen überschrieben.
- **Value Noise (#19, #16):** ruhiger. Die höchste Geschwindigkeit sinkt von 8 auf 3 Zellen pro Sekunde, und `scale` beginnt bei 2
  statt 1 Zelle über die Leinwand, damit nicht die ganze Wand eine einzige Zelle ist und gemeinsam aufleuchtet.
- **Text-Node (#13):** Neue Prüfung auf dem GPU-Gerät, die das ganze Projekt (Layout 32 × 16, Standardwerte, Laufschrift über die
  Zeit) bis zu den LED-Farben fährt (`text_session_on_device_test.cpp`).

## 0.33.0

- **Schnellere 3D-Vorschau:** Der Schein (Glow) rechnet nur noch innerhalb seines Hofs (Vergleich der Abstandsquadrate statt Wurzel für
  jeden Pixel), überspringt schwarze LEDs und rundet ohne `lround`. Gemessen: etwa 2,5- bis 3-mal schneller bei 512 bis 14 000 LEDs, Bild unverändert.
- **Node-Verzeichnis im Terminal:** `whitehole_cli --list-nodes` und `--describe-node <typ>` zeigen Typen, Ports und Parameter
  (mit Bereich, Standardwert und der Bedeutung von Auswahlzahlen). Siehe [Projektdatei](docs/project-format.md).
- **Fehlersuche:** Neue Fuzz-Tests (zufällig veränderte Projektdateien, CSV-/JSON-Import, zufällige Editor-Aktionen mit
  Rückgängig/Wiederholen) und ein Benchmark `wh_bench` (`-DWHITEHOLEFX_BUILD_BENCH=ON`). Siehe [BUILDING.md](BUILDING.md).

## 0.32.0

- **Sprachen:** Die Oberfläche gibt es auf Deutsch, Englisch, Französisch und Spanisch. Umschalten unter *Hilfe → Sprache / Language*
  (der Titel ist absichtlich zweisprachig); das Programm bietet den nötigen Neustart an und öffnet dasselbe Projekt wieder.
  Ohne Wahl gilt die Sprache des Systems (sonst Englisch). `whitehole_studio --lang fr` überstimmt die Wahl. Die Kataloge sind
  gettext-Dateien (`apps/whitehole_studio/i18n/*.po`), gepflegt mit `scripts/i18n.py`; neue Texte sind dort sofort sichtbar und
  die CI prüft, dass nichts fehlt und die Platzhalter (%1) stimmen. Siehe [Sprachen und Übersetzen](docs/translating.md).
- **Tutorial:** Eingebaut unter *Hilfe → Tutorial*, in allen vier Sprachen (`docs/tutorial/`).
- **Fünf 3D-Beispiele** unter *Datei → Beispiele → 3D*: Ausrichtung prüfen, Plasma im Würfel, Scheibe durch den Cube, Regentropfen
  als Kugelschalen, Säule mit gewickeltem Strip. Die Beispiele liegen jetzt in Untergruppen (Einstieg, Effekte, Audio, 3D,
  Daten); das Menü zeigt sie als Untermenüs. Siehe [Beispielprojekte](docs/examples.md).

## 0.31.0

- **Port-Farben und -Formen:** Die zwölf Port-Typen haben neue, über den Farbkreis verteilte Farben. Dazu kommt eine Form
  (Kreis, Raute, Quadrat, Dreieck je Typfamilie), und **Ausgänge sind gefüllt, Eingänge nur ein Ring**. So lassen sich auch ähnliche
  Typen und Ein-/Ausgänge auf einen Blick auseinanderhalten.
- **Node-Palette:** Kategorien sind beim Start zugeklappt. Rechtsklick auf einen Node-Typ → *Zu Favoriten hinzufügen*; Favoriten stehen
  oben in der Gruppe „Favoriten“ (und mit Stern in ihrer Kategorie) und werden gespeichert. Beim Suchen sind die Treffer aufgeklappt.
- **Löschen überbrückt:** Wird ein Node aus einer Kette gelöscht (A → X → B), verbindet der Player A direkt mit B, statt die Kette
  zu zerreißen. Der Node gibt dafür seinen ersten belegten Eingang gleichen Typs an die Ziele seines Ausgangs weiter. Rückgängig stellt
  alles in einem Schritt wieder her.
- **Kein „Hold Last Look“ mehr bei fehlendem Eingang:** Fehlt auf dem Weg zum Ausgang ein Pflicht-Eingang (Kabel gelöscht oder
  getrennt), gehen die LEDs aus, statt das letzte Bild weiter zu zeigen. Sobald der Graph wieder vollständig ist, läuft der Effekt weiter.
  Bei anderen Fehlern (z. B. eine fehlerhafte Eingabe) bleibt das letzte gute Bild wie bisher.

## 0.30.0

- **3D-Vorschau lesbar:** Ausgeschaltete LEDs erschienen als graue Scheiben und verdeckten im Cube die leuchtenden dahinter.
  Neu im Menü Ansicht → 3D-Darstellung: *Aus-LEDs unsichtbar* (Vorgabe in 3D), *schwach* oder *grau* (wie 2D), dazu *Leuchten
  (additiv)*: leuchtende LEDs mit weichem Schein, Farben addieren sich, nichts verdeckt etwas. Die Wahl wird gespeichert und bleibt
  beim Wechsel zwischen den 3D-Ansichten. Die 2D-Ansicht ist unverändert.
- **Bühnenansicht im Stage Config:** Neue Seite „Ansicht“ mit der Anlage im Raum (drehbar, Front/Seite/Oben): eigener Farbton je Fixture,
  heller entlang des Kabels, **erste LED weiß**, Rahmen und Achsenkreuz (x rot, y grün, z blau), Auswahl hervorgehoben. Dazu eine kleine
  Ansicht oben im Tab „Fixtures“, die sich bei jedem Wert sofort ändert.

## 0.29.1

- **Farbauswahl erschien nicht (#18):** Unter Linux öffnete sich der Farbdialog bei manchen Fenstermanagern hinter dem
  Hauptfenster, unsichtbar, aber mit dem Fokus (sichtbar erst nach dem Verschieben des Fensters). Der Dialog hängt jetzt
  am Hauptfenster, wird von Qt selbst gezeichnet (nicht der native Dialog) und ausdrücklich nach vorn geholt.

## 0.29.0

- **3D-Nodes:** Die Nodes kennen jetzt die Tiefe. Alle neuen Regler stehen am Ende des Parameterfensters und sind so voreingestellt,
  dass 2D-Bilder und alte Projekte unverändert aussehen.
  - Linear Gradient und Scan Line: `elevation` kippt die Richtung zur z-Achse (Scan Line wird zur Scheibe durch den Würfel).
  - Plasma, Fire: `depth` legt die Wellen beziehungsweise das Rauschen durch z.
  - Ripples, Metaballs, Starfield, Fading Pixels, Expanding Shapes: Auswahlfeld `space` (Flat oder Volume); Volume rechnet
    Kugelschalen, Würfelzellen und z-Bahnen. Expanding Shapes hat dazu `cz`. Sine Lines: `frequencyZ`.
  - Scale (`factorZ`), Slide (`z`), Tile (`countZ`), Pixelate (`cellsZ`), Region (`zStart`, `zSize`) wirken auch in der Tiefe.
  - **Neu:** Box (Quader), Helix (Schraube), Position Test (x/y/z als Rot/Grün/Blau, zum Prüfen von Verkabelung und Startecke)
    und Twist (verdreht den Raum um eine Achse).
  - Neuer GPU-Test, der einen 3×2×4-Würfel abtastet und jede LED mit einer Rechnung auf der CPU vergleicht.

## 0.28.0

- **Menü „Stage Config“:** Die Bühne wird einmal am Anfang eingerichtet und danach selten angefasst, darum hat sie ein eigenes
  Menü (zwischen Bearbeiten und Ansicht): Fixture hinzufügen …, Punktwolke importieren …, Layout und Patch … (F4), Testmodus ….
  Das Fenster heißt jetzt „Stage Config“ (vorher „Stage Setup“, in Ansicht). Im Live-Modus ist das Menü gesperrt.
- **Dialog „Fixture hinzufügen“:** Statt „Matrix +“ und „Strip +“ auf Knopfdruck fragt ein Dialog alles in einem Schritt:
  Form (Matrix, Strip, 3D-Gitter), Anzahl LEDs in x y z, Abstand, Position, Verkabelung (Zählrichtung, Serpentine, Startecke)
  und Patch (automatisch, manuell, nicht senden). Eine Zeile zeigt LED-Zahl, Größe und Kanäle schon vor dem Anlegen.
- **Startecke bei 3D-Gittern:** `grid` kennt `flipx`, `flipy`, `flipz` (das Kabel beginnt am oberen Ende der Achse). Bisher
  begann der Strang immer links unten hinten. Alte Projekte laden unverändert. Das Formular des Fixtures hat dieselben Schalter.

## 0.27.0

- **Menüleiste aufgeräumt:** Die Menüs stehen in Betriebsreihenfolge: Datei, Bearbeiten, Ansicht, Wiedergabe, Live, Hilfe
  (Wiedergabe steht jetzt vor Live). Datei ist durch Trennlinien in Anlegen/Öffnen, Speichern, Neu laden und Beenden gegliedert;
  Blackout steht in Wiedergabe abgesetzt von Start und Senden.
- **Neues Menü Hilfe:** Dokumentation (F1), Fehler melden oder Idee vorschlagen (öffnet ein neues GitHub-Issue), Tastenkürzel
  (Liste, die aus den Aktionen des Fensters gelesen wird und deshalb nie vom Menü abweicht) und Über WhiteHoleFX (Version, Lizenz).
- **Ausgabe senden leuchtet rot**, solange wirklich Pakete ins Netz gehen.
- Tooltips der Schaltflächen nennen jetzt ihr Tastenkürzel.

## 0.26.0

- **Node-Standardwerte:** Neue Seite „Node-Standardwerte“ in den Einstellungen. Zu jedem Node-Typ lassen sich eigene Startwerte
  festlegen (z. B. Value Noise mit Dichte 0,3); neue Nodes starten damit statt mit dem Wert der Bibliothek. Links die Typen nach
  Kategorie mit Suchfeld (Typen mit eigenen Werten fett), rechts die Parameter mit denselben Bedienelementen wie im
  Parameterfenster; „↺“ stellt eine Zeile zurück, ein Wert gleich dem Bibliothekswert zählt nicht als eigener. Bestehende Nodes
  und geladene Projekte ändern sich nicht; die Werte gehören dem Nutzer (nicht dem Projekt) und werden gespeichert.
- Kern ohne Qt: `runtime::NodeDefaults` mit Text-Kodierung der Werte, `Player::setNodeDefaults`; unpassende Werte (falscher Typ,
  unbekannter Parameter) werden beim Anlegen übersprungen, Bereiche begrenzt der Graph.

## 0.25.0

- **Einstellungen:** Neuer Menüpunkt Bearbeiten → Einstellungen … (Strg+Komma). Das Menü „Eingang“ entfällt, seine Schalter
  wandern in den Dialog: Seite **Netzwerk** (Karte zum Senden und zum Empfangen), Seite **DMX-Eingang** (Art-Net und sACN
  einzeln, Ports) und Seite **Audio** (Aus, Standardgerät, Gerät, WAV-Datei). Die Wahl wird gespeichert; die bisherigen
  Schlüssel (`dmx/artnet`, `dmx/sacn`, `audio/source`) bleiben gültig.
- **Netzwerkkarte wählen:** `UdpSender::bindInterface` bindet das Senden an die Adresse einer Karte (Absender, Broadcast, Multicast),
  `DmxReceiverConfig::interfaceAddress` bestimmt die Karte für sACN-Multicast. Eine Karte, die es nicht gibt, wird abgelehnt
  und die bisherige Wahl bleibt bestehen.

## 0.24.0

- **Stage Setup als eigenes Fenster:** Layout (Fixtures, Patch, Ausgabe-Ziele) und Testmodus liegen nicht mehr als Docks
  rechts, sondern in einem Fenster, das sich über Ansicht > Stage Setup oder F4 öffnet. Es ist nicht modal, lässt sich auf einen
  zweiten Bildschirm ziehen und merkt sich Größe und Platz. Im Live-Modus wird es geschlossen und danach wieder geöffnet, wenn
  es offen war. Rechts bleibt nur das Dock „Parameter“, die Vorschau bekommt mehr Platz.

## 0.23.1

- **Value Noise überarbeitet (Issue #16):** Alle Regler gehen jetzt von 0 bis 1, damit ein LFO sie direkt fahren kann.
  Neu: `density` (Anteil der leuchtenden Pixel: 0 alles aus, 1 alles an, 0,5 die Hälfte, 0,25 ein Viertel; der Rauschwert wird dafür
  in seinen Rang umgerechnet, damit der Anteil wirklich stimmt), `softness` (harte Kante bis weich) sowie `colorA` (aus) und
  `colorB` (an) als Farbeingänge. **Achtung:** `scale` (vorher 0,01–256) und `speed` (vorher −20…20) haben neue Bereiche; ältere
  Projekte laden weiter, ihre Werte werden aber auf 0…1 begrenzt und sehen anders aus (Scale 8 war etwa 0,33, Speed 0,5 etwa 0,25).
  Die Rückwärtsrichtung von `speed` entfällt. Der Anteil stimmt in jeder Zeitphase auf etwa 2 % genau.

## 0.23.0

- **3D-Vorschau:** Die Vorschau lässt sich auf eine frei drehbare 3D-Ansicht umschalten (Leiste „Ansicht“, Strg+1…5):
  ziehen = drehen, Rechtsklick oder Umschalt+Ziehen = verschieben, Rad = zoomen, Doppelklick = zurücksetzen. Dazu feste
  Ansichten Front, Seite und Oben (maßhaltig). Die Ansicht kennt keine Fixture-Formen, nur LED-Positionen, und ist darum für
  Matrizen, Strips, Cubes und hängende Installationen aus vielen Strips gleichermaßen geeignet. Bearbeitet wird weiter in „2D“.
- Kern: `preview::Camera3d`, `Projector` und `renderPreview3d` (Orbit-Kamera, Perspektive oder Parallelprojektion, Tiefensortierung,
  Tiefenhinweis, Rahmen) in `wh_preview`, `Player::image3d`; 2D und 3D teilen sich das Zeichnen der LED-Scheiben.

## 0.22.2

- **Color Ramp (Issue #14):** Neuer Parameter `speed` (Umläufe pro Sekunde, Standard 0,2): Der Node wechselt die Farben von selbst,
  ohne dass ein LFO nötig ist. Die Phase wird aufsummiert und zu `position` addiert; ohne `loop` pendelt er zwischen erster
  und letzter Farbe. `speed` 0 verhält sich wie vorher.
- **Preset und Einfügen (Issue #15):** Ein eingefügter Output-Node (Preset, Kopie, Strg+V) wird jetzt wie ein neu angelegter zum
  Ausgang des Projekts und legt sich über den bisherigen. Vorher blieb er unverbunden, und das Projekt meldete „kein Ausgang“.

## 0.22.1

- **Fehlerbehebung (Issue #11):** Mit zwei Output-Nodes und getrennten Rechtecken gab nur einer Daten aus, weil der zweite
  außerhalb seines Rechtecks durchsichtig war und den ersten damit löschte. Der Output-Node hat jetzt einen optionalen
  Eingang „Behind (rest of canvas)“: Außerhalb des eigenen Rechtecks zeigt er das, was dort anliegt, und innerhalb legt er
  sich über das Dahinterliegende. Ein neu angelegter Output hängt den bisherigen automatisch an `behind`. Bestehende
  Projekte rendern unverändert (ohne Verbindung an `behind` ist es wie bisher durchsichtig).

## 0.22.0

- **Oberfläche aufgeräumt:** Looks-Dock links, Parameter/Layout/Testmodus als Reiter rechts; zwei Leisten („Datei“ und
  „Betrieb“) statt einer überladenen, Master und Blackout rechts außen; Look speichern per Strg+L. Im Live-Modus
  verschwindet die Datei-Leiste, Rückgängig ist gesperrt und die Leertaste ist GO (vorher hätten Start/Stopp und GO
  um die Taste gestritten).
- **Node-Prüfung:** Neue Regeltests für alle eingebauten Nodes (eindeutige Typ-IDs und Namen, Schlüssel in lowerCamelCase,
  Bereiche, Auswahlfelder, Ports); ein neuer Node mit leerem oder doppeltem Namen fällt sofort auf.
- **Messung (Release, ein Kern):** Einen Feldgraphen mit zehn Nodes zu übersetzen dauert rund 34 µs, ein Werte-Graph mit
  25 Nodes kostet rund 23 µs pro Frame. Beides ist gegenüber dem Frame-Budget (25 ms bei 40 fps) vernachlässigbar; Zeit
  kostet allein die GPU und die Ausgabe. Die Messungen laufen mit `wh_tests "[bench]"`.

- **Lizenz:** WhiteHoleFX steht ab dieser Version unter der PolyForm Shield License 1.0.0 (`LICENSE`, `NOTICE`, README,
  Debian-`copyright`). Jede Nutzung ist kostenlos erlaubt, auch auf bezahlten Veranstaltungen; ausgenommen ist, ein
  konkurrierendes Produkt oder einen Dienst daraus zu machen. Versionen bis 0.21.0 bleiben unter Apache-2.0.

## 0.21.0

- **Looks:** Ein fertiger Effekt (Generator, Modifier bis zum Ausgang) lässt sich als Look in einer Liste speichern, mit
  Überblendzeit, und steht mit dem Projekt in der Datei (`look "Name" fade 3` ... `endlook`). Dock „Looks“: speichern,
  überschreiben, in den Editor laden, umbenennen, ordnen, löschen.
- **Live-Modus (F9):** große Look-Knöpfe, Tasten 1 bis 9, Überblendung zwischen zwei Decks, optional „Mit GO“ (vorladen,
  dann Leertaste), eigene Überblendzeit, Fortschrittsbalken; Master und Blackout bleiben erreichbar.
- **Node-Palette:** Fenster mit allen Node-Typen nach Kategorien mit Suche; Nodes per Drag & Drop hinzufügen, durch
  Ziehen auf die Palette entfernen.
- **Leistung:** Änderungen reiner Zahlenwerte (Regler, Überblendung, Value-Nodes) übersetzen den Shader nicht mehr neu
  (`FieldPass::setParameters`); nur Struktur- und Textänderungen bauen die Pipeline neu.
- **Tests:** Parser/Writer-Rundlauf mit Looks, Deck-Überblendung, Player im Live-Betrieb, Parameter-Schnellweg;
  ASan/UBSan ohne Befund im eigenen Code. Neue Rauchtests für Palette und Live-Modus (nur in der CI mit Qt geprüft).

## 0.20.0

- **Neue Werte-Nodes** (Kategorie „Value“): `Math` (Add, Subtract, Multiply, Divide, Min, Max, Power, Modulo, Absolute,
  Quantize, Sine; Fehlerfälle wie Teilen durch 0 liefern 0 statt NaN), `Compare` (Schwelle mit Hysterese, Modus
  Above/Below, Ausgänge `out`, `rise`, `fall`), `Clock` (Tempo × Verhältnis 1/8 bis 8x, `tick`, `phase`, `count`,
  Stopp und Reset; die Phase wird aufsummiert und springt bei Tempowechsel nicht), `Envelope` (ADSR mit linearen
  Flanken, Retrigger vom aktuellen Pegel, Modus One-shot macht aus einem Trigger Anschlag und Ausklingen) und
  `Sequencer` (bis 8 Schritte, Richtung vorwärts/rückwärts/hin und her/zufällig, `value`, `step`, `trigger`, `hit`).
- **Zusammenspiel:** Clock.tick → Sequencer.advance → Envelope.gate → Helligkeit; Beispiel: `examples/takt.whfx`.
- **Intern:** `EdgeDetector` für Flanken, `hashToUnit` jetzt für alle Nodes gemeinsam (builtin_internal.hpp).

## 0.19.0

- **Neue Transformationen:** `Kaleidoscope` (Keile mit Spiegelung, Drehung, Zoom), `Tunnel` (Winkel und Tiefe als
  Koordinaten, Tempo, Drehung mit der Tiefe, Fade in der Mitte) und `Vortex` (Wirbel um einen Mittelpunkt). Alle drei
  haben `cx`, `cy` und `aspect` für Wände, die nicht quadratisch sind.
- **Neuer Modifier `Color Map`:** Helligkeit wird zu einem Farbverlauf aus 2–4 Farben (Falschfarben, Wärmebild), mit
  `shift` und Ringmodus; die Durchsichtigkeit bleibt erhalten.
- **Tests:** alle vier auf einem echten Gerät, Erwartungen vorab im WebGPU-Testaufbau (Chromium) gegengerechnet
  (Spiegelsymmetrie, Wirbelformel, Winkel als x-Koordinate, Palettenstufen).

## 0.18.0

- **Text / Laufschrift:** Neuer Node `Text` (`wh.generator.text`). Eine eingebaute 5×7-Punktschrift mit ASCII und
  ä ö ü Ä Ö Ü ß wird im Shader gezeichnet, ohne Textur. Modus *Scroll* (Tempo in Schriftpunkten pro Sekunde, beide
  Richtungen, Pause vor dem nächsten Durchlauf) oder *Static* (links, mittig, rechts); Höhe, Mitte, Buchstabenabstand,
  Farbe und Hintergrund einstellbar. Beispiel: `examples/laufschrift.whfx`.
- **Textparameter im Shader:** Der Feldcompiler kennt die Platzhalter `@text(schluessel)` und `@textlen(schluessel)`; der
  Text (UTF-8, höchstens 256 Zeichen) wird als Feld von Codepunkten in den Shader geschrieben. Dafür gibt es
  `core/utf8.hpp` (`decodeUtf8`, fehlertolerant). Ein neuer Text baut die Pipeline neu, alle anderen Parameter nicht.
- **Roadmap:** Die Home-Assistant-Integration ist aus der Liste gestrichen.

## 0.17.0

- **Oszilloskop:** Neue Nodes `Audio Waveform` (Kategorie „Audio“) und `Oscilloscope` (Generators). Der Analyse-Frame
  trägt jetzt die letzten 8192 Samples (`AudioFrame::recent`, `sampleRate`); `Audio Waveform` schneidet ein Fenster
  von `span` ms heraus, triggert wie ein Oszilloskop an einem steigenden Nulldurchgang und liefert 32 Punkte,
  `Oscilloscope` zeichnet sie als Linie (mit Glühen und optionaler Füllung). Beispiel: `examples/oszilloskop.whfx`.
- **Neuer Porttyp `AudioWave`:** Die 32 Punkte laufen auf demselben Kanal zur GPU wie das Spektrum (`KernelOutputs::setSpectrum`,
  Slot `Spectrum`, `@spectrum(port, i)`), sind aber ein eigener Typ: Wellenform und Spektrum lassen sich nicht
  vertauschen (`graph::carriesBands`).
- **Tests:** Samples im Frame, Fenster, Trigger, Glättung und Kein-Signal des Waveform-Nodes; Oszilloskop-Linie und
  Füllung auf einem echten Gerät (Erwartungen vorab im WebGPU-Testaufbau gegengerechnet).

## 0.16.0

- **Neue Nodes (Generators):** `Lightning` (Blitze mit Verästelung, Nachschlag und Flash, bis zu drei gleichzeitig)
  und `Particles` (Funken und Konfetti: Wurfparabeln mit Schwerkraft, Schweif, Fächer und Regenbogenpalette).
  Beide sind zustandslos: Zufall kommt aus einem Hash von Takt und Platz, nicht aus einer Partikelliste, das Bild
  ist bei jedem Abspielen gleich. Sie teilen ein Shader-Prelude (`builtin_sparks.cpp`).
- **Beispiele:** `examples/gewitter.whfx` und `examples/funken.whfx`; ein Test lädt und kompiliert sie, damit sie
  nicht still veralten.
- **Tests:** Lightning und Particles auf einem echten Gerät (Blitz hängt oben und endet bei `reach`, Flash,
  ruhendes Teilchen, Richtung, Schwerkraft, Regenbogen). Die Erwartungen sind vorab in einem WebGPU-Testaufbau
  (Chromium mit Software-Renderer) gegengerechnet.

## 0.15.0

- **Audio-Eingang:** Neues Modul `wh_audio` mit FFT, Pegel, 32-Band-Spektrum (40 Hz–16 kHz), Beat-Erkennung
  und Tempo-Schätzung. Quelle ist ein Aufnahmegerät (über miniaudio, wird beim Konfigurieren geladen; abschaltbar
  mit `-DWHITEHOLEFX_AUDIO_CAPTURE=OFF`) oder eine WAV-Datei in Schleife. Studio: Menü *Eingang → Audio*
  (standardmäßig aus, Wahl wird gemerkt, Statuszeile mit Pegel und BPM); Konsole: `--audio-in default|<Gerät>|<datei.wav>`
  und `--audio-devices`; der Prüfbericht nennt Audio-Nodes. Siehe `docs/audio.md`.
- **Neue Nodes (Kategorie „Audio“):** `Audio Level`, `Audio Band`, `Audio Spectrum`, `Beat`, `Tap Tempo` und der
  Effekt `Spectrum Bars` (Equalizer). Beispiel: `examples/audio.whfx`.
- **Spektrum auf der GPU:** Der Porttyp `AudioSpectrum` hat jetzt einen eigenen Weg vom CPU-Node bis in den
  Parameterpuffer (`KernelOutputs::setSpectrum`, `IValueLookup::spectrum`, Slot-Typ `Spectrum` mit 128 Bytes,
  Shader-Platzhalter `@spectrum(port, band)`).
- **Dateipfade:** WAV-Dateien werden auch unter Windows mit Umlauten im Pfad gelesen (UTF-8).

## 0.14.2

- **CI-Reparatur:** Der JSON-Leser kommt ohne `std::pair` mit unvollständigem Typ aus (Clang und
  GCC 11 lehnten ihn ab). Das Studio bindet `test_panel.hpp` in `main_window_file.cpp` ein. Der
  Test „Zuletzt geöffnet“ vergleicht Pfade normalisiert und läuft damit auch unter Windows

## 0.14.1

- **Lizenz:** WhiteHoleFX steht jetzt unter der Apache License 2.0 (`LICENSE`, `NOTICE`); README und
  Debian-Paket (`copyright`) nennen sie. Das Repository ist öffentlich

## 0.14.0

- **Mapping-Import:** LED-Positionen aus CSV- oder JSON-Dateien als Punktwolke laden („Import …“ im
  Layout-Fenster). CSV mit Komma, Semikolon, Tabulator oder Leerraum, Dezimalkomma, Kopfzeile mit
  Spaltennamen; JSON als Liste von Punkten oder Objekten. Optionen: Maßstab, y spiegeln, auf den Ursprung
  schieben. Fehler nennen Datei und Zeile. Beispiel: `examples/bogen.csv`
- Neu: `wh_mapping/point_import.hpp` (`parsePointsCsv`, `parsePointsJson`, `parsePoints`), kleiner JSON-Leser
  (intern), `wh_runtime/point_file.hpp` (`loadPointsFile`, `pointsFixtureName`)
- Studio: `layout_panel_add.cpp` (Fixtures anlegen und importieren), Rauchtest für den Import

## 0.13.1

- **Kommandozeile:** `--dmx-in artnet,sacn` schaltet den DMX-Eingang für die DMX-Nodes ein; `--check` nennt die
  Universen, die das Projekt liest, und der Runner weist darauf hin, wenn DMX gelesen, der Empfang aber aus ist
- Art-Net-/sACN-Ports und die Kanalzahl je Universe stehen nur noch einmal (`whitehole/core/dmx_constants.hpp`)
- Dateien wieder unter 400 Zeilen: `parameter_panel.cpp` (neu: `parameter_editors.cpp`), `node_editor.cpp`
  (neu: `node_editor_edit.cpp`), `stage_on_device_test.cpp` (neu: `sampling_on_device_test.cpp`)
- Alle Quelldateien haben wieder einen Kopfkommentar (63 ergänzt)
- Doku: README, Ausgabe (Windows-Aussage war veraltet), Projektdatei, Werte-Graph

## 0.13.0

- **DMX-Eingang über Art-Net und sACN:** neues Modul `wh_input` liest ArtDmx- und E1.31-Pakete, hält den
  letzten Stand jedes Universe und stellt den UDP-Empfänger (Linux und Windows). Menü „Eingang“ im
  Studio, standardmäßig aus
- **Neue Nodes** (Kategorie „Input“): „DMX Channel“ (Zahl, Schalter mit Schwelle, „Signal da“, optional
  16 Bit) und „DMX Color“ (RGB oder RGB + Dimmer). Zeitlimit und „letzten Wert halten“ bei Signalverlust
- sACN tritt nur den Multicast-Gruppen der Universen bei, die das Projekt liest
- Neu in `wh_runtime`: `findDmxUsage` / `Player::dmxUsage`; `BuiltinLibrary::dmx` ist der gemeinsame Speicher

## 0.12.0

- **Master und Blackout:** Regler „Master“ (Gesamthelligkeit) und Schalter „Blackout“ (Strg+B) in der
  Leiste „Betrieb“. Nicht im Projekt gespeichert; Blackout gewinnt gegen Master und Testbild, die Pakete
  laufen weiter. Banner „BLACKOUT“ in der Vorschau
- **LED-Info:** Tooltip beim Überfahren der Vorschau mit Fixture, Nummer am Kabel, Position, Universe und
  Kanal und aktueller Farbe
- **Zuletzt geöffnet** im Menü Datei (zehn Einträge, fehlende Dateien fallen heraus)
- Neu in `wh_runtime`: `Session::setOutputLevel`, `Player::setMasterBrightness` / `setBlackout`,
  `ledAtPixel` / `describeLed` / `formatLedInfo` / `Player::ledInfoAt`, `addRecentFile` / `removeRecentFile`

## 0.11.0

- **Node-Presets:** ausgewählte Nodes samt Parametern und Kabeln als Datei merken („Als Preset speichern …“
  im Kontextmenü des Node-Editors) und über „Preset einfügen“ als normale Nodes wieder einfügen,
  in jedem Projekt. Dateien: `<Name>.whfxnodes` im Datenordner, Projektformat mit `node`/`connect`
- Neu in `wh_runtime`: `presetToText`, `presetFromText`, `PresetStore` (Ordner mit Presets),
  `applyClipboard` (gemeinsamer Weg für Einfügen und Preset-Export), `Player::registry()`

## 0.10.0

- **Neue Generatoren** (eigene Umsetzungen gängiger Lichteffekt-Ideen, alle zustandslos): Metaballs,
  Starfield (mit Drift), Fading Pixels, Expanding Shapes (Kreis, Quadrat, Raute; nach außen oder innen) und
  Sine Lines (1–8 Wellen mit Farbverlauf). Rezepte in `docs/field-nodes.md`
- Der WGSL-Code der neuen Nodes wurde in einem echten WebGPU (Chromium) übersetzt und mit 37 Zahlenprüfungen
  geprüft; die Tests auf dem Gerät (`node_patterns_on_device_test.cpp`) wiederholen die wichtigsten
- Die Hilfen der Gerätetests für Nodes liegen jetzt in `tests/gpu_device/node_render_support.hpp`

## 0.9.0

- **Testmodus** (Dock „Testmodus“): Testbilder ersetzen den Effekt zur Inbetriebnahme: Farbe,
  Auswahl hervorheben (100 % Weiß), Laufbalken entlang x/y/z, Farbreihenfolge (R, G, B, W) und
  Lauflicht in Kabelreihenfolge. Sie gehen nur raus, wenn „Ausgabe senden“ an ist; ein rotes Banner
  „TESTMODUS“ in der Vorschau und die Statuszeile zeigen den Modus an. Das Testbild gehört nicht zum
  Projekt (nicht gespeichert, nicht im Undo)
- Neu in `wh_runtime`: `renderTestPattern` (reine Rechnung, ohne GPU getestet), `Session::setTestPattern`,
  `Player::setTestPattern` / `clearTestPattern`

## 0.8.0

- **Ausgangs-Node „Output“** (`wh.output.canvas`): der Ausgang als Node; bespielt die ganze Leinwand
  oder nur ein Rechteck (Maßstab einpassen oder Fenster ausschneiden) und hat eine Gesamthelligkeit.
  Ein neu angelegter Output-Node wird automatisch zum Ausgang und hängt sich hinter den bisherigen; die
  Vorlage „Neues Projekt“ benutzt ihn. In der Vorschau lässt sich sein Rechteck wie beim Region-Node ziehen
- **Mischer** (Anregung: die Mischmodi klassischer LED-Software): Blend (Add, Multiply, Screen, Subtract,
  Difference, Lighten, Darken, Over), Crossfade (linear oder progressiv), Mask (Form/Intensität), Key
  (Schwarz durchsichtig)
- **Modifier:** Color Adjust (Farbton, Sättigung, Helligkeit, Gamma, Invertieren), Strobe, Outline
- **Transform:** Slide (Scroll/Übergang), Tile, Pixelate
- **Generatoren:** Solid Color, Scan Line, Ripples, Fire
- Rezepte für Kombinationen in `docs/field-nodes.md`

## 0.7.0

Aus den GitHub-Issues:

- #7 Fixtures hinzufügen: Ohne geladenes Projekt (frisch gestartetes Studio) taten „Matrix +“ und
  „Strip +“ stumm nichts. Jetzt legen sie ein neues Projekt an, dessen erstes Fixture das
  gewünschte ist; der Startbildschirm nennt Strg+N
- #8 LFO: Die Form ist ein Auswahlfeld (Sine, Triangle, Saw, Square). Allgemein gibt es jetzt
  Ganzzahl-Parameter mit Namen (`ParameterDescriptor::choices`), die als Dropdown erscheinen; in der
  Projektdatei bleibt es der Index
- #9 Neuer Node „Symmetry“ (`wh.transform.symmetry`): Achse (X, Y, Z) und Seite als Auswahlfelder,
  Lage der Linie einstellbar. Mirror kann das auch (mehrere Achsen, „Use other half“)
- #10 Color: Der Node hat jetzt Eingänge für Farbton (`hue`), Sättigung und Helligkeit, die mit
  LFO, Random, Time oder Number gesteuert werden können. Neuer Node „Color Ramp“
  (`wh.value.colorramp`) überblendet zwischen 2 bis 4 Farben mit einer Zahl, auf Wunsch im Kreis

## 0.6.0

- **Region-Node:** Der Node „Region“ (`wh.transform.region`) legt den Effekt eines Generators auf ein
  Rechteck der Leinwand (`left`, `top`, `width`, `height`); der Rest bleibt aus. Ist er im
  Node-Editor gewählt, zeigt die Vorschau das Rechteck mit Griffen zum Ziehen (Ecken: Größe, Mitte:
  Verschieben, Pfeiltasten); jede Ziehbewegung ist ein Undo-Schritt
- Die globale Bereichs-Einstellung aus 0.5.0 (`settings … region`, Seite „Bereich“ im Layout-Dock)
  ist wieder entfernt, der Region-Node ersetzt sie. **Hinweis:** Projekte mit `settings … region`
  lassen sich nicht mehr laden; die Zeile löschen und einen Region-Node einfügen
- Kern: `Player::setRegionRect` (Rechteck eines Region-Nodes, ein Undo-Schritt), `Player::setRegion`
  entfällt

## 0.5.1

Aus den GitHub-Issues:

- #1 Vorschau: Die Punktgröße richtet sich nach dem kleinsten Abstand der Form (Matrix mit
  verschiedenem Abstand in x und y, Gitter, Punktwolken), die Punkte überlappen nicht mehr
- #2 Layout: „Entfernen“ entfernt alle gewählten Fixtures; der Rauchtest prüft das Entfernen eines
  Fixtures vorn in der Liste (im Kern ging es immer, ein Test deckt jede Reihenfolge ab)
- #3 Verlauf „nicht linear“: Die Vorschau rechnet jetzt wie die Ausgabe (`sRGB(v^gamma)`, Gamma je
  Fixture aus dem Patch) und zeigt Werte so, wie sie gemeint sind; Farbwähler speichern den
  sichtbaren Wert ohne Umrechnung. **Hinweis:** In älteren Projekten gespeicherte Farben erscheinen
  dadurch anders (sie waren als Licht abgelegt)
- #4 Zahlenfelder: sinnvolle Schrittweiten (Winkel 5° statt 0,1°, ohne Bereich 1, mit Bereich ein
  Hundertstel gerundet), gedrückt halten beschleunigt
- #5 Mirror: auch an der z-Achse, Lage der Spiegellinie einstellbar, wahlweise die obere Hälfte als Vorlage
- #6 Time und LFO: Bereich des Reglers einstellbar (`speedMin`/`speedMax`, `frequencyMin`/`frequencyMax`)

## 0.5.0

- Globaler Effektbereich (`settings … region`): in 0.6.0 durch den Region-Node ersetzt
- Vorschau als Arbeitsfläche: Fixtures anklicken, mit Strg/Umschalt mehrere wählen, per Gummiband
  wählen, ziehen und mit den Pfeiltasten schieben; jede Ziehbewegung ist ein Undo-Schritt
- Layout-Dock: Mehrfachauswahl, Ausrichten (links, rechts, oben, unten, Mitte) und gleichmäßig
  Verteilen
- Kern: `moveFixtures`, `alignFixtures`, `distributeFixtures`; `wh_preview`
  meldet den gezeichneten Ausschnitt (`ViewFrame`) und bietet Treffertests

## 0.4.0

- Node-Editor: Der Node am Ausgang lässt sich löschen; der Ausgang rückt auf den Node davor
  (vorher war das gesperrt). Rückgängig stellt ihn wieder her
- Node-Editor: Kopieren, Einfügen, Duplizieren (Strg+C, Strg+V, Strg+D) samt Parametern und den
  Kabeln zwischen den Nodes; ein Schritt für Rückgängig
- Node-Editor: Suchfeld zum Hinzufügen von Nodes (Strg+Leertaste)
- Neuer Generator „Digital Rain“ (fallende Pixel, `wh.generator.rain`), auch im Cube

## 0.3.0

- Oberfläche: **Datei → Neu** (Strg+N) legt ein Projekt aus einer Vorlage an; **Speichern**
  (Strg+S) neben „Speichern unter“
- Oberfläche: Ein Klick auf einen Node im Editor zeigt dessen Parameter (Dock „Parameter“ nach
  vorn, Gruppe orange umrandet); die Auswahl überlebt Änderungen am Graphen
- Farben können **transparent** sein: Kästchen „Transparent“ an jeder Farbe, Schachbrett im Farbfeld;
  Mix, Add, Verlauf, Kugel und Welle verrechnen Alpha vormultipliziert (deckende Farben unverändert)
- Pakete: Das Linux-.deb wird auf Ubuntu 22.04 gebaut und läuft damit auch auf Linux Mint 21 und
  Ubuntu 24.04

## 0.2.0

- Oberfläche (Qt 6): Parameterregler, Node-Editor, Layout-Editor (Fixtures, Patches, Ziele,
  Einstellungen), Rückgängig/Wiederholen, Beispiele-Menü
- Projektformat: optionale Zeile `at x y` im node-Block (Lage im Editor); alte Dateien bleiben lesbar
- Player (`wh_runtime`): Graph, Layout und Ausgabe bearbeiten; jede Änderung wird samt Ausgabeplan
  geprüft und lässt sich zurücknehmen
- Bauen: CMake-Presets, Skripte zum Laden von wgpu-native (Version gepinnt), `BUILDING.md`
- Pakete: Linux `.deb` (Ubuntu 24.04 / Debian), Windows-Paket aus der CI

## 0.1.0

- Kern: Graph, Compiler, Werte-Graph, Mapping, Ausgabe (Art-Net, sACN, DDP), GPU-Backend
  (wgpu-native), Projektdatei, Konsolen-Runner, erste Oberfläche mit Vorschau
