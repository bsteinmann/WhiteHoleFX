// look_thumbnail.cpp: das gespeicherte Vorschaubild eines Looks als Qt-Bild (siehe look_thumbnail.hpp).
#include "look_thumbnail.hpp"

#include <QPixmap>

#include <cstddef>

namespace whitehole::studio {

QImage lookThumbnailImage(const project::LookThumbnail& thumbnail) {
    const std::size_t expected = static_cast<std::size_t>(thumbnail.width) * thumbnail.height * 3;
    if (thumbnail.width == 0 || thumbnail.height == 0 || thumbnail.rgb.size() < expected) {
        return {};
    }
    const QImage view{thumbnail.rgb.data(), static_cast<int>(thumbnail.width), static_cast<int>(thumbnail.height),
                      static_cast<int>(thumbnail.width) * 3, QImage::Format_RGB888};
    return view.copy();  // das Bild liegt nur im Speicher des Looks: eigene Kopie, bevor der Look sich ändern kann
}

QIcon lookThumbnailIcon(const project::LookThumbnail& thumbnail) {
    const QImage image = lookThumbnailImage(thumbnail);
    return image.isNull() ? QIcon{} : QIcon{QPixmap::fromImage(image)};
}

}  // namespace whitehole::studio
