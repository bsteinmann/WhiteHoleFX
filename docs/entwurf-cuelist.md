# Entwurf: Cuelist-Fenster und Bedienung (8.12.)

Warum es dieses Dokument gibt: Der Nutzer will die Cuelist wie am Pult bedienen und bearbeiten können, auch während sie
läuft. Hier stehen seine Entscheidungen vom 8.12. und die Aufteilung in Schritte, damit der Plan nicht im Chat-Verlauf
liegt (Muster wie `entwurf-midi.md` und `entwurf-live-fenster.md`).

## 1. Wünsche des Nutzers

1. Ein Fenster ähnlich dem Live-Fenster: oben die Ausgabe, daneben die Vorschau des nächsten Cues.
2. Bedienelemente (lernbar auf MIDI, DMX, Tasten): GO+, GO−, Regler zum manuellen Überblenden.
3. In der Liste je Cue eine kleine Vorschau, wie die Raster-Zellen im Live-Modus.
4. Klick auf einen Eintrag bearbeitet das entsprechende Feld.
5. Bei laufender Cuelist in einen anderen Cue springen, falls sich die Reihenfolge akut geändert hat.
6. Bearbeiten auch bei laufender Cuelist.
7. Reihenfolge per Drag-and-drop ändern.

## 2. Entscheidungen (8.12.)

- **Fenster:** eigenes Fenster (wie „Live im eigenen Fenster“), nicht als Dock.
- **Bearbeiten im Lauf:** Änderungen gelten **ab dem nächsten Auslösen**; der laufende Cue ändert sich nicht mitten in der Show.
- **Springen:** nur in zwei Schritten: Cue **als Nächsten setzen**, dann GO. Der laufende Cue bleibt ungestört. Kein
  Sofort-Sprung per Doppelklick.
- **Regler:** Pult-Fader von 0 auf 100 %: blendet von Hand vom aktuellen zum nächsten Cue; bei 100 % wird der nächste Cue
  aktuell, für den folgenden Cue muss der Regler zurück auf 0.
- **GO −:** löst den Cue davor aus, mit der **Fadezeit des Ziel-Cues**.
- Annahmen (nicht abgefragt): die Vorschau je Zeile ist ein Standbild des Looks (animiert wäre bei vielen Cues zu teuer);
  beim Verschieben folgen „aktuell“ und „nächster“ dem Cue selbst.

## 3. Schritte

1. **Bearbeiten im Lauf, Ziehen, Zell-Editoren** (Punkte 4, 6, 7). `Player::setCues(cues, origin)`, `CueRunner::replace`:
   `origin[i]` ist der alte Index des neuen Cues i (`-1` = neu). **Erledigt.**
2. **Als Nächsten setzen und GO −** (Punkt 5). `CueRunner::setNext`, `goBack`, `Player::cueSetNext`, `cueBack`; Knöpfe und
   Rechtsklick im Panel. **Erledigt.**
3. **Manueller Fade-Regler:** `CueRunner::beginManual/cancelManual/completeManual/takeOverManual` merken das Ziel,
   `Player::cueFader` (eigene Datei `player_cue_fader.cpp`) setzt das Mischverhältnis über `LiveDecks::setManualProgress`.
   Regler „Fader“ im Cue-Panel. **Erledigt.**
4. **Lernbare Bedienelemente** (Punkt 2): GO+, GO−, Regler als Live-Funktionen mit MIDI/DMX/Taste, nach dem Muster der
   bestehenden Belegung (`docs/midi.md`). **Erledigt**, siehe Abschnitt 6.
5. **Cuelist-Fenster** (Punkt 1): `CueWindow` mit Ausgabe, Vorschau des nächsten Cues und der Liste.
6. **Mini-Vorschau je Zeile** (Punkt 3): Standbild des Looks.

## 4. Verhalten beim Bearbeiten im Lauf (Schritt 1)

