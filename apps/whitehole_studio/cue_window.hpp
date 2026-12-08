// cue_window.hpp: das eigene Fenster der Cuelist.
//
// Warum es das gibt: Wer eine Show fährt, will beim Drücken von GO sehen, was gerade rausgeht und was als Nächstes kommt, und
// dazu die Liste mit allen Cues vor sich haben (Cuelist-Schritt 5, docs/entwurf-cuelist.md). Das Fenster zeigt oben links die
// Ausgabe, daneben das Bild des nächsten Cues (lebendig, solange der Player ihn vorgeladen hat, sonst als Standbild) und
// darunter die Tabelle der Cues. Es hält nur Bilder und das Panel; welche Bilder es sind, rechnet das MainWindow in jedem Frame
// (main_window_cue_window.cpp). Wie beim Live-Fenster fragt das Kreuz nur an, das MainWindow schließt selbst und gibt das Panel
// dabei an sein Dock zurück.
#pragma once

#include <QKeySequence>
#include <QWidget>

class QCloseEvent;
class QImage;
class QLabel;
class QShortcut;

namespace whitehole::studio {

class CueWindow final : public QWidget {
    Q_OBJECT

public:
    explicit CueWindow(QWidget* parent = nullptr);

    /// Setzt die Cuelist-Tabelle ein (nimmt sie aus ihrem bisherigen Elternteil, etwa dem Dock).
    void adopt(QWidget* panel);
    /// Größe, in der ein Bild erscheint (für die Größe der gerechneten Bilder; beide sind gleich groß).
    [[nodiscard]] QSize previewSize() const;

    /// Bild der Ausgabe (so groß wie previewSize) oder, wenn nichts zu rechnen ist, ein Hinweis.
    void showOutput(const QImage& image);
    void showOutputMessage(const QString& text);
    /// Bild des nächsten Cues samt Überschrift. Ein Standbild (etwa das Vorschaubild des Looks) wird eingepasst.
    void showNext(const QImage& image, const QString& caption);
    void showNextStill(const QImage& still, const QString& caption);
    void showNextMessage(const QString& text, const QString& caption);

    /// Tasten für GO und GO − (Tastenkürzel im PortableText, leer = keine). Die Kürzel des Live-Panels gelten nur im
    /// Hauptfenster; ohne diese beiden täte die GO-Taste nichts, solange dieses Fenster den Fokus hat.
    void setKeys(const QString& goKey, const QString& backKey);
    [[nodiscard]] QKeySequence goKey() const;
    [[nodiscard]] QKeySequence backKey() const;

Q_SIGNALS:
    /// Der Nutzer will das Fenster schließen (Kreuz).
    void closeRequested();
    void goRequested();
    void backRequested();

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    QLabel* output_{nullptr};
    QLabel* next_{nullptr};
    QLabel* nextCaption_{nullptr};
    QShortcut* go_{nullptr};
    QShortcut* back_{nullptr};
};

}  // namespace whitehole::studio
