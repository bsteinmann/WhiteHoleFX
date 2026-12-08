// cue_panel.cpp: die Cuelist im Fenster (siehe cue_panel.hpp).
#include "cue_panel.hpp"

#include <QAbstractItemView>
#include <QAction>
#include <QBrush>
#include <QColor>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QSignalBlocker>
#include <QShortcut>
#include <QSlider>
#include <QtAlgorithms>
#include <QTableWidget>
#include <QTimer>
#include <QVariant>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include "cue_dialog.hpp"
#include "look_thumbnail.hpp"

namespace whitehole::studio {

namespace {

constexpr int kColumns = 7;
constexpr int kTriggerColumn = 3;
constexpr int kFaderSteps = 1000;
// Mini-Vorschau des Looks in der Look-Spalte (Schritt 6): dasselbe Standbild wie auf dem Look-Knopf im Live-Fenster
constexpr QSize kThumbnailSize{64, 36};
constexpr int kRowHeight = 42;

QString fromStd(const std::string& text) { return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())); }

QString secondsText(double seconds) { return QStringLiteral("%1 s").arg(seconds, 0, 'g', 4); }

QString triggerText(const project::Cue& cue) {
    switch (cue.trigger) {
        case project::CueTrigger::Go: return QObject::tr("GO");
        case project::CueTrigger::Time: return QObject::tr("Zeit: %1 nach dem vorigen").arg(secondsText(cue.time));
        case project::CueTrigger::Key: return QObject::tr("Taste %1").arg(fromStd(cue.key));
        case project::CueTrigger::Dmx:
            return QObject::tr("DMX %1 U%2 K%3 ab %4")
                .arg(cue.dmxProtocol == project::CueDmxProtocol::Sacn ? QObject::tr("sACN") : QObject::tr("Art-Net"))
                .arg(cue.dmxUniverse)
                .arg(cue.dmxChannel)
                .arg(cue.dmxThreshold);
        case project::CueTrigger::Audio: return QObject::tr("Audio-Beat");
    }
    return {};
}

}  // namespace

