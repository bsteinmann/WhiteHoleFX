// parameter_file_editor.cpp: Bedienelement für einen Textparameter, dessen Wert der Inhalt einer Datei ist (SVG Shape, Mesh).
//
// Warum es diese Datei gibt: Eine SVG-Datei in einem einzeiligen Textfeld zu zeigen wäre unbrauchbar. Ein Parameter mit
// `fileFilter` bekommt stattdessen einen Knopf „Datei laden …“ und eine Zeile, was gerade eingebettet ist. Der Dateiinhalt
// wird übernommen (nicht der Pfad), damit das Projekt ohne Begleitdateien auf einem anderen Rechner läuft. Eigene Datei,
// weil parameter_editors.cpp sonst über 400 Zeilen wüchse.
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QToolButton>
#include <memory>
#include <string>
#include <variant>

#include "parameter_editors.hpp"
#include "stall_watchdog.hpp"
#include "whitehole/geometry/mesh_io.hpp"
#include "whitehole/geometry/svg_shape.hpp"

namespace whitehole::studio {

namespace {

/// Größte Datei, die eingebettet wird: einfache Formen sind wenige Kilobyte, alles darüber ist eher ein Versehen.
constexpr qint64 kMaxEmbeddedBytes = 2 * 1024 * 1024;

QString describe(const std::string& content, const QString& name) {
    if (content.empty()) {
        return QObject::tr("Keine Datei geladen");
    }
    const QString size = QObject::tr("%1 KB").arg(static_cast<double>(content.size()) / 1024.0, 0, 'f', 1);
    return name.isEmpty() ? QObject::tr("Eingebettet (%1)").arg(size) : QStringLiteral("%1 (%2)").arg(name, size);
}

/// Prüft den Inhalt vor dem Übernehmen, soweit das Format bekannt ist, und bringt ihn in die gespeicherte Form: 3D-Modelle
/// (OBJ, STL auch binär) werden als OBJ-Text übernommen, damit die Projektdatei Text bleibt. Fehler: Grund als Text.
Result<std::string> convert(const std::string& filter, const QString& path, std::string content) {
    if (filter.find(".svg") != std::string::npos) {
        const Result<geometry::SvgShape> shape = geometry::parseSvg(content);
        if (!shape.ok()) {
            return shape.error();
        }
    } else if (filter.find(".obj") != std::string::npos || filter.find(".stl") != std::string::npos) {
        const bool stl = path.endsWith(QStringLiteral(".stl"), Qt::CaseInsensitive);
        const Result<geometry::Mesh> mesh = stl ? geometry::parseStl(content) : geometry::parseObj(content);
        if (!mesh.ok()) {
            return mesh.error();
        }
        return geometry::writeObj(mesh.value());
    }
    return content;
}

}  // namespace

Editor makeFileEditor(const runtime::ParameterInfo& info, const Commit& commit, QWidget* parent) {
    auto* box = new QWidget{parent};
    auto* row = new QHBoxLayout{box};
    row->setContentsMargins(0, 0, 0, 0);
    auto* load = new QPushButton{QObject::tr("Datei laden …"), box};
    auto* label = new QLabel{box};
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* reset = new QToolButton{box};
    reset->setText(QObject::tr("Standard"));
    reset->setToolTip(QObject::tr("Den eingebauten Standardinhalt wiederherstellen."));
    row->addWidget(load);
    row->addWidget(label, 1);
    row->addWidget(reset);
    auto lastName = std::make_shared<QString>();
    const std::string filter = info.fileFilter;
    const graph::ParameterValue fallback = info.defaultValue;

    QObject::connect(load, &QPushButton::clicked, box, [=]() {
        const StallPause pause;  // eigene Nachrichtenschleife des Dialogs ist kein Stillstand (siehe file_dialog_pause_test)
        const QString path = QFileDialog::getOpenFileName(box, QObject::tr("Datei laden"), QString{},
                                                          QString::fromStdString(filter) + QObject::tr(";;Alle Dateien (*)"),
                                                          nullptr, QFileDialog::DontUseNativeDialog);
        if (path.isEmpty()) {
            return;
        }
        QFile file{path};
        if (!file.open(QIODevice::ReadOnly)) {
            QMessageBox::warning(box, QObject::tr("Datei laden"), QObject::tr("Die Datei lässt sich nicht öffnen:\n%1").arg(path));
            return;
        }
        if (file.size() > kMaxEmbeddedBytes) {
            QMessageBox::warning(box, QObject::tr("Datei laden"),
                                 QObject::tr("Die Datei ist zu groß (höchstens %1 MB).").arg(kMaxEmbeddedBytes / (1024 * 1024)));
            return;
        }
        const QByteArray bytes = file.readAll();
        Result<std::string> content = convert(filter, path, std::string{bytes.constData(), static_cast<std::size_t>(bytes.size())});
        if (!content.ok()) {
            QMessageBox::warning(box, QObject::tr("Datei laden"),
                                 QObject::tr("Die Datei wurde nicht übernommen:\n%1").arg(QString::fromStdString(content.error().message)));
            return;
        }
        *lastName = QFileInfo{path}.fileName();
        commit(std::move(content.value()));
    });
    QObject::connect(reset, &QToolButton::clicked, box, [=]() {
        lastName->clear();
        commit(fallback);
    });

    Editor editor;
    editor.widget = box;
    editor.show = [=](const graph::ParameterValue& value) {
        const std::string* text = std::get_if<std::string>(&value);
        const std::string content = text != nullptr ? *text : std::string{};
        const bool isDefault = std::holds_alternative<std::string>(fallback) && std::get<std::string>(fallback) == content;
        label->setText(isDefault ? QObject::tr("Standard") : describe(content, *lastName));
        reset->setEnabled(!isDefault);
    };
    editor.show(info.value);
    return editor;
}

}  // namespace whitehole::studio
