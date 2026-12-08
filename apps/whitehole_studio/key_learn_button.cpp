// key_learn_button.cpp: Umsetzung zu key_learn_button.hpp.
#include "key_learn_button.hpp"

#include <QEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QSignalBlocker>

namespace whitehole::studio {

KeyLearnButton::KeyLearnButton(QWidget* parent) : QPushButton{tr("Lernen"), parent} {
    setCheckable(true);
    setToolTip(tr("Wartet auf die nächste Taste der Tastatur (Esc bricht ab)."));
    connect(this, &QPushButton::toggled, this, [this](bool on) { setWaiting(on); });
}

void KeyLearnButton::setWaiting(bool on) {
    if (waiting_ == on) {
        return;
    }
    waiting_ = on;
    setText(on ? tr("Taste drücken …") : tr("Lernen"));
    if (isChecked() != on) {
        const QSignalBlocker block{this};
        setChecked(on);
    }
    if (on) {
        setFocus(Qt::OtherFocusReason);
    }
}

bool KeyLearnButton::event(QEvent* event) {
    if (waiting_ && event->type() == QEvent::ShortcutOverride) {
        event->accept();  // die Taste gehört dem Knopf, kein Kürzel darf sie vorher nehmen
        return true;
    }
    return QPushButton::event(event);
}

void KeyLearnButton::keyPressEvent(QKeyEvent* event) {
    if (!waiting_) {
        QPushButton::keyPressEvent(event);
        return;
    }
    switch (event->key()) {
        case Qt::Key_Shift:
        case Qt::Key_Control:
        case Qt::Key_Alt:
        case Qt::Key_AltGr:
        case Qt::Key_Meta:
        case Qt::Key_unknown:
            return;  // nur ein Umschalter gedrückt: auf die eigentliche Taste warten
        case Qt::Key_Escape:
            setWaiting(false);
            return;
        default:
            break;
    }
    const QKeySequence key{event->keyCombination()};
    setWaiting(false);
    Q_EMIT keyLearned(key);
}

void KeyLearnButton::focusOutEvent(QFocusEvent* event) {
    setWaiting(false);
    QPushButton::focusOutEvent(event);
}

}  // namespace whitehole::studio