CuePanel::CuePanel(runtime::Player& player, QWidget* parent) : QWidget{parent}, player_{player} {
    auto* column = new QVBoxLayout{this};
    table_ = new CueTable{0, kColumns, this};
    table_->setHorizontalHeaderLabels({tr("Nr."), tr("Name"), tr("Look"), tr("Auslöser"), tr("Delay"), tr("Fade"), tr("Notiz")});
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    // Ein Klick öffnet den Editor des Feldes (Name, Look, Delay, Fade, Notiz); die Nummernspalte ist der Griff zum Ziehen.
    table_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    table_->setItemDelegate(new CueCellDelegate{
        [this]() {
            QStringList names;
            for (const project::Look& look : player_.looks()) {
                names << fromStd(look.name);
            }
            return names;
        },
        table_});
    table_->setContextMenuPolicy(Qt::CustomContextMenu);
    table_->verticalHeader()->hide();
    table_->verticalHeader()->setDefaultSectionSize(kRowHeight);  // Platz für das Mini-Bild
    table_->setIconSize(kThumbnailSize);
    table_->horizontalHeader()->setStretchLastSection(true);
    column->addWidget(table_, 1);

    auto* row = new QHBoxLayout;
    addButton_ = new QPushButton{tr("Cue +"), this};
    removeButton_ = new QPushButton{tr("Cue −"), this};
    nextButton_ = new QPushButton{tr("Als Nächsten"), this};
    nextButton_->setToolTip(tr("Gewählten Cue als nächsten vormerken: GO löst ihn aus, der laufende Cue bleibt (Rechtsklick geht auch)"));
    backButton_ = new QPushButton{tr("GO −"), this};
    backButton_->setToolTip(tr("Einen Cue zurück"));
    editButton_ = new QPushButton{tr("Bearbeiten …"), this};
    upButton_ = new QPushButton{QStringLiteral("↑"), this};
    downButton_ = new QPushButton{QStringLiteral("↓"), this};
    startButton_ = new QPushButton{tr("Start"), this};
    startButton_->setCheckable(true);
    startButton_->setToolTip(tr("Cuelist starten: wechselt in den Live-Modus und zeigt Cue 1"));
    goButton_ = new QPushButton{tr("GO"), this};
    goButton_->setToolTip(tr("Nächsten Cue auslösen"));
    for (QPushButton* b : {addButton_, removeButton_, editButton_, upButton_, downButton_}) {
        row->addWidget(b);
    }
    row->addStretch(1);
    row->addWidget(nextButton_);
    row->addWidget(startButton_);
    row->addWidget(backButton_);
    row->addWidget(goButton_);
    column->addLayout(row);

    // Pult-Fader: von 0 auf 100 % blendet er von Hand zum nächsten Cue; danach erst zurück auf 0 (Player::cueFader).
    auto* faderRow = new QHBoxLayout;
    faderLabel_ = new QLabel{tr("Fader"), this};
    fader_ = new QSlider{Qt::Horizontal, this};
    fader_->setRange(0, kFaderSteps);
    fader_->setToolTip(tr("Von Hand zum nächsten Cue überblenden: bei 100 % ist er aktuell, für den folgenden Cue zurück auf 0. "
                          "GO während der Überblendung blendet mit der Fadezeit des Cues zu Ende."));
    faderRow->addWidget(faderLabel_);
    faderRow->addWidget(fader_, 1);
    column->addLayout(faderRow);
    connect(fader_, &QSlider::valueChanged, this, [this](int value) {
        if (const Result<void> r = player_.cueFader(static_cast<double>(value) / kFaderSteps); !r.ok()) {
            Q_EMIT failed(fromStd(r.error().message));
        }
        refresh();
    });

    connect(addButton_, &QPushButton::clicked, this, [this]() { addCue(); });
    connect(removeButton_, &QPushButton::clicked, this, [this]() { removeSelected(); });
    connect(editButton_, &QPushButton::clicked, this, [this]() { editRow(selectedRow()); });
    connect(upButton_, &QPushButton::clicked, this, [this]() { moveSelected(-1); });
    connect(downButton_, &QPushButton::clicked, this, [this]() { moveSelected(1); });
    connect(goButton_, &QPushButton::clicked, this, [this]() { player_.cueGo(); });
    connect(startButton_, &QPushButton::clicked, this, [this](bool on) {
        if (on) {
            Q_EMIT startRequested();
        } else {
            Q_EMIT stopRequested();
        }
    });
    connect(nextButton_, &QPushButton::clicked, this, [this]() { setNextSelected(); });
    connect(backButton_, &QPushButton::clicked, this, [this]() { goBack(); });
    connect(table_, &CueTable::rowMoveRequested, this, [this](int from, int to) { moveRow(from, to); });
    // Der Auslöser hat mehrere Felder und bekommt deshalb seinen Dialog.
    connect(table_, &QTableWidget::cellClicked, this, [this](int clicked, int clickedColumn) {
        if (clickedColumn == kTriggerColumn) {
            editRow(clicked);
        } else if (clickedColumn != 0) {
            if (QTableWidgetItem* cell = table_->item(clicked, clickedColumn)) {
                table_->editItem(cell);  // ein Klick genügt; die Nummernspalte bleibt zum Ziehen frei
            }
        }
    });
    connect(table_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
        if (item == nullptr) {
            return;
        }
        const int cellRow = item->row();
        const int cellColumn = item->column();
        const QVariant value = (cellColumn == CueCellDelegate::kDelayColumn || cellColumn == CueCellDelegate::kFadeColumn)
                                   ? item->data(Qt::UserRole)
                                   : QVariant{item->text()};
        // Erst nach dem Editor umbauen: Die Tabelle würde sonst unter ihm neu aufgebaut.
        QTimer::singleShot(0, this, [this, cellRow, cellColumn, value]() {
            if (!editCell(cellRow, cellColumn, value)) {
                rebuild();
            }
        });
    });
    connect(table_, &QTableWidget::customContextMenuRequested, this, [this](const QPoint& at) {
        const int clicked = table_->rowAt(at.y());
        if (clicked < 0) {
            return;
        }
        table_->selectRow(clicked);
        QMenu menu{this};
        QAction* next = menu.addAction(tr("Als nächsten Cue setzen"));
        next->setEnabled(player_.cuesRunning());
        connect(next, &QAction::triggered, this, [this]() { setNextSelected(); });
        QAction* edit = menu.addAction(tr("Auslöser bearbeiten …"));
        connect(edit, &QAction::triggered, this, [this]() { editRow(selectedRow()); });
        menu.exec(table_->viewport()->mapToGlobal(at));
    });
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this]() { updateButtons(); });
    rebuild();
}

