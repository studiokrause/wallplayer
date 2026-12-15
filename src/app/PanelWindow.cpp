#include "app/PanelWindow.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QSplitter>
#include <QTimer>
#include <QVBoxLayout>

#include "app/AdjustPanel.h"
#include "app/ControlBar.h"
#include "app/PlaylistView.h"
#include "app/Theme.h"
#include "core/Lang.h"
#include "media/MpvPlayer.h"
#include "render/RenderThread.h"

PreviewView::PreviewView(AppCore* core, QWidget* parent) : QWidget(parent), core_(core) {
    setMouseTracking(true);
    setMinimumHeight(240);
    connect(core_->renderer(), &RenderThread::preview, this, [this](const QImage& image) {
        image_ = image;
        update();
    });
}

QRectF PreviewView::picture() const {
    if (image_.isNull()) return rect();
    const QSizeF size = QSizeF(image_.size()).scaled(QSizeF(rect().size()) - QSizeF(24, 24), Qt::KeepAspectRatio);
    return {QPointF(atRight_ ? width() - size.width() - 12 : (width() - size.width()) / 2, (height() - size.height()) / 2), size};
}

void PreviewView::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), Theme::field);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRectF r = picture();
    p.fillRect(r, Qt::black);
    if (!image_.isNull()) p.drawImage(r, image_);
    p.setPen(QColor(0x3a, 0x3a, 0x3a));
    p.drawRect(r);
    if (!core_->keystone()) return;
    p.setRenderHint(QPainter::Antialiasing);
    const auto& corners = core_->picture().geometry.corners;
    for (int i = 0; i < 4; ++i) {
        const QPointF c(r.left() + corners[i].x() * r.width(), r.top() + corners[i].y() * r.height());
        p.setPen(Qt::NoPen);
        p.setBrush(i == core_->selectedCorner() ? Theme::amber : Theme::t1);
        p.drawEllipse(c, 9, 9);
        p.setPen(Qt::black);
        p.setFont(Theme::font(11, QFont::Bold));
        p.drawText(QRectF(c.x() - 9, c.y() - 9, 18, 18), Qt::AlignCenter, QString::number(i + 1));
    }
}

QPointF PreviewView::fraction(QPointF pos) const {
    const QRectF r = picture();
    return {(pos.x() - r.left()) / r.width(), (pos.y() - r.top()) / r.height()};
}

void PreviewView::mousePressEvent(QMouseEvent* e) { core_->pointerPressed(fraction(e->position())); }
void PreviewView::mouseMoveEvent(QMouseEvent* e) { core_->pointerMoved(fraction(e->position())); }

QLabel* PanelWindow::cell(QHBoxLayout* row, const char* caption, const char* style) {
    auto* box = new QWidget;
    box->setObjectName("cell");
    box->setAttribute(Qt::WA_StyledBackground);
    auto* column = new QVBoxLayout(box);
    column->setContentsMargins(16, 6, 24, 8);
    column->setSpacing(0);
    auto* title = new QLabel(T(caption));
    title->setObjectName("cap");
    auto* value = new QLabel;
    value->setObjectName(style);
    column->addWidget(title);
    column->addWidget(value);
    row->addWidget(box);
    return value;
}

PanelWindow::PanelWindow(AppCore* core, Thumbnailer* thumbs, QWidget* parent) : QWidget(parent), core_(core) {
    setWindowTitle(QStringLiteral("WallPlayer"));
    resize(1600, 900);
    setAttribute(Qt::WA_AlwaysShowToolTips);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);

    header_ = new QWidget(this);
    header_->setObjectName("header");
    header_->setAttribute(Qt::WA_StyledBackground);
    auto* cells = new QHBoxLayout(header_);
    cells->setContentsMargins(0, 0, 0, 0);
    cells->setSpacing(0);
    position_ = cell(cells, "POSITION", "tc");
    remaining_ = cell(cells, "REMAINING", "big");
    name_ = cell(cells, "NOW PLAYING", "big");
    name_->setMinimumWidth(60);  // a long name must not keep the column wide
    nameCell_ = name_->parentWidget();
    cells->addStretch();
    screen_ = cell(cells, "OUTPUT SCREEN", "big");
    outputCell_ = screen_->parentWidget();

    // The same look as the window over the picture on one screen.
    side_ = new QWidget(this);
    auto* side = new QVBoxLayout(side_);
    side->setContentsMargins(0, 0, 0, 0);
    side->setSpacing(0);
    auto* title = new QLabel(T("Playlist"));
    title->setObjectName("grip");
    side->addWidget(title);
    playlist_ = new PlaylistView(core_, thumbs);
    side->addWidget(playlist_, 1);

    view_ = new PreviewView(core_, this);
    view_->setMinimumSize(120, 60);
    adjust_ = new AdjustPanel(core_);
    adjust_->setParent(this);
    adjust_->setMinimumHeight(130);
    bar_ = new ControlBar(core_, false, this);

    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] { refresh(); });
    timer->start(100);
    connect(core_, &AppCore::pictureChanged, this, [this] { update(); });
}