- Aktueller (grün), wartender (gelb) und vorgemerkter/nächster Cue (orange) folgen ihrem Cue, nicht der Position.
- Wird der aktuelle Cue gelöscht, gilt der davor erhaltene Cue als aktuell, der Nachfolger der Lücke ist der nächste.
- Ein wartender Cue (Delay läuft), der gelöscht wird, entfällt. Delay und Fade laufen mit den beim Auslösen gültigen Zeiten
  weiter; den Look und die Fadezeit liest der Player erst beim Beginn der Überblendung aus der Liste.
- Die Tastenkürzel der Key-Cues werden nach jeder Änderung neu angelegt.
- Rückgängig im Editor lässt die Cues unberührt (sie gehören nicht zum Verlauf).

## 5. Verhalten des Faders (Schritt 3)

- Über 0 lädt der Fader den **nächsten** Cue vor (auch einen vorgemerkten) und blendet von Hand zu ihm, **ohne Delay**. Der
  Runner zeigt ihn als `manual` (in der Liste gelb wie ein wartender Cue).
- Bei 100 % wird er aktuell; die Zeit-Auslöser zählen ab da. Danach blendet der Fader erst wieder, wenn er zurück auf 0 war
  (Anzeige „Fader ↓ 0“).
- Zurück auf 0 vor dem Ende: der aktuelle Cue bleibt, das Ziel ist nur noch vorgeladen.
- **GO** während der Überblendung von Hand übergibt an die Uhr: Rest = (1 − Stellung) · Fadezeit des Cues, kein Delay.
- Zeit-, Beat- und DMX-Auslöser des nächsten Cues warten, solange von Hand geblendet wird. Ein anderer Auslöser (Taste,
  GO −, DMX-Sprung) beendet die Überblendung von Hand, ohne erst zum Ziel zu springen.
- Läuft ein Zeit-Fade oder ein Delay, wirkt der Fader nicht (und muss danach erst zurück auf 0), damit nichts springt.
  Steht er beim Start der Cuelist oder nach einem anderen Auslöser hoch, gilt dasselbe.
- Wird das Ziel gelöscht, endet die Überblendung von Hand; ein verschobenes Ziel bleibt Ziel.

## 6. Verhalten der Bedienelemente (Schritt 4)

- **GO+** ist die vorhandene Funktion GO (bei laufender Cuelist löst sie den nächsten Cue aus). **GO −** ist neu: `LiveFunction::Back`
  (Taste, kein Profil-Eintrag, nur eigene Belegung per MIDI oder DMX), ruft `Player::cueBack` und wirkt nur im Live-Betrieb bei
  laufender Cuelist. Seine LED (nur auf einer Taste des Controllers, Kanal 1) leuchtet, solange es einen Cue davor gibt.
- **Regler für den Fade:** kein neuer Regler, sondern die vorhandene „manuelle Überblendung“ (`LiveFunction::Crossfade`). Bei laufender
  Cuelist ruft sie `Player::cueFader` (Pult-Fader, Abschnitt 5), sonst wie bisher die manuelle Überblendung der Looks. Die Stellung
  geht immer an den Player (auch ohne Cuelist), damit ein beim Start schon oben stehender Regler erst zurück auf 0 muss. Werte bis
  3 gelten als 0 (Abholschwelle wie bei den Looks). Der Schieber im Cue-Panel folgt der Stellung im Player.
- **Tasten:** Annahme (nicht abgefragt): „Tasten“ sind Tasten des Computers. GO und GO − haben je ein Tastenkürzel
  (`AppSettings::cueGoKey` Standard Leertaste, `cueBackKey` Standard leer), gelernt im Reiter „Steuerung“ (`KeyLearnButton`) und
  wirksam im Live-Fenster (`LivePanel::setCueKeys`). Einen Tasten-Auslöser für den Fader gibt es nicht (ein Regler lässt sich nicht
  sinnvoll auf eine Taste legen).
- Tests: `tests/runtime/cue_controls_test.cpp`; Rauchtests `exerciseMidiLive`, `exerciseCues`, `exerciseSettings`.