int CuePanel::cueCount() const { return table_->rowCount(); }

int CuePanel::selectedRow() const {
    const auto rows = table_->selectionModel()->selectedRows();
    return rows.isEmpty() ? -1 : rows.first().row();
}

void CuePanel::rebuild() {
    const std::vector<project::Cue>& cues = player_.cues();
    const QSignalBlocker block{table_};  // das Füllen ist keine Bearbeitung durch den Nutzer
    table_->setRowCount(static_cast<int>(cues.size()));
    for (std::size_t i = 0; i < cues.size(); ++i) {
        const project::Cue& cue = cues[i];
        const QStringList cells{QString::number(i + 1), fromStd(cue.name),
                                cue.look.empty() ? tr("(Schwarz)") : fromStd(cue.look), triggerText(cue),
                                secondsText(cue.delay), secondsText(cue.fade),
                                fromStd(cue.note).simplified()};
        for (int c = 0; c < kColumns; ++c) {
            auto* item = new QTableWidgetItem{cells[c]};
            if (c == 0 || c == kTriggerColumn) {
                item->setFlags(item->flags() & ~Qt::ItemIsEditable);  // Nummer = Ziehgriff, Auslöser = Dialog
            }
            if (c == CueCellDelegate::kLookColumn) {
                item->setIcon(thumbnailOf(static_cast<int>(i)));
            }
            if (c == CueCellDelegate::kDelayColumn) {
                item->setData(Qt::UserRole, cue.delay);
            } else if (c == CueCellDelegate::kFadeColumn) {
                item->setData(Qt::UserRole, cue.fade);
            }
            table_->setItem(static_cast<int>(i), c, item);
        }
    }
    table_->resizeColumnsToContents();
    lastCurrent_ = lastNext_ = lastPending_ = lastManual_ = -2;  // Farben beim nächsten refresh() neu setzen
    shortcutsActive_ = !player_.cuesRunning();     // Tasten-Cues können sich geändert haben: Kürzel neu anlegen
    updateButtons();
    refresh();
}

QIcon CuePanel::thumbnailOf(int row) const {
    const project::LookThumbnail* thumbnail = player_.cueThumbnail(row);  // Schwarz und unbekannte Looks haben keins
    return thumbnail != nullptr ? lookThumbnailIcon(*thumbnail) : QIcon{};
}

void CuePanel::refreshThumbnails() {
    // Ein Look wurde gespeichert, überschrieben oder gelöscht: die Bilder in der Liste nachziehen, ohne sie neu aufzubauen
    const QSignalBlocker block{table_};  // ein neues Bild ist keine Bearbeitung der Zelle (itemChanged würde sie zurückschreiben)
    for (int r = 0; r < table_->rowCount(); ++r) {
        if (QTableWidgetItem* item = table_->item(r, CueCellDelegate::kLookColumn)) {
            item->setIcon(thumbnailOf(r));
        }
    }
}

bool CuePanel::hasThumbnail(int row) const {
    const QTableWidgetItem* item = table_->item(row, CueCellDelegate::kLookColumn);
    return item != nullptr && !item->icon().isNull();
}

void CuePanel::updateButtons() {
    const bool running = player_.cuesRunning();
    const bool hasRow = selectedRow() >= 0;
    // Die Liste lässt sich auch im Ablauf bearbeiten; geändert wird immer der Cue selbst, nicht "was gerade läuft".
    addButton_->setEnabled(true);
    removeButton_->setEnabled(hasRow);
    editButton_->setEnabled(hasRow);
    upButton_->setEnabled(hasRow);
    downButton_->setEnabled(hasRow);
    nextButton_->setEnabled(running && hasRow);
    backButton_->setEnabled(running);
    goButton_->setEnabled(running);
    startButton_->setEnabled(running || !player_.cues().empty());
    const QSignalBlocker block{startButton_};
    startButton_->setChecked(running);
    startButton_->setText(running ? tr("Stopp") : tr("Start"));
}

