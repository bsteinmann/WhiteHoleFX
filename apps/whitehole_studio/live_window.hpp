// live_window.hpp: das eigene Fenster für den Live-Betrieb.
//
// Warum es das gibt: Das Live-Panel (Raster, Master, Blackout) soll auf einen zweiten Bildschirm wandern können, während das
// Hauptfenster Menü und Editor behält. Oben zeigt das Fenster ein Bild der Ausgabe (das Hauptfenster zeigt dann den Effekt im
// Editor, die Werkbank des Players); das Bild liefert das MainWindow in jedem Frame (showImage). Sonst hält das Fenster nur
// das Panel; Öffnen, Schließen und Aufräumen steuert das MainWindow (main_window_live_window.cpp). Schließen (Fensterkreuz oder F9) fragt das MainWindow nur an, statt das Fenster
// selbst zu schließen, damit der Player den Live-Betrieb ordentlich beendet.
// Entwurf: docs/entwurf-live-fenster.md.
#pragma once

#include <QWidget>

class QImage;
class QLabel;

class QCloseEvent;

namespace whitehole::studio {

class LiveWindow final : public QWidget {
    Q_OBJECT

public:
    explicit LiveWindow(QWidget* parent = nullptr);

    /// Setzt das Panel ein (nimmt es aus seinem bisherigen Elternteil, etwa dem Dock).
    void adopt(QWidget* panel);
    /// Größe, in der das Bild der Ausgabe erscheint (für die Größe des gerechneten Bildes).
    [[nodiscard]] QSize previewSize() const;
    void showImage(const QImage& image);
    void showMessage(const QString& text);

Q_SIGNALS:
    /// Der Nutzer will das Fenster schließen (Kreuz oder F9).
    void closeRequested();

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    QLabel* preview_{nullptr};
};

}  // namespace whitehole::studio
