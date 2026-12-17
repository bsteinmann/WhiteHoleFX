// output_page.cpp: Umsetzung zu output_page.hpp.
#include "output_page.hpp"

#include <QLabel>
#include <QScrollArea>
#include <QShowEvent>
#include <QSplitter>
#include <QVBoxLayout>

#include "dmx_patch_table.hpp"
#include "output_form.hpp"
#include "patch_table.hpp"

namespace whitehole::studio {

OutputPage::OutputPage(runtime::Player& player, QWidget* parent)
    : QWidget{parent},
      form_{new OutputForm{player}},
      patches_{new PatchTable{player}},
      dmxPatches_{new DmxPatchTable{player}} {
    auto* split = new QSplitter{Qt::Vertical, this};
    auto* outer = new QVBoxLayout{this};
    outer->setContentsMargins(6, 6, 6, 6);
    outer->addWidget(split);
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setWidget(form_);
    split->addWidget(scroll);
    // Patch-Tabelle mit Warnzeile darüber (Überschneidungen sind erlaubt, werden aber gemeldet)
    auto* patchBox = new QWidget;
    auto* patchLayout = new QVBoxLayout{patchBox};
    patchLayout->setContentsMargins(0, 0, 0, 0);
    warning_ = new QLabel;
    warning_->setWordWrap(true);
    warning_->setStyleSheet(QStringLiteral("QLabel { background: rgba(200,60,60,70); border: 1px solid #c83c3c; padding: 4px; }"));
    warning_->hide();
    patchLayout->addWidget(warning_);
    patchLayout->addWidget(patches_);
    split->addWidget(patchBox);
    split->addWidget(dmxPatches_);
    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 1);
    split->setStretchFactor(2, 1);
    split->setSizes({260, 420, 160});

    const auto forwardEdit = [this]() {
        const bool was = editing_;
        editing_ = true;
        Q_EMIT edited();
        editing_ = was;
    };
    connect(form_, &OutputForm::edited, this, [this, forwardEdit]() {
        forwardEdit();
        patches_->rebuild();     // ein Ziel kam hinzu oder fiel weg: Zielnummern in der Tabelle bleiben gültig
        dmxPatches_->rebuild();  // dito für die Controller-Auswahl im DMX-Kanal-Pool
    });
    connect(patches_, &PatchTable::conflictsChanged, this, [this](const QString& text) {
        warning_->setText(text.isEmpty() ? QString{} : tr("Achtung, Patch überschneidet sich:\n%1").arg(text));
        warning_->setVisible(!text.isEmpty());
    });
    connect(patches_, &PatchTable::edited, this, forwardEdit);
    connect(dmxPatches_, &DmxPatchTable::edited, this, forwardEdit);
    connect(form_, &OutputForm::failed, this, &OutputPage::failed);
    connect(form_, &OutputForm::notice, this, &OutputPage::notice);
    connect(patches_, &PatchTable::failed, this, &OutputPage::failed);
    connect(dmxPatches_, &DmxPatchTable::failed, this, &OutputPage::failed);
    rebuild();
}

void OutputPage::rebuild() {
    if (editing_) {
        return;
    }
    dirty_ = false;
    form_->rebuild();
    patches_->rebuild();
    dmxPatches_->rebuild();
}

void OutputPage::refresh() {
    if (isVisible()) {
        rebuild();
    } else {
        dirty_ = true;
    }
}

void OutputPage::selectFixture(mapping::FixtureId id) { patches_->selectFixture(id); }

void OutputPage::selectPoolChannel(std::uint16_t poolChannel) { dmxPatches_->selectPoolChannel(poolChannel); }

void OutputPage::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    if (dirty_) {
        rebuild();
    }
}

QString OutputPage::exercise() {
    rebuild();
    if (const QString note = form_->exercise(); !note.isEmpty()) {
        return note;
    }
    if (const QString note = patches_->exercise(); !note.isEmpty()) {
        return note;
    }
    return dmxPatches_->exercise();
}

}  // namespace whitehole::studio
