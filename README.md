# WhiteHoleFX

Quelloffene Echtzeitsteuerung für LED-Matrizen, LED-Cubes, Strips und Pixelinstallationen.
Effekte entstehen in einem Node-Graphen und laufen als Shader auf der GPU. Dieselben
Effekte gelten für flache Matrizen und für LEDs im 3D-Raum.

![WhiteHoleFX Studio: der Color-Ramp-Node im Node-Editor, daneben die LED-Vorschau mit einem Texteffekt](docs/images/studio-color-ramp.png)

> 🇬🇧 **English version: [README.en.md](README.en.md)**

> **Status: früh, aber benutzbar.** Projekte lassen sich in einer Qt-Oberfläche bearbeiten
> (Parameterregler, Node-Editor mit Node-Presets, Layout-Editor, Testmodus, Master/Blackout,
> Rückgängig/Wiederholen), live ansehen und als Art-Net, sACN oder DDP senden; DMX aus dem Netz
> (Art-Net, sACN) lässt sich über Nodes einlesen; MIDI-Controller (z. B. Akai APC mini) lassen sich einbinden; ohne Oberfläche geht es mit `whitehole_cli`. Läuft in der CI auf
> Linux und Windows (GPU dort nur als Software-Adapter geprüft). Bauen und Installieren (Linux-.deb, Windows-Paket): [BUILDING.md](BUILDING.md).
> Siehe [Fahrplan](#fahrplan) und [Projektdatei](docs/project-format.md).

## Idee in drei Sätzen

Ein Effekt ist eine Funktion von Position und Zeit auf eine Farbe. Der Compiler verschmilzt
einen ganzen Node-Graphen zu **einer** Shader-Funktion. Das Mapping sagt, wo jede LED im
Raum sitzt, und tastet die Funktion genau dort ab.

## Module

| Modul | Aufgabe |
|---|---|
| `wh_core` | Grundtypen, Fehlerbehandlung ohne Ausnahmen, Dienste-Schnittstellen |
| `wh_gpu` | abstrakte GPU-Schnittstelle, Leser für Shader-Bindungen |
| `wh_gpu_webgpu` | optionales WebGPU-Backend (wgpu-native), läuft in der CI; siehe [GPU-Backend](docs/gpu-backend.md) |
| `wh_graph` | Graph-Modell, Node-Verzeichnis, Parameter und Modulation |
| `wh_values` | CPU-Nodes (Zeit, LFO, Zufall, ...) pro Frame auswerten |
| `wh_input` | DMX-Eingang: Art-Net und sACN empfangen, letzter Stand je Universe (für die DMX-Nodes) |
| `wh_midi` | MIDI-Anbindung: Eingang und Ausgang (RtMidi), letzte Nachrichten, „Lernen“, Belegung für den Live-Modus (Akai APC mini mk1) |
| `wh_audio` | Audio-Eingang: Aufnahme (miniaudio) oder WAV-Datei, FFT, 32-Band-Spektrum, Pegel, Beat und Tempo (für die Audio-Nodes) |
| `wh_geometry` | Geometrie: OBJ- und SVG-Leser, Distanzfeld für 3D-Modelle und Formen (für die Nodes Mesh und SVG Shape) |
| `wh_compiler` | Field-Nodes zu WGSL übersetzen |
| `wh_nodes` | mitgelieferte Nodes |
| `wh_engine` | Renderloop, Readback-Ring, Stages |
| `wh_executor` | Graph pro Frame ausführen: Canvas-Textur und Abtastung an LED-Positionen |
| `wh_mapping` | Fixtures (Matrix, Strip, 3D-Gitter, Punktwolke), Verkabelung, Normalisierung |
| `wh_output` | Farbumrechnung, Patch auf Universen, Art-Net / sACN / DDP, Ausgabe-Thread, UDP |
| `wh_project` | Projektdatei (Text): Layout, Effektgraph, Ausgabe lesen und schreiben |
| `wh_preview` | LED-Vorschau als Bild (CPU) und PNG-Schreiber |
| `wh_i18n` | Sprachen der Oberfläche und Wahl der Startsprache |
| `wh_runtime` | Session und Player: Projekt zu laufender Ausgabe zusammensetzen, Graph/Layout/Parameter bearbeiten, Rückgängig; Prüfbericht |
| `apps/whitehole_studio` | Qt-6-Oberfläche: Vorschau, Parameter, Node-Editor, Layout-Editor, Rückgängig (optional, siehe [Oberfläche](docs/studio.md)) |
| `apps/whitehole_cli` | Konsolen-Runner: `--check`, rendern und senden |
| `apps/whitehole_benchmark` | Benchmark als eigenes Programm: misst, welche Projektionsgröße und LED-Zahl der Rechner flüssig schafft (siehe [Benchmark](docs/benchmark.md)) |

Abhängigkeiten zeigen nur nach unten. Kein Modul außer `apps/whitehole_studio` kennt Qt.

## Bauen und testen

Kurzfassung (Kern ohne GPU und Oberfläche; CMake ≥ 3.25, GCC 13 / Clang 16 / MSVC 2022):

```bash
cmake --preset dev
cmake --build --preset dev --parallel
ctest --test-dir build/dev --output-on-failure
```

Mit GPU und Oberfläche, Windows und alle Fallstricke: **[BUILDING.md](BUILDING.md)**.

## Dokumentation

- [Field-Nodes und Compiler](docs/field-nodes.md)
- [Werte-Graph (CPU-Nodes, Modulation)](docs/value-graph.md)
- [Canvas-Stage](docs/canvas-stage.md)
- [Mapping und Abtast-Pass](docs/mapping.md)
- [Ausgabe (Art-Net, sACN, DDP)](docs/output.md)
- [Änderungen](CHANGELOG.md)
- [Projektdatei und Konsolen-Runner](docs/project-format.md)
- [Bauen und Starten](BUILDING.md)
- [Oberfläche (Qt)](docs/studio.md)
- [MIDI (Controller, Lernen, APC mini)](docs/midi.md)
- [Tutorial](docs/tutorial/de.md) ([English](docs/tutorial/en.md), [Français](docs/tutorial/fr.md), [Español](docs/tutorial/es.md), [Українська](docs/tutorial/uk.md))
- [Beispielprojekte](docs/examples.md)
- [Sprachen und Übersetzen](docs/translating.md)
- [Audio-Eingang (Pegel, Beat, Spektrum)](docs/audio.md)
- [GPU-Backend (WebGPU)](docs/gpu-backend.md)

## Audio-Eingang

Audio-Nodes reagieren auf Musik: Lautstärke, Frequenzbänder, Beat und Tempo, dazu ein Equalizer
(„Audio Bars“) als Effekt. Quelle ist ein Mikrofon bzw. Eingang oder eine WAV-Datei in Schleife. Der
Eingang ist standardmäßig **aus**; einschalten im Studio über *Eingang → Audio* oder mit
`whitehole_cli projekt.whfx --audio-in default` (Gerät) bzw. `--audio-in musik.wav`. Das Beispiel
`examples/audio/audio.whfx` zeigt einen Equalizer mit pulsierendem Hintergrund. Alles Weitere:
[docs/audio.md](docs/audio.md).

## Konventionen

- C++20, keine Ausnahmen im Echtzeitpfad (`Result<T>`), keine Quelldatei über etwa 400 Zeilen.
- Koordinaten: rechtshändig, x nach rechts, **y nach oben**, z zum Betrachter; Farben linear RGBA.
- Jede Quelldatei beginnt mit einem Kommentar, der erklärt, wozu sie da ist.

## Fahrplan

- [x] 1–4: Architektur, Graph, Compiler, Werte-Graph, GPU-Ausführung
- [x] 5: Mapping und Abtast-Pass
- [x] 6: Ausgabe (Art-Net, sACN, DDP; WLED über DDP/Art-Net). Serial, TPM2.net, MQTT, Hyperion folgen später; OSC ist zurückgestellt, MIDI ist umgesetzt (siehe unten)
- [x] DMX-Eingang über Art-Net und sACN (Nodes „DMX Channel“ und „DMX Color“)
- [x] MIDI: Eingang und Ausgang, „Lernen“, Akai APC mini mk1 im Live-Modus (siehe [MIDI](docs/midi.md))
- [ ] 7: Plugins und Skripte
- [x] 8: Oberfläche (Qt 6): Live-Vorschau, Parameterregler, Node-Editor, Layout-Editor, Rückgängig/Wiederholen; Looks und Live-Modus mit Überblendung; Node-Palette per Drag & Drop
- [x] GPU-Backend läuft in der CI auf Software-Vulkan (Linux) und Software-Adapter (Windows); Prüfung auf echter GPU steht aus
- [x] Projektdatei und Konsolen-Runner (`whitehole_cli`)
- [x] Mapping-Import aus CSV und JSON (Punktwolke)
- [ ] Mapping-Import aus SVG, DXF und PNG
- [x] Audio-Eingang: Pegel, Frequenzband, Beat, Tap Tempo und Spektrum-Balken (Menü Eingang → Audio, `--audio-in`), siehe [Audio](docs/audio.md)
- [x] Effekte: Lightning, Particles, Audio Scope und Text/Laufschrift (siehe [Field-Nodes](docs/field-nodes.md))
- [ ] Video-Quellen
- [ ] Raster-Nodes (Blur, Feedback), Dawn-Backend

## Hinweis zur Verifikation

Die CI baut und testet auf Linux (GCC mit ASan/UBSan, Clang) und Windows (MSVC) und lässt die
erzeugten Shader auf einem Software-Vulkan-/Software-Adapter laufen; die Oberfläche wird im
unsichtbaren Fenster bedient (Regler, Node-Editor, Layout-Editor, Rückgängig). **Noch nicht geprüft**
ist der Betrieb auf einer echten GPU, mit echten Controllern im Netz und die Bedienung mit Maus und
Bildschirm. Rückmeldungen dazu sind willkommen.

## Lizenz

WhiteHoleFX steht unter der [GNU General Public License Version 3 (GPL-3.0)](LICENSE) - einer von der OSI
anerkannten Open-Source-Lizenz.

**Kurz gesagt (keine Rechtsberatung, maßgeblich ist der Lizenztext):**

- Kostenlos nutzbar für **jeden Zweck**: privat, im Verein, als DJ oder Lichttechniker auf bezahlten Veranstaltungen,
  in der Firma für die eigene Anlage - auch kommerziell.
- Ändern und weitergeben ist erlaubt, auch kommerziell - bei Weitergabe (verändert oder unverändert) muss der
  Quellcode mitgegeben werden und das Ergebnis ebenfalls unter der GPL-3.0 stehen.
- **Nicht erlaubt:** die Software (auch verändert) als Closed-Source-Produkt weiterzugeben, ohne den Quellcode
  mitzuliefern.

Versionen bis einschließlich 0.21.0 wurden unter der Apache License 2.0 veröffentlicht, Versionen 0.22.0 bis
0.92.0 unter der PolyForm Shield License 1.0.0 - für diese Versionen bleibt es jeweils bei der damals geltenden
Lizenz (siehe [CHANGELOG](CHANGELOG.md)). Hinweise zu Bibliotheken von Dritten (wgpu-native, Qt, Catch2) stehen in
[NOTICE](NOTICE). Beiträge werden, sofern nicht anders vereinbart, unter derselben Lizenz angenommen.
