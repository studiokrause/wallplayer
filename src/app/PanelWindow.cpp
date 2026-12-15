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
    return {QPointF((width() - size.width()) / 2, (height() - size.height()) / 2), size};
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
    column->setSpacing(0);

    auto* header = new QWidget;
    header->setObjectName("header");
    header->setAttribute(Qt::WA_StyledBackground);
    header->setFixedHeight(72);
    auto* cells = new QHBoxLayout(header);
    cells->setContentsMargins(0, 0, 0, 0);
    cells->setSpacing(0);
    position_ = cell(cells, "POSITION", "tc");
    remaining_ = cell(cells, "REMAINING", "big");
    name_ = cell(cells, "NOW PLAYING", "big");
    cells->addStretch();
    screen_ = cell(cells, "OUTPUT SCREEN", "big");
    column->addWidget(header);

    auto* middle = new QHBoxLayout;
    middle->setSpacing(1);
    column->addLayout(middle, 1);
    auto* playlist = new PlaylistView(core_, thumbs);
    playlist->setFixedWidth(PlaylistView::usualWidth);
    // The same look as the window over the picture on one screen.
    auto* side = new QVBoxLayout;
    side->setSpacing(0);
    auto* title = new QLabel(T("Playlist"));
    title->setObjectName("grip");
    side->addWidget(title);
    side->addWidget(playlist, 1);
    middle->addLayout(side);
    auto* right = new QVBoxLayout;
    middle->addLayout(right, 1);
    // The line between the preview and the controls is dragged: a lower panel scrolls, the preview grows.
    split_ = new QSplitter(Qt::Vertical);
    split_->setChildrenCollapsible(false);
    split_->setHandleWidth(7);
    split_->addWidget(new PreviewView(core_));
    adjust_ = new AdjustPanel(core_);
    adjust_->setMinimumHeight(130);
    split_->addWidget(adjust_);
    split_->setStretchFactor(0, 1);
    split_->setStretchFactor(1, 0);
    connect(split_, &QSplitter::splitterMoved, this, [this] {
        core_->settings().controlsHeight = split_->sizes().value(1);
        core_->saveLater();
    });
    right->addWidget(split_);
    column->addWidget(new ControlBar(core_, false));

    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] { refresh(); });
    timer->start(100);
    connect(core_, &AppCore::pictureChanged, this, [this] { update(); });
}

void PanelWindow::showEvent(QShowEvent* e) {
    QWidget::showEvent(e);
    // The window has its size only after it is shown.
    QTimer::singleShot(0, this, [this] {
        const int controls = core_->settings().controlsHeight;
        split_->setSizes({std::max(0, split_->height() - controls), controls});
    });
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
    name_->setText(fontMetrics().elidedText(QFileInfo(core_->engine()->file()).fileName(), Qt::ElideMiddle, 420));
}

void PanelWindow::setOutput(QScreen* screen) {
    const QSize size = screen->size() * screen->devicePixelRatio();
    screen_->setText(QStringLiteral("%1 × %2, %3")
                         .arg(size.width())
                         .arg(size.height())
                         .arg(size.width() >= size.height() ? T("landscape") : T("portrait")));
}

void PanelWindow::showAdjust(bool geometry) {
    geometry ? adjust_->showGeometry() : adjust_->showColour();
    core_->setKeystone(geometry);
}