void PanelWindow::arrange() {
    const bool column = outputSize_.height() > outputSize_.width();
    if (root_ && column == floating_) return;
    floating_ = column;
    auto* root = new QWidget;
    auto* all = new QVBoxLayout(root);
    all->setContentsMargins(0, 0, 0, 0);
    all->setSpacing(0);
    // The clock lies across the window, or stands on top of the column of buttons.
    static_cast<QHBoxLayout*>(header_->layout())->setDirection(column ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    header_->setMinimumHeight(column ? 0 : 72);
    header_->setMaximumHeight(column ? QWIDGETSIZE_MAX : 72);
    nameCell_->setVisible(!column);  // the list shows it
    view_->setAtRight(column);
    bar_->setColumn(column);
    split_ = nullptr;
    if (column) {
        auto* across = new QHBoxLayout;
        across->setSpacing(1);
        all->addLayout(across, 1);
        side_->setMinimumWidth(340);  // gives way first on a small screen, see fit()
        across->addWidget(side_, 3);
        auto* middle = new QVBoxLayout;
        middle->setSpacing(0);
        middle->addWidget(view_, 1);
        middle->addWidget(bar_->line());
        across->addLayout(middle, 8);
        auto* right = new QVBoxLayout;
        right->setSpacing(0);
        right->addWidget(header_);
        right->addWidget(bar_, 1);
        across->addLayout(right);
    } else {
        all->addWidget(header_);
        auto* middle = new QHBoxLayout;
        middle->setSpacing(1);
        all->addLayout(middle, 1);
        side_->setFixedWidth(PlaylistView::usualWidth);
        middle->addWidget(side_);
        // The line between the view and the controls is dragged: a lower panel scrolls, the view grows.
        split_ = new QSplitter(Qt::Vertical);
        split_->addWidget(view_);
        split_->addWidget(adjust_);
        middle->addWidget(split_, 1);
        all->addWidget(bar_);
        split_->setChildrenCollapsible(false);
        split_->setHandleWidth(7);
        connect(split_, &QSplitter::splitterMoved, this, [this] {
            core_->settings().controlsHeight = split_->sizes().value(1);
            core_->saveLater();
        });
    }
    for (QWidget* w : {header_, side_, static_cast<QWidget*>(view_), static_cast<QWidget*>(bar_), bar_->line()}) w->show();
    if (column) adjust_->setParent(this);
    adjust_->setVisible(!column);
    layout()->addWidget(root);
    delete root_;  // empty by now
    root_ = root;
    // The parts have their sizes only after the window is laid out.
    QTimer::singleShot(0, this, [this] { fit(); });
    if (layoutChanged) layoutChanged();
}

QRect PanelWindow::room() const { return {view_->mapToGlobal(QPoint(0, 0)), view_->size()}; }

void PanelWindow::fit() {
    if (split_) {
        const int controls = core_->settings().controlsHeight;
        split_->setSizes({std::max(0, split_->height() - controls), controls});
        return;
    }
    // Narrower on a small screen, but never narrower than the words on its buttons.
    side_->setMinimumWidth(std::clamp(playlist_->layout()->minimumSize().width(), 340, PlaylistView::usualWidth));
    side_->setMaximumWidth(PlaylistView::usualWidth);
}

void PanelWindow::showEvent(QShowEvent* e) {
    QWidget::showEvent(e);
    QTimer::singleShot(0, this, [this] { fit(); });
}

bool PanelWindow::geometryShown() const { return adjust_->currentIndex() == 1; }

void PanelWindow::closeEvent(QCloseEvent* e) {
    e->ignore();  // the program closes, or the person changes their mind
    core_->command(Action::Quit);
}

void PanelWindow::refresh() {
    MpvPlayer* p = core_->engine()->current();
    position_->setText(SeekBar::time(p->position()));
    const double out = core_->engine()->trim().out;
    remaining_->setText(SeekBar::time((out > 0 ? out : p->duration()) - p->position()));
    name_->setText(fontMetrics().elidedText(QFileInfo(core_->engine()->file()).fileName(), Qt::ElideMiddle, std::clamp(header_->width() - 620, 90, 420)));
    outputCell_->setVisible(!floating() && header_->width() > 640);
    // The monitor may have been turned in Windows.
    if (output_) setOutput(output_, simulated_);
}

void PanelWindow::setOutput(QScreen* screen, QSize simulated) {
    output_ = screen;
    simulated_ = simulated;
    const QSize size = simulated.isEmpty() ? screen->size() * screen->devicePixelRatio() : simulated;
    outputSize_ = size;
    arrange();
    screen_->setText(QStringLiteral("%1 × %2, %3")
                         .arg(size.width())
                         .arg(size.height())
                         .arg(size.width() >= size.height() ? T("landscape") : T("portrait")));
}

void PanelWindow::showAdjust(bool geometry) {
    geometry ? adjust_->showGeometry() : adjust_->showColour();
    core_->setKeystone(geometry);
}
