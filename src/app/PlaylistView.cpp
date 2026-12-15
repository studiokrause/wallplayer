#include "app/PlaylistView.h"

#include <QCheckBox>
#include <QDragEnterEvent>
#include <QMouseEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QLabel>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QShortcut>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include "app/Dialogs.h"
#include "app/Theme.h"
#include "app/Widgets.h"
#include "core/FileTypes.h"
#include "core/Lang.h"

namespace {
constexpr int checkArea = 42;  // the checkbox column at the left of a row

// Dragging one checked row takes all checked rows along.
class List : public QListWidget {
protected:
    void startDrag(Qt::DropActions actions) override {
        if (currentItem() && currentItem()->checkState() == Qt::Checked)
            for (int i = 0; i < count(); ++i) item(i)->setSelected(item(i)->checkState() == Qt::Checked);
        QListWidget::startDrag(actions);
    }
    void mouseDoubleClickEvent(QMouseEvent* e) override {
        if (e->position().x() > checkArea) QListWidget::mouseDoubleClickEvent(e);
    }
};

// A pair of scissors, 14 x 12 px: only a part of this file is played.
void paintScissors(QPainter* p, QPointF topLeft, const QColor& color) {
    p->save();
    p->translate(topLeft);
    p->setPen(QPen(color, 1.4));
    p->setBrush(Qt::NoBrush);
    p->drawEllipse(QPointF(2.5, 2.5), 2.2, 2.2);
    p->drawEllipse(QPointF(2.5, 9.5), 2.2, 2.2);
    p->drawLine(QPointF(4.3, 3.8), QPointF(13.5, 10));
    p->drawLine(QPointF(4.3, 8.2), QPointF(13.5, 2));
    p->restore();
}

// How long a file plays: from In to Out, and a picture for the time set for pictures.
double fileLength(AppCore* core, const QString& file, const Thumbnailer::Item& item) {
    if (FileTypes::pictureExtensions().contains(QFileInfo(file).suffix().toLower())) return core->settings().pictureSeconds;
    const Trim trim = core->settings().trims.value(file);
    return std::max(0.0, (trim.out > 0 ? trim.out : item.seconds) - trim.in);
}

class RowDelegate : public QStyledItemDelegate {
public:
    RowDelegate(AppCore* core, Thumbnailer* thumbs, QObject* parent)
        : QStyledItemDelegate(parent), core_(core), thumbs_(thumbs) {}

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {100, 88}; }

    bool editorEvent(QEvent* e, QAbstractItemModel* model, const QStyleOptionViewItem& option,
                     const QModelIndex& index) override {
        if (e->type() != QEvent::MouseButtonPress && e->type() != QEvent::MouseButtonRelease) return false;
        if (static_cast<QMouseEvent*>(e)->position().x() > option.rect.left() + checkArea) return false;
        if (e->type() == QEvent::MouseButtonRelease) {
            const bool checked = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
            model->setData(index, checked ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
        }
        return true;
    }

    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        const QString file = index.data(Qt::UserRole).toString();
        const Thumbnailer::Item item = thumbs_->item(file);
        const bool current = index.row() == core_->engine()->index();
        const QRect r = option.rect;
        p->save();
        if (option.state & QStyle::State_Selected) p->fillRect(r, QColor(0x4a, 0x4a, 0x4a));
        if (current) {  // the file on screen
            QColor tint = Theme::green;
            tint.setAlpha(64);
            p->fillRect(r, tint);
            // What has been played of it, between In and Out.
            p->fillRect(QRectF(r.left(), r.bottom() - 4, r.width() * core_->engine()->played(), 4),
                        core_->endsSoon() ? Theme::red : Theme::green);
        }
        const QRectF box(r.left() + 12, r.center().y() - 10, 20, 20);
        const bool checked = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(checked ? Theme::orange : Theme::t3);
        p->setBrush(checked ? Theme::orange : Theme::field);
        p->drawRoundedRect(box, 2, 2);
        if (checked) {
            p->setPen(QPen(QColor(0x15, 0x15, 0x15), 2.6));
            p->drawPolyline(QPolygonF{box.topLeft() + QPointF(4.5, 10), box.topLeft() + QPointF(8.5, 14),
                                      box.topLeft() + QPointF(15.5, 6)});
        }
        const QRect thumb(r.left() + checkArea + 4, r.top() + 7, 128, 72);
        p->fillRect(thumb, Qt::black);
        if (!item.image.isNull()) {
            const QImage scaled = item.image.scaled(thumb.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
            p->drawImage(thumb.center() - QPoint(scaled.width() / 2, scaled.height() / 2), scaled);
        }
        const int x = thumb.right() + 13, w = r.right() - x - 8;
        p->setPen(item.failed ? Theme::red : QColor(0xf0, 0xf0, 0xf0));
        p->setFont(Theme::font(15, QFont::DemiBold));
        const QString name = QStringLiteral("%1.  %2").arg(index.row() + 1).arg(QFileInfo(file).fileName());
        p->drawText(QRect(x, r.top() + 20, w, 24), Qt::AlignVCenter, p->fontMetrics().elidedText(name, Qt::ElideMiddle, w));
        p->setFont(Theme::font(13));
        const QRect second(x, r.top() + 46, w, 20);
        const Trim trim = core_->settings().trims.value(file);
        if (trim.in > 0 || trim.out > 0) {  // only this part is played
            const double out = trim.out > 0 ? trim.out : item.seconds;
            paintScissors(p, QPointF(x, second.center().y() - 5), Theme::orange);
            p->setPen(Theme::orange);
            p->setFont(Theme::font(13, QFont::DemiBold));
            const QString length = out > trim.in ? SeekBar::time(out - trim.in) : QString();
            p->drawText(second.adjusted(20, 0, 0, 0), Qt::AlignVCenter, length);
            const int used = 30 + p->fontMetrics().horizontalAdvance(length);
            p->setPen(Theme::t2);
            p->setFont(Theme::font(12));
            const QString range =
                SeekBar::time(trim.in) + QStringLiteral(" – ") + (out > 0 ? SeekBar::time(out) : QString());
            p->drawText(second.adjusted(used, 0, 0, 0), Qt::AlignVCenter, range);
        } else if (const double length = fileLength(core_, file, item); length > 0) {
            p->setPen(Theme::t2);
            p->drawText(second, Qt::AlignVCenter, SeekBar::time(length));
        }
        p->fillRect(QRect(r.left(), r.bottom(), r.width(), 1), QColor(0x26, 0x26, 0x26));
        p->restore();
    }

private:
    AppCore* core_;
    Thumbnailer* thumbs_;
};
}  // namespace

