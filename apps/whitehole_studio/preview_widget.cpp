// preview_widget.cpp: Umsetzung zu preview_widget.hpp. Zeichnet das Vorschaubild samt Auswahl- und Bereichsrahmen und meldet Mausereignisse.
#include "preview_widget.hpp"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <QPen>
#include <QResizeEvent>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace whitehole::studio {

namespace {

constexpr qreal kHandle = 5.0;  // halbe Kantenlänge der Eckgriffe

void drawFrame(QPainter& painter, const QRectF& rect, const QColor& color, Qt::PenStyle style, qreal width) {
    QPen pen{color};
    pen.setStyle(style);
    pen.setWidthF(width);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(rect);
}

}  // namespace

PreviewWidget::PreviewWidget(QWidget* parent) : QWidget{parent} {
    setAutoFillBackground(false);
    setFocusPolicy(Qt::ClickFocus);
    setMouseTracking(true);  // hovered() auch ohne gedrückte Taste
}

void PreviewWidget::setImage(const QImage& image) {
    image_ = image;
    update();
}

void PreviewWidget::setMessage(const QString& message) {
    message_ = message;
    if (!message.isEmpty()) {
        image_ = QImage{};  // eine Meldung ersetzt das Bild: sonst bliebe z. B. das zuletzt entfernte Fixture stehen
    }
    update();
}

void PreviewWidget::setOverlay(const PreviewOverlay& overlay) {
    overlay_ = overlay;
    update();
}

void PreviewWidget::setBanner(const QString& banner) {
    banner_ = banner;
    update();
}

void PreviewWidget::paintEvent(QPaintEvent*) {
    QPainter painter{this};
    painter.fillRect(rect(), QColor{14, 14, 18});
    if (!image_.isNull()) {
        // Passt die Größe, wird 1:1 gezeichnet; bei einem kurzen Versatz nach dem Skalieren des
        // Fensters füllt das Bild einfach den Platz, bis das neue eintrifft.
        painter.drawImage(rect(), image_);
    }
    if (view3d_ && paintHook_) {
        paintHook_(painter);
    }
    if (view3d_) {
        painter.setPen(QColor{150, 150, 160});
        painter.drawText(rect().adjusted(12, 8, -12, -8), Qt::AlignBottom | Qt::AlignLeft,
                         tr("3D: ziehen = drehen · Rechtsklick oder Umschalt+Ziehen = verschieben · Rad = Zoom · "
                            "Doppelklick = Zoom zurücksetzen"));
    }
    if (!view3d_ && (!overlay_.gridMinor.isEmpty() || !overlay_.gridMajor.isEmpty())) {
        painter.setPen(QPen{QColor{255, 255, 255, 28}, 1.0});
        painter.drawLines(overlay_.gridMinor.constData(), static_cast<int>(overlay_.gridMinor.size()));
        painter.setPen(QPen{QColor{255, 255, 255, 70}, 1.0});
        painter.drawLines(overlay_.gridMajor.constData(), static_cast<int>(overlay_.gridMajor.size()));
    }
    if (!view3d_ && !overlay_.guides.isEmpty()) {
        painter.setPen(QPen{QColor{255, 80, 220}, 1.5, Qt::DashLine});
        painter.drawLines(overlay_.guides.constData(), static_cast<int>(overlay_.guides.size()));
    }
    if (!view3d_ && overlay_.editingRegion && !overlay_.wall.isEmpty()) {
        drawFrame(painter, overlay_.wall, QColor{140, 140, 150}, Qt::DotLine, 1.0);
    }
    for (const QRectF& rect : view3d_ ? QList<QRectF>{} : overlay_.selected) {
        drawFrame(painter, rect.adjusted(-3, -3, 3, 3), QColor{80, 200, 255}, Qt::DashLine, 1.5);
    }
    if (!view3d_ && !overlay_.region.isEmpty()) {
        drawFrame(painter, overlay_.region, QColor{255, 170, 40}, Qt::SolidLine, 2.0);
        if (overlay_.editingRegion) {
            painter.setBrush(QColor{255, 170, 40});
            for (const QPointF& corner : {overlay_.region.topLeft(), overlay_.region.topRight(),
                                          overlay_.region.bottomLeft(), overlay_.region.bottomRight()}) {
                painter.drawRect(QRectF{corner.x() - kHandle, corner.y() - kHandle, 2 * kHandle, 2 * kHandle});
            }
            const QPointF c = overlay_.region.center();  // Griff zum Verschieben
            painter.drawEllipse(c, kHandle + 1.0, kHandle + 1.0);
        }
    }
    if (!view3d_ && !overlay_.rubberBand.isEmpty()) {
        painter.fillRect(overlay_.rubberBand, QColor{80, 200, 255, 40});
        drawFrame(painter, overlay_.rubberBand, QColor{80, 200, 255}, Qt::SolidLine, 1.0);
    }
    if (!banner_.isEmpty()) {
        QFont font = painter.font();
        font.setBold(true);
        font.setPointSizeF(font.pointSizeF() * 1.3);
        painter.setFont(font);
        const QFontMetrics metrics{font};
        const QRect text = metrics.boundingRect(banner_).adjusted(-12, -6, 12, 6);
        const QRect box{width() - text.width() - 12, 12, text.width(), text.height()};
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor{200, 30, 30});
        painter.drawRoundedRect(box, 6, 6);
        painter.setPen(Qt::white);
        painter.drawText(box, Qt::AlignCenter, banner_);
    }
    if (!message_.isEmpty()) {
        painter.setPen(QColor{200, 200, 205});
        painter.drawText(rect().adjusted(16, 16, -16, -16), Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap,
                         message_);
    }
}

void PreviewWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    Q_EMIT resized(event->size());
}

void PreviewWidget::mousePressEvent(QMouseEvent* event) {
    if (view3d_) {
        setFocus();
        dragButton_ = event->button();
        dragModifiers_ = event->modifiers();
        lastPosition_ = event->position();
        pressPosition_ = event->position();
        if (event->button() == Qt::LeftButton && grabTest_ && grabTest_(event->position())) {
            grabbing_ = true;
            dragButton_ = Qt::NoButton;
            Q_EMIT grabPressed(event->position(), event->modifiers());
        }
        return;
    }
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    setFocus();
    dragging_ = true;
    Q_EMIT mousePressed(event->position(), event->modifiers());
}

void PreviewWidget::mouseMoveEvent(QMouseEvent* event) {
    if (view3d_) {
        if (grabbing_) {
            Q_EMIT grabDragged(event->position(), event->modifiers());
            return;
        }
        if (dragButton_ == Qt::NoButton && grabTest_) {
            Q_EMIT grabHover(event->position());
        }
        if (dragButton_ != Qt::NoButton) {
            const QPointF delta = event->position() - lastPosition_;
            lastPosition_ = event->position();
            if (dragButton_ == Qt::LeftButton && !dragModifiers_.testFlag(Qt::ShiftModifier)) {
                orbitBy(delta.x(), delta.y());
            } else {
                panBy(delta.x(), delta.y());
            }
        }
        return;
    }
    if (dragging_) {
        // Auch außerhalb des Widgets weiterverfolgen, aber im Bild halten.
        const QPointF p{std::clamp(event->position().x(), 0.0, static_cast<qreal>(width())),
                        std::clamp(event->position().y(), 0.0, static_cast<qreal>(height()))};
        Q_EMIT mouseDragged(p);
        return;
    }
    Q_EMIT hovered(event->position());
}

void PreviewWidget::leaveEvent(QEvent* event) {
    QWidget::leaveEvent(event);
    Q_EMIT hoverEnded();
}

void PreviewWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (view3d_) {
        if (grabbing_ && event->button() == Qt::LeftButton) {
            grabbing_ = false;
            Q_EMIT grabReleased(event->position());
            return;
        }
        const bool click = dragButton_ == Qt::LeftButton && !dragModifiers_.testFlag(Qt::ShiftModifier) &&
                           (event->position() - pressPosition_).manhattanLength() < 4.0;
        dragButton_ = Qt::NoButton;
        if (click) {
            Q_EMIT clicked(event->position());
        }
        return;
    }
    if (event->button() == Qt::LeftButton && dragging_) {
        dragging_ = false;
        const QPointF p{std::clamp(event->position().x(), 0.0, static_cast<qreal>(width())),
                        std::clamp(event->position().y(), 0.0, static_cast<qreal>(height()))};
        Q_EMIT mouseReleased(p);
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void PreviewWidget::keyPressEvent(QKeyEvent* event) {
    if (view3d_) {
        constexpr double kStep = 5.0 / 0.4;  // 5 Grad, in Pixeln der Maus-Drehung ausgedrückt
        switch (event->key()) {
            case Qt::Key_Left: orbitBy(-kStep, 0.0); return;  // wie Ziehen nach links
            case Qt::Key_Right: orbitBy(kStep, 0.0); return;
            case Qt::Key_Up: orbitBy(0.0, -kStep); return;
            case Qt::Key_Down: orbitBy(0.0, kStep); return;
            default: QWidget::keyPressEvent(event); return;
        }
    }
    int dx = 0;
    int dy = 0;
    switch (event->key()) {
        case Qt::Key_Left: dx = -1; break;
        case Qt::Key_Right: dx = 1; break;
        case Qt::Key_Up: dy = 1; break;
        case Qt::Key_Down: dy = -1; break;
        default: QWidget::keyPressEvent(event); return;
    }
    Q_EMIT nudged(dx, dy, event->modifiers());
}

}  // namespace whitehole::studio

namespace whitehole::studio {

namespace {
constexpr double kDegreesPerPixel = 0.4;
}

void PreviewWidget::setView3d(bool on) {
    view3d_ = on;
    dragging_ = false;
    dragButton_ = Qt::NoButton;
    update();
}

void PreviewWidget::setGrabTest(std::function<bool(QPointF)> test) {
    grabTest_ = std::move(test);
    grabbing_ = false;
}

void PreviewWidget::setPaintHook(std::function<void(QPainter&)> hook) {
    paintHook_ = std::move(hook);
    update();
}

void PreviewWidget::setCamera(const preview::Camera3d& camera) {
    camera_ = camera;
    update();
}

void PreviewWidget::orbitBy(double dxPixels, double dyPixels) {
    // Nach rechts ziehen dreht die Installation nach rechts, die Kamera wandert also nach links;
    // nach unten ziehen hebt die Kamera.
    camera_ = preview::orbited(camera_, static_cast<float>(-dxPixels * kDegreesPerPixel),
                               static_cast<float>(dyPixels * kDegreesPerPixel));
    camera_.perspective = true;  // eine frei gedrehte Ansicht ist keine maßhaltige Seitenansicht mehr
    Q_EMIT cameraChanged(camera_);
}

void PreviewWidget::panBy(double dxPixels, double dyPixels) {
    const double side = std::max(1, std::min(width(), height()));
    camera_ = preview::panned(camera_, static_cast<float>(dxPixels / side), static_cast<float>(-dyPixels / side));
    Q_EMIT cameraChanged(camera_);
}

void PreviewWidget::zoomBy(double factor) {
    camera_ = preview::zoomed(camera_, static_cast<float>(factor));
    Q_EMIT cameraChanged(camera_);
}

void PreviewWidget::resetZoomAndPan() {
    camera_.zoom = 1.0F;
    camera_.panX = 0.0F;
    camera_.panY = 0.0F;
    Q_EMIT cameraChanged(camera_);
}

void PreviewWidget::wheelEvent(QWheelEvent* event) {
    if (!view3d_) {
        QWidget::wheelEvent(event);
        return;
    }
    zoomBy(std::pow(1.15, static_cast<double>(event->angleDelta().y()) / 120.0));
    event->accept();
}

void PreviewWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (view3d_) {
        resetZoomAndPan();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

}  // namespace whitehole::studio
