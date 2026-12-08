// key_learn_button.hpp: Knopf "Lernen" für eine Taste der Computer-Tastatur (GO und GO − der Cuelist).
//
// Warum es das gibt: MIDI und DMX lernen über Ereignisse der Geräte (live_learn.hpp); die dritte Quelle der Cuelist-Bedienung
// ist die Tastatur des Rechners. Der Knopf wartet auf die nächste Taste (samt Strg/Umschalt/Alt) und meldet sie als
// QKeySequence; Esc bricht ab, ein Klick daneben auch. Während er wartet, sperrt er die Tastenkürzel des Programms
// (ShortcutOverride), sonst löste die gelernte Taste auch ihre alte Funktion aus.
#pragma once

#include <QKeySequence>
#include <QPushButton>

class QEvent;
class QFocusEvent;
class QKeyEvent;

namespace whitehole::studio {

class KeyLearnButton : public QPushButton {
    Q_OBJECT

public:
    explicit KeyLearnButton(QWidget* parent = nullptr);

    [[nodiscard]] bool waiting() const noexcept { return waiting_; }
    /// Beginnt bzw. beendet das Warten (der Klick auf den Knopf tut dasselbe).
    void setWaiting(bool on);

Q_SIGNALS:
    void keyLearned(const QKeySequence& key);

protected:
    bool event(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    bool waiting_{false};
};

}  // namespace whitehole::studio