PlaylistView::PlaylistView(AppCore* core, Thumbnailer* thumbs, QWidget* parent)
    : QWidget(parent), core_(core), thumbs_(thumbs) {
    setObjectName("side");
    setAttribute(Qt::WA_StyledBackground);
    setAcceptDrops(true);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    total_ = new QLabel;
    total_->setFont(Theme::font(13));
    total_->setContentsMargins(12, 6, 12, 6);
    auto* head = new QHBoxLayout;
    head->setContentsMargins(0, 4, 10, 4);
    head->addWidget(total_);
    head->addStretch();
    all_ = new QCheckBox(T("Select all"));
    all_->setFocusPolicy(Qt::NoFocus);
    head->addWidget(all_);
    column->addLayout(head);

    list_ = new List;
    list_->setItemDelegate(new RowDelegate(core_, thumbs_, list_));
    list_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list_->setDragDropMode(QAbstractItemView::InternalMove);
    list_->setFocusPolicy(Qt::ClickFocus);
    column->addWidget(list_, 1);
    auto* hint = new QLabel(T("Drag files or folders here"));
    hint->setObjectName("dim");
    hint->setAlignment(Qt::AlignCenter);
    hint->setContentsMargins(4, 4, 4, 0);
    column->addWidget(hint);

    auto* grid = new QGridLayout;
    grid->setContentsMargins(8, 6, 8, 8);
    grid->setSpacing(4);
    column->addLayout(grid);
    const auto button = [this, grid](const char* text, int row, int col, auto action, int columns = 1,
                                     const char* hint = nullptr, const char* key = nullptr) {
        auto* b = new QPushButton(T(text) + (key ? QStringLiteral("  (%1)").arg(QLatin1String(key)) : QString()));
        b->setFocusPolicy(Qt::NoFocus);
        if (hint) b->setToolTip(T(hint));
        grid->addWidget(b, row, col, 1, columns);
        connect(b, &QPushButton::clicked, this, action);
        return b;
    };
    button("Add files", 0, 0, [this] { addFiles(); }, 1, nullptr, "Ins")->setObjectName("add");
    button("Add folder", 0, 1, [this] { addFolder(); }, 1, "Adds everything in a folder, subfolders too", "Shift+Ins")->setObjectName("add");
    remove_ = button("Remove ticked", 1, 0, [this] { removeSelected(); }, 1,
           "Removes the ticked or highlighted files from the list, not from the disk");
    remove_->setObjectName("resetAll");  // orange while there is something to remove
    button("Clear list", 1, 1, [this] { core_->setFiles({}); }, 1, "Empties the list; the files stay on the disk");
    button("Save list", 2, 0, [this] {
        const QString file = Dialogs::savePlaylist(this, core_->fileFolder());
        if (!file.isEmpty()) core_->saveList(file);
    });
    button("Load list", 2, 1, [this] {
        const QString file = Dialogs::openPlaylist(this, core_->fileFolder());
        if (!file.isEmpty()) core_->loadList(file);
    }, 1, "Replaces the current list");

    connect(all_, &QCheckBox::clicked, this, [this](bool on) {
        for (int i = 0; i < list_->count(); ++i) list_->item(i)->setCheckState(on ? Qt::Checked : Qt::Unchecked);
    });
    connect(list_, &QListWidget::itemChanged, this, [this] { updateAll(); });
    connect(list_, &QListWidget::itemSelectionChanged, this, [this] { updateAll(); });
    connect(list_, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem* item) { core_->playIndex(list_->row(item)); });
    // The order is read after the move has finished, not from inside it.
    connect(list_->model(), &QAbstractItemModel::rowsMoved, this, [this] { QTimer::singleShot(0, this, [this] { storeOrder(); }); });
    auto* del = new QShortcut(QKeySequence::Delete, list_);
    connect(del, &QShortcut::activated, this, [this] { removeSelected(); });
    connect(core_, &AppCore::playlistChanged, this, [this] { rebuild(); });
    connect(core_, &AppCore::changed, this, [this] {
        // Another file on screen: bring its row into view.
        const int index = core_->engine()->index();
        if (index != shown_ && index >= 0 && index < list_->count()) list_->scrollToItem(list_->item(index));
        shown_ = index;
        updateAll();  // an In or Out point changes the total
        list_->viewport()->update();
    });
    connect(thumbs_, &Thumbnailer::done, this, [this] {
        updateAll();
        list_->viewport()->update();
    });
    auto* progress = new QTimer(this);
    connect(progress, &QTimer::timeout, this, [this] {
        if (list_->isVisible() && shown_ >= 0 && shown_ < list_->count())
            list_->viewport()->update(list_->visualItemRect(list_->item(shown_)));
    });
    progress->start(200);
    rebuild();
}

