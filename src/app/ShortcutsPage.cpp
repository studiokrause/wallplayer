#include "app/ShortcutsPage.h"

#include <QGridLayout>
#include <QGroupBox>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "app/Shortcuts.h"
#include "core/Lang.h"

ShortcutsPage::ShortcutsPage(AppCore* core, QWidget* parent) : QWidget(parent), core_(core) {
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(8);

    auto* page = new QWidget;
    auto* list = new QVBoxLayout(page);
    list->setContentsMargins(14, 8, 14, 8);
    list->setSpacing(6);
    for (const Shortcuts::Section& section : Shortcuts::sections()) {
        auto* box = new QGroupBox(T(section.title));
        auto* grid = new QGridLayout(box);
        grid->setContentsMargins(10, 4, 10, 8);
        grid->setHorizontalSpacing(6);
        grid->setVerticalSpacing(4);
        grid->setColumnStretch(0, 1);
        int row = 0;
        for (const Shortcuts::Entry& entry : section.entries) {
            grid->addWidget(new QLabel(T(entry.caption)), row, 0);
            for (int i = 0; i < Shortcuts::perAction; ++i) {
                auto* b = new QPushButton;
                b->setFocusPolicy(Qt::NoFocus);
                b->setCheckable(true);
                b->setFixedWidth(118);
                grid->addWidget(b, row, i + 1);
                const int cell = int(cells_.size());
                cells_.append({entry.action, i, b});
                connect(b, &QPushButton::clicked, this, [this, cell] { wait(waiting_ == cell ? -1 : cell); });
            }
            ++row;
        }
        list->addWidget(box);
    }
    auto* area = new QScrollArea;
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setWidgetResizable(true);
    area->setWidget(page);
    area->setFocusPolicy(Qt::NoFocus);
    area->setMinimumSize(page->minimumSizeHint().width() + 12, 300);
    column->addWidget(area, 1);

    auto* foot = new QHBoxLayout;
    foot->setContentsMargins(14, 0, 14, 8);
    message_ = new QLabel;
    message_->setWordWrap(true);
    message_->setMinimumHeight(34);  // two lines: the window keeps its size
    foot->addWidget(message_, 1);
    auto* reset = new QPushButton(T("Default keys"));
    reset->setObjectName("resetAll");
    reset->setFocusPolicy(Qt::NoFocus);
    foot->addWidget(reset);
    column->addLayout(foot);
    connect(reset, &QPushButton::clicked, this, [this] {
        Shortcuts::reset();
        store();
    });
    connect(core_, &AppCore::shortcutsChanged, reset, [reset] { reset->setEnabled(!Shortcuts::changes().isEmpty()); });
    reset->setEnabled(!Shortcuts::changes().isEmpty());
    wait(-1);
}

void ShortcutsPage::hideEvent(QHideEvent* e) {
    QWidget::hideEvent(e);
    wait(-1);
}

void ShortcutsPage::wait(int cell) {
    waiting_ = cell;
    asked_ = {};
    message_->setText(cell < 0 ? T("Click a key to change it.") : T("Press the new key. Esc: leave it, Delete: no key."));
    refresh();
}

void ShortcutsPage::store() {
    core_->setShortcuts(Shortcuts::changes());
    wait(-1);
}

void ShortcutsPage::refresh() {
    for (int i = 0; i < cells_.size(); ++i) {
        const QList<QKeySequence> keys = Shortcuts::keys(cells_[i].action);
        const int index = cells_[i].index;
        cells_[i].button->setChecked(i == waiting_);
        cells_[i].button->setText(i == waiting_ ? QStringLiteral("…") : index < keys.size() ? Shortcuts::text(keys[index]) : QStringLiteral("–"));
        // The second key comes after the first one.
        cells_[i].button->setEnabled(index <= keys.size());
    }
}

bool ShortcutsPage::capture(const QKeyEvent& e) {
    if (waiting_ < 0) return false;
    switch (e.key()) {
    case Qt::Key_Control: case Qt::Key_Shift: case Qt::Key_Alt: case Qt::Key_AltGr: case Qt::Key_Meta: case Qt::Key_unknown: case 0:
        return true;  // the rest of the combination is still to come
    default: break;
    }
    if (e.isAutoRepeat()) return true;
    if (e.key() == Qt::Key_Escape) {
        wait(-1);
        return true;
    }
    const Cell cell = cells_[waiting_];
    const QKeySequence key = Shortcuts::pressed(e);
    if (key == QKeySequence(Qt::Key_Delete)) {
        Shortcuts::set(cell.action, cell.index, {});
        store();
        return true;
    }
    if (Shortcuts::reserved(key)) {
        message_->setText(T("%1 cannot be changed.").arg(Shortcuts::text(key)));
        return true;
    }
    const Shortcuts::Entry* owner = Shortcuts::find(key);
    if (owner && owner->action == cell.action) {
        wait(-1);
        return true;
    }
    if (owner && asked_ != key) {
        asked_ = key;
        message_->setText(T("%1 is used by \"%2\". Press it again to take it over.").arg(Shortcuts::text(key), T(owner->caption)));
        return true;
    }
    Shortcuts::set(cell.action, cell.index, key);
    store();
    return true;
}
