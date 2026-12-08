// look_thumbnail.hpp: das gespeicherte Vorschaubild eines Looks als Qt-Bild.
//
// Warum es das gibt: Das Live-Raster (Look-Knöpfe), die Cuelist (Mini-Bild je Cue) und das Cuelist-Fenster (Bild des nächsten
// Cues, solange das Vorladen noch nichts Lebendes liefert) zeigen dasselbe kleine Standbild. Die Umrechnung von den rohen
// RGB-Bytes im Projekt in ein Qt-Bild steht deshalb an einer Stelle, statt in jedem Panel noch einmal.
#pragma once

#include <QIcon>
#include <QImage>

#include "whitehole/project/project.hpp"

namespace whitehole::studio {

/// Das Bild mit eigenem Speicher (die Rohdaten gehören dem Look und können sich ändern); leer, wenn die Maße nicht passen.
[[nodiscard]] QImage lookThumbnailImage(const project::LookThumbnail& thumbnail);
/// Dasselbe als Symbol für Tabellen und Knöpfe; leer, wenn kein Bild da ist.
[[nodiscard]] QIcon lookThumbnailIcon(const project::LookThumbnail& thumbnail);

}  // namespace whitehole::studio