void PlaylistView::addFiles() {
    core_->addPaths(Dialogs::mediaFiles(this, core_->fileFolder()));
}

void PlaylistView::addFolder() {
    const QString dir = QFileDialog::getExistingDirectory(this, {}, core_->fileFolder());
    if (!dir.isEmpty()) core_->addPaths({dir});
}

int PlaylistView::highlighted() const {
    const auto rows = list_->selectionModel()->selectedRows();
    if (rows.isEmpty()) return -1;
    const int current = list_->currentRow();
    return current >= 0 && list_->item(current)->isSelected() ? current : rows.first().row();
}

void PlaylistView::rebuild() {
    // The checks stay with their files when the list is reordered or shortened.
    QHash<QString, int> checked;
    for (int i = 0; i < list_->count(); ++i)
        if (list_->item(i)->checkState() == Qt::Checked) ++checked[list_->item(i)->data(Qt::UserRole).toString()];
    list_->clear();
    for (const QString& file : core_->files()) {
        auto* item = new QListWidgetItem(list_);
        item->setData(Qt::UserRole, file);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        const bool was = checked.value(file) > 0;
        if (was) --checked[file];
        item->setCheckState(was ? Qt::Checked : Qt::Unchecked);
    }
    updateAll();
}

void PlaylistView::updateAll() {
    int checked = 0;
    double seconds = 0;
    for (int i = 0; i < list_->count(); ++i) {
        if (list_->item(i)->checkState() == Qt::Checked) ++checked;
        const QString file = list_->item(i)->data(Qt::UserRole).toString();
        seconds += fileLength(core_, file, thumbs_->item(file));
    }
    all_->setChecked(checked > 0 && checked == list_->count());
    total_->setText(T("Files: %1, total %2").arg(list_->count()).arg(SeekBar::time(seconds)));
    const int count = checked ? checked : int(list_->selectedItems().size());  // as removeSelected() takes them
    remove_->setEnabled(count > 0);
    remove_->setText(T("Remove ticked") + (count ? QStringLiteral(" (%1)").arg(count) : QString()));
}

void PlaylistView::storeOrder() {
    QStringList files;
    for (int i = 0; i < list_->count(); ++i) files << list_->item(i)->data(Qt::UserRole).toString();
    core_->setFiles(files);
}

// The checked rows; without any check, the highlighted ones.
void PlaylistView::removeSelected() {
    bool checks = false;
    for (int i = 0; i < list_->count(); ++i)
        if (list_->item(i)->checkState() == Qt::Checked) checks = true;
    QStringList files;
    for (int i = 0; i < list_->count(); ++i) {
        const QListWidgetItem* item = list_->item(i);
        if (!(checks ? item->checkState() == Qt::Checked : item->isSelected())) files << item->data(Qt::UserRole).toString();
    }
    if (files.size() != list_->count()) core_->setFiles(files);
}

void PlaylistView::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void PlaylistView::dropEvent(QDropEvent* e) {
    QStringList paths;
    for (const QUrl& url : e->mimeData()->urls())
        if (url.isLocalFile()) paths << url.toLocalFile();
    core_->addPaths(paths);
    e->acceptProposedAction();
}