void CuePanel::setFaderPosition(double position) {
    fader_->setValue(static_cast<int>(std::lround(std::clamp(position, 0.0, 1.0) * kFaderSteps)));
}

double CuePanel::faderValue() const { return static_cast<double>(fader_->value()) / kFaderSteps; }

void CuePanel::setKeyHints(const QString& goKey, const QString& backKey) {
    const QString go = QKeySequence{goKey, QKeySequence::PortableText}.toString(QKeySequence::NativeText);
    const QString back = QKeySequence{backKey, QKeySequence::PortableText}.toString(QKeySequence::NativeText);
    goButton_->setToolTip(go.isEmpty() ? tr("Nächsten Cue auslösen") : tr("Nächsten Cue auslösen (%1)").arg(go));
    backButton_->setToolTip(back.isEmpty() ? tr("Einen Cue zurück") : tr("Einen Cue zurück (%1)").arg(back));
}

void CuePanel::refresh() {
    syncShortcuts();
    // Ein Regler am MIDI-Controller oder DMX-Kanal stellt den Fader im Player; der Schieber folgt ihm (ohne ihn zurückzumelden).
    if (const int wanted = static_cast<int>(std::lround(player_.cueFaderPosition() * kFaderSteps));
        wanted != fader_->value() && !fader_->isSliderDown()) {
        const QSignalBlocker block{fader_};
        fader_->setValue(wanted);
    }
    if (const bool latched = player_.cueFaderLatched(); latched != faderLatchedShown_) {
        faderLatchedShown_ = latched;
        faderLabel_->setText(latched ? tr("Fader ↓ 0") : tr("Fader"));  // erst zurück auf 0, dann blendet er wieder
    }
    const runtime::CueRunnerStatus s = player_.cueStatus();
    if (s.current == lastCurrent_ && s.next == lastNext_ && s.pending == lastPending_ && s.manual == lastManual_ &&
        s.running == (startButton_->isChecked())) {
        return;
    }
    lastCurrent_ = s.current;
    lastNext_ = s.next;
    lastPending_ = s.pending;
    lastManual_ = s.manual;
    const QBrush none{Qt::NoBrush};
    const QBrush running{QColor{46, 160, 67, 110}};
    const QBrush next{QColor{230, 140, 30, 110}};
    const QBrush waiting{QColor{220, 200, 40, 130}};
    for (int r = 0; r < table_->rowCount(); ++r) {
        // Wird von Hand geblendet, ist das Ziel des Faders "wartend" (gelb) wie ein Cue im Delay.
        const QBrush& brush = !s.running                       ? none
                              : r == s.pending || r == s.manual ? waiting
                              : r == s.current                  ? running
                              : r == s.next                     ? next
                                                                : none;
        for (int c = 0; c < kColumns; ++c) {
            if (QTableWidgetItem* item = table_->item(r, c)) {
                item->setBackground(brush);
            }
        }
    }
    updateButtons();
}

void CuePanel::syncShortcuts() {
    const bool running = player_.cuesRunning();
    if (running == shortcutsActive_) {
        return;
    }
    shortcutsActive_ = running;
    qDeleteAll(shortcuts_);
    shortcuts_.clear();
    if (!running) {
        return;
    }
    for (const project::Cue& cue : player_.cues()) {
        if (cue.trigger != project::CueTrigger::Key || cue.key.empty()) {
            continue;
        }
        const QString text = fromStd(cue.key);
        // Eltern ist das Panel (nicht das Fenster): So räumt Qt beim Beenden genau einmal auf.
        auto* shortcut = new QShortcut{QKeySequence{text, QKeySequence::PortableText}, this};
        shortcut->setContext(Qt::ApplicationShortcut);
        connect(shortcut, &QShortcut::activated, this, [this, key = cue.key]() { player_.cueKey(key); });
        shortcuts_.push_back(shortcut);
    }
}

}  // namespace whitehole::studio
