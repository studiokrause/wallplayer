#include "app/Ui.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QCursor>
#include <QMouseEvent>
#include <QDesktopServices>
#include <QUrl>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QTimer>
#include <QToolTip>
#include <QVBoxLayout>

#include "app/AdjustPanel.h"
#include "app/MaskEditor.h"
#include "app/ControlBar.h"
#include "app/Dialogs.h"
#include "app/PanelWindow.h"
#include "app/PlaylistView.h"
#include "app/SettingsPanel.h"
#include "app/Shortcuts.h"
#include "app/Theme.h"
#include "app/VideoWindow.h"
#include "core/FileTypes.h"
#include "core/Lang.h"
#include "render/RenderThread.h"

namespace {
constexpr double seeThrough = 0.95;  // 5%, for the windows and for the bar without the mouse

// The title strip of an overlay window: dragging it moves the window.
class Header : public QLabel {
public:
    Header(const QString& title, std::function<void(QPoint)> dropped, std::function<void()> closed)
        : QLabel(QStringLiteral("⠿   ") + title), dropped_(std::move(dropped)) {
        setObjectName("grip");
        setAttribute(Qt::WA_StyledBackground);
        setCursor(Qt::SizeAllCursor);
        if (!closed) return;
        close_ = new QPushButton(QStringLiteral("✕"), this);
        close_->setObjectName("closeWindow");
        close_->setFocusPolicy(Qt::NoFocus);
        close_->setCursor(Qt::ArrowCursor);
        close_->setToolTip(T("Close") + QStringLiteral(" (Esc)"));
        QObject::connect(close_, &QPushButton::clicked, close_, std::move(closed));
    }

protected:
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton) from_ = e->globalPosition().toPoint() - window()->pos();
    }
    void mouseMoveEvent(QMouseEvent* e) override {
        if (!(e->buttons() & Qt::LeftButton)) return;
        QPoint to = e->globalPosition().toPoint() - from_;
        // The header must stay within reach on the monitor.
        const QRect s = window()->screen()->geometry();
        to.setX(std::clamp(to.x(), s.left() - window()->width() + 80, s.right() - 80));
        to.setY(std::clamp(to.y(), s.top(), s.bottom() - height()));
        window()->move(to);
    }
    void mouseReleaseEvent(QMouseEvent*) override { dropped_(window()->pos()); }
    void resizeEvent(QResizeEvent* e) override {
        QLabel::resizeEvent(e);
        if (close_) close_->setGeometry(width() - height() * 3 / 2, 0, height() * 3 / 2, height());
    }

private:
    std::function<void(QPoint)> dropped_;
    QPushButton* close_ = nullptr;
    QPoint from_;
};
}  // namespace

Ui::Ui(VideoWindow* video, QObject* parent) : QObject(parent), video_(video) {}

Ui::~Ui() {
    qApp->removeEventFilter(this);
    for (QWidget* w : {bar_, playlist_, adjust_, settings_, prompt_, static_cast<QWidget*>(panel_)}) delete w;
}

// A frameless window that lies on the video without resizing it.
QWidget* Ui::overlay(QWidget* content, const QString& title, const QString& key, std::function<void()> closed) {
    auto* window = new QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    auto* layout = new QVBoxLayout(window);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    if (!title.isEmpty()) {
        layout->addWidget(new Header(title, [this, key](QPoint at) {
            if (key.isEmpty() || !output_) return;
            // Beside the panel the window has a place of its own.
            const bool panel = dual();
            const QPoint corner = panel ? panel_->screen()->geometry().topLeft() : output_->geometry().topLeft();
            core_->settings().windows.insert(panel ? key + "Panel" : key, at - corner);
            core_->saveLater();
        }, std::move(closed)));
    }
    layout->addWidget(content);
    window->setAttribute(Qt::WA_ShowWithoutActivating);
    window->setAttribute(Qt::WA_AlwaysShowToolTips);  // these windows never have the focus
    if (offscreen_) window->setAttribute(Qt::WA_DontShowOnScreen);
    return window;
}

void Ui::build() {
    controls_ = new ControlBar(core_, true);
    bar_ = overlay(controls_);
    controls_->rowsChanged = [this] { place(); };
    bar_->installEventFilter(this);
    list_ = new PlaylistView(core_, thumbs_);
    playlist_ = overlay(list_, T("Playlist"), "playlist", [this] { showPlaylist(false); });
    adjustPanel_ = new AdjustPanel(core_);
    adjustPanel_->heightChanged = [this] { place(); };
    adjust_ = overlay(adjustPanel_, T("Picture settings"), "picture", [this] { showAdjust(false, false); });
    auto* settings = new SettingsPanel(core_);
    settingsPanel_ = settings;
    settings_ = overlay(settings, T("Settings"), {}, [this] { showSettings(false); });
    settings->closed = [this] { showSettings(false); };
    settings->lookChanged = [this] { applyLook(); };
    settings->chooseDefault = [this] { chooseDefaultPlayer(); };
    // Not from inside the list that is about to be deleted.
    settings->languageChanged = [this] { QTimer::singleShot(0, this, [this] { retranslate(); }); };
    applyLook();
}

void Ui::attach(AppCore* core, Thumbnailer* thumbs) {
    core_ = core;
    thumbs_ = thumbs;
    video_->attach(core);
    Shortcuts::load(core_->settings().shortcuts);
    build();
    connect(core_, &AppCore::uiRequested, this, [this](Action a) { perform(a); });
    connect(core_, &AppCore::draggingChanged, this, [this](bool on) { uncover(on); });
    // The only file on the list cannot be played: that must not leave a black screen.
    connect(core_->engine(), &Engine::unplayable, this, [this] {
        if (core_->files().size() == 1 && !dual()) showBar(true);
    });
    // The monitor with the picture was unplugged: back to the primary one, with the controls.
    connect(qApp, &QGuiApplication::screenRemoved, this, [this](QScreen* gone) {
        if (gone != output_ && output_) return;
        QTimer::singleShot(0, this, [this] {
            core_->setKeystone(false);
            setOutput(QGuiApplication::primaryScreen(), false);  // no questions while the show goes on
            showBar(true);
        });
    });
    qApp->installEventFilter(this);
}

bool Ui::dual() const { return panel_ && panel_->isVisible(); }

void Ui::setOutput(QScreen* screen, bool askMasks) {
    output_ = screen;
    // Masks belong to a screen; a screen without any may take those of the one that is left.
    const mask::Set left = core_->masks();
    const bool offer = askMasks && !offscreen_ && !core_->screenName().isEmpty() && core_->screenName() != screen->name() &&
                       !left.shapes.isEmpty() && core_->settings().masks.value(screen->name()).shapes.isEmpty();
    core_->setScreenName(screen->name());
    if (offer)
        QTimer::singleShot(0, this, [this, left, name = screen->name()] {
            if (core_->screenName() != name || !core_->masks().shapes.isEmpty()) return;
            QMessageBox box(QMessageBox::Question, "WallPlayer", T("This screen has no masks. Copy the masks of the previous screen to it?"));
            auto* yes = box.addButton(T("Copy the masks"), QMessageBox::YesRole);
            box.setEscapeButton(box.addButton(T("No"), QMessageBox::NoRole));
            box.setDefaultButton(yes);
            box.setWindowFlag(Qt::WindowStaysOnTopHint);
            box.exec();
            if (box.clickedButton() != yes || core_->screenName() != name) return;
            core_->newMaskStep();
            core_->setMasks(left);
        });
    video_->setScreen(screen);
    if (!simulated_.isEmpty()) core_->simulate(area().size());
    video_->setGeometry(area());
    video_->show();
    // Screenshots of the one-screen interface can be taken on any monitor.
    if (screen != QGuiApplication::primaryScreen() && !offscreen_) {
        for (QWidget* w : {bar_, playlist_, adjust_, settings_}) w->hide();
        forcePanel();
    } else if (panel_) {
        adjust_->hide();
        panel_->hide();
        core_->renderer()->setPreview(false);
    }
    place();
}

void Ui::moveTo(int number) {
    QScreen* screen = QGuiApplication::screens().value(number);
    if (!screen) return;
    // A choice made by hand is remembered for the next start.
    core_->settings().outputScreen = screen->name();
    core_->settings().secondScreen = Settings::SecondScreen::Always;
    core_->saveLater();
    if (prompt_) prompt_->hide();
    if (screen == output_) return;
    const bool geometry = core_->keystone();
    core_->setKeystone(false);  // the corners belong to the monitor that is being left
    setOutput(screen);
    // Without the panel the buttons live in the bar over the picture.
    if (!dual()) showBar(true);
    // Corner editing that was open goes on, now on the new monitor.
    if (geometry) QTimer::singleShot(50, this, [this] { showAdjust(true, true); });
}

void Ui::forcePanel() {
    if (!panel_) {
        panel_ = new PanelWindow(core_, thumbs_);
        if (offscreen_) panel_->setAttribute(Qt::WA_DontShowOnScreen);
        panel_->layoutChanged = [this] {  // docked or floating: start with the window closed
            adjust_->hide();
            core_->setKeystone(false);
        };
    }
    panel_->setOutput(output_, simulated_);
    core_->renderer()->setPreview(true);
    if (offscreen_) {
        panel_->show();
    } else if (!panel_->isVisible() || panel_->screen() == output_) {
        // Never give a maximized window another size: it would stay "maximized" with a gap around it.
        panel_->setWindowState(Qt::WindowNoState);
        panel_->setGeometry(QGuiApplication::primaryScreen()->availableGeometry().adjusted(40, 60, -40, -40));
        panel_->showMaximized();
    }
}

QRect Ui::area() const {
    QRect s = output_->geometry();
    if (simulated_.isEmpty()) return s;
    s.setSize(simulated_);
    // On the screen itself a taller picture cannot be seen; screenshots keep the whole of it.
    if (!offscreen_) s.setHeight(std::min(s.height(), output_->geometry().height()));
    return s;
}

void Ui::place() {
    if (!output_ || !controls_) return;
    const QRect s = area();
    controls_->arrange(s.width());
    const int barHeight = controls_->sizeHint().height();
    bar_->setGeometry(s.left(), s.bottom() + 1 - barHeight, s.width(), barHeight);
    const int top = s.top() + 24, height = s.height() - barHeight - 48;
    put(playlist_, "playlist", {s.right() + 1 - PlaylistView::usualWidth - 24, top, PlaylistView::usualWidth, height}, s);
    // As tall as the open tab needs. The top stays in place when the tab changes.
    const int wanted = adjustPanel_->wantedHeight() + adjust_->layout()->itemAt(0)->sizeHint().height();
    // The masks need room for their drawing, and the drawing must not show the picture through it.
    const bool masks = adjustPanel_->currentIndex() == 2;
    adjust_->setWindowOpacity(masks || !core_->settings().seeThroughWindows ? 1.0 : seeThrough);
    if (floating()) {
        const QRect room = panel_->room();
        const int width = masks ? std::max(560, room.width() - 24) : std::min(640, std::max(560, room.width() - 24));
        put(adjust_, "picturePanel", {room.left() + 12, room.top() + 12, width,
                                      masks ? room.height() - 24 : std::min(wanted, room.height() - 24)}, panel_->screen()->geometry());
        return;
    }
    const int full = masks ? height : std::min(590, height);
    const int width = masks ? std::clamp(s.width() - 48, 640, 1100) : 640;
    put(adjust_, "picture", {s.left() + 24, top + height - full, width, masks ? full : std::min(wanted, full)}, s);
    shade();
}

bool Ui::floating() const { return dual(); }  // the panel has no room of its own for them

void Ui::put(QWidget* window, const QString& key, QRect usual, const QRect& s) {
    const auto& moved = core_->settings().windows;
    if (const auto it = moved.constFind(key); it != moved.constEnd()) {
        usual.moveTo(s.topLeft() + *it);
        // Saved on a larger monitor: keep the header reachable.
        usual.moveLeft(std::clamp(usual.left(), s.left() - usual.width() + 80, s.right() - 80));
        usual.moveTop(std::clamp(usual.top(), s.top(), s.bottom() - 40));
    }
    window->setGeometry(usual);
}

void Ui::shade() {
    const bool under = bar_->frameGeometry().contains(QCursor::pos()) && !offscreen_;
    bar_->setWindowOpacity(under || !core_->settings().seeThroughBar ? 1.0 : seeThrough);
}

// The windows lie on the picture that is being fitted to the wall. The panel on another monitor stays.
void Ui::uncover(bool on) {
    if (on && !dual()) {
        covered_ = visibleWindows();
        for (QWidget* w : covered_) w->hide();
        QToolTip::hideText();
    } else {
        for (QWidget* w : std::as_const(covered_)) w->show();
        covered_.clear();
        shade();
    }
}

void Ui::applyLook() {
    const double windows = core_->settings().seeThroughWindows ? seeThrough : 1.0;
    for (QWidget* w : {playlist_, adjust_, settings_, prompt_})
        if (w) w->setWindowOpacity(windows);
    shade();
}

void Ui::retranslate() {
    const bool bar = bar_->isVisible(), list = playlist_->isVisible(), adjust = adjust_->isVisible();
    const bool settings = settings_->isVisible(), panel = dual();
    const int tab = adjustPanel_->currentIndex();
    core_->setKeystone(false);
    for (QWidget* w : {bar_, playlist_, adjust_, settings_, prompt_, static_cast<QWidget*>(panel_)}) delete w;
    prompt_ = nullptr;
    panel_ = nullptr;
    controls_ = nullptr;
    build();
    if (panel) forcePanel();
    if (bar) showBar(true);
    if (list) showPlaylist(true);
    // The panel has its measures only after it is laid out.
    if (adjust) QTimer::singleShot(panel ? 50 : 0, this, [this, tab] { showAdjust(true, tab); });
    if (settings) showSettings(true);
}

// In the middle of the screen with the controls.
void Ui::showSettings(bool on) {
    if (on) {
        const QRect s = dual() ? QGuiApplication::primaryScreen()->availableGeometry() : area();
        settings_->adjustSize();
        const int width = std::max(540, settings_->sizeHint().width()), height = settings_->sizeHint().height();
        const int below = dual() || !bar_->isVisible() ? 0 : bar_->height();
        settings_->setGeometry(s.center().x() - width / 2, std::max(s.top(), s.top() + (s.height() - below - height) / 2),
                               width, height);
    }
    settings_->setVisible(on);
}

void Ui::chooseDefaultPlayer() {
    FileTypes::registerPlayer(QApplication::applicationFilePath(), core_->settings().associate);
    if (!dual()) showBar(false);  // the overlays would cover the Windows window
    showSettings(false);
    QDesktopServices::openUrl(QUrl(QStringLiteral("ms-settings:defaultapps")));
}

void Ui::askDefaultPlayer() {
    if (!core_->settings().checkDefault) return;
    for (const QString& e : FileTypes::videoExtensions())
        if (FileTypes::isDefault(e)) return;
    QMessageBox box(QMessageBox::Question, "WallPlayer", T("WallPlayer is not the default video player. Set it now?"));
    auto* yes = box.addButton(T("Yes"), QMessageBox::YesRole);
    auto* never = box.addButton(T("Do not ask again"), QMessageBox::DestructiveRole);
    box.setEscapeButton(box.addButton(T("No"), QMessageBox::NoRole));
    box.setWindowFlag(Qt::WindowStaysOnTopHint);
    box.exec();
    if (box.clickedButton() == yes) {
        chooseDefaultPlayer();
    } else if (box.clickedButton() == never) {
        core_->settings().checkDefault = false;
        core_->saveLater();
    }
}

void Ui::quit() {
    if (core_->settings().askOnClose && !offscreen_) {
        QMessageBox box(QMessageBox::Question, "WallPlayer", T("Close WallPlayer?"), {}, dual() ? panel_ : nullptr);
        auto* yes = box.addButton(T("Yes"), QMessageBox::YesRole);
        box.setEscapeButton(box.addButton(T("No"), QMessageBox::NoRole));
        box.setWindowFlag(Qt::WindowStaysOnTopHint);  // above the bar and the video
        video_->setCursor(Qt::ArrowCursor);
        box.exec();
        if (box.clickedButton() != yes) return;
    }
    core_->saveNow();
    qApp->quit();
}

void Ui::showBar(bool on) {
    place();
    bar_->setVisible(on);
    if (!on) {
        showPlaylist(false);
        showAdjust(false, false);
        showSettings(false);
    }
    video_->setCursor(on ? Qt::ArrowCursor : Qt::BlankCursor);
    if (!offscreen_) video_->requestActivate();
}

void Ui::showPlaylist(bool on) {
    place();
    playlist_->setVisible(on);
}

void Ui::showAdjust(bool on, int tab) {
    const bool geometry = tab == 1;
    // Over the full screen picture it stays on top; beside the panel it goes with the panel.
    if (const bool top = !dual(); adjust_->windowFlags().testFlag(Qt::WindowStaysOnTopHint) != top) {
        adjust_->setWindowFlag(Qt::WindowStaysOnTopHint, top);
        adjust_->winId();
        adjust_->windowHandle()->setTransientParent(top ? nullptr : panel_->windowHandle());
    }
    if (on) adjustPanel_->setCurrentIndex(tab);
    place();
    adjust_->setVisible(on);
    core_->setKeystone(on && geometry);
    // In keystone mode the crosshair on the output is the pointer.
    video_->setCursor(on && geometry      ? Qt::CrossCursor
                      : bar_->isVisible() ? Qt::ArrowCursor
                                          : Qt::BlankCursor);
}

void Ui::perform(Action action) {
    switch (action) {
    case Action::ToggleUi:
        if (!dual()) showBar(!bar_->isVisible());
        break;
    case Action::Playlist:
        if (dual()) break;  // always visible there
        if (!bar_->isVisible()) showBar(true);
        showPlaylist(!playlist_->isVisible());
        break;
    case Action::Colour:
    case Action::Geometry:
    case Action::Masks: {
        const int tab = action == Action::Colour ? 0 : action == Action::Geometry ? 1 : 2;
        if (!dual() && !bar_->isVisible()) showBar(true);
        const bool open = adjust_->isVisible() && adjustPanel_->currentIndex() == tab;
        showAdjust(!open, tab);
        break;
    }
    case Action::DuplicateMask:  // only while the masks are edited
        if (MaskEditor* masks = MaskEditor::active()) masks->duplicate();
        break;
    case Action::GroupMasks:
        if (MaskEditor* masks = MaskEditor::active()) masks->group();
        break;
    case Action::UngroupMasks:
        if (MaskEditor* masks = MaskEditor::active()) masks->ungroup();
        break;
    case Action::RenameMask:
        if (MaskEditor* masks = MaskEditor::active()) masks->rename();
        break;
    case Action::PlaySelected: {  // never stops or restarts what is on the screen
        const PlaylistView* list = shownList();
        const int row = list ? list->highlighted() : -1;
        if (row >= 0 && (!core_->engine()->playing() || row != core_->engine()->index()))
            core_->playIndex(row);
        else if (!core_->engine()->playing() || core_->engine()->paused())
            core_->command(Action::PlayPause);
        break;
    }
    case Action::AddFolder:
        if (!dual()) {
            if (!bar_->isVisible()) showBar(true);
            showPlaylist(true);
        }
        if (PlaylistView* list = shownList()) list->addFolder();
        break;
    case Action::FullScreen:
        if (dual()) break;  // the projector stays full screen
        fullScreen_ = !fullScreen_;
        video_->setFlag(Qt::FramelessWindowHint, fullScreen_);
        video_->setGeometry(fullScreen_ ? area() : output_->availableGeometry().adjusted(160, 120, -160, -120));
        break;
    case Action::Monitor1:
    case Action::Monitor2:
    case Action::Monitor3:
    case Action::Monitor4: moveTo(static_cast<int>(action) - static_cast<int>(Action::Monitor1)); break;
    case Action::OpenFiles:
        if (!dual() && !bar_->isVisible()) showBar(true);
        core_->openChosen(Dialogs::mediaFiles(dual() ? static_cast<QWidget*>(panel_) : bar_,
                                             core_->fileFolder()));
        break;
    case Action::AppSettings:
        if (!dual() && !bar_->isVisible()) showBar(true);
        showSettings(!settings_->isVisible());
        break;
    case Action::Quit: quit(); break;
    default: break;
    }
}

bool Ui::key(QKeyEvent* e) {
    // While the masks are edited, the drawing takes its keys first: Delete, Enter, Esc, arrows.
    if (MaskEditor* masks = MaskEditor::active(); masks && masks->key(e)) return true;
    if (e->key() == Qt::Key_Escape) {  // closes panels, then the bar; never leaves full screen
        if (settings_->isVisible()) showSettings(false);
        else if (adjust_->isVisible()) showAdjust(false, false);
        else if (playlist_->isVisible()) showPlaylist(false);
        else if (bar_->isVisible()) showBar(false);
        return true;
    }
    if (core_->keystone()) {
        const int step = e->modifiers() & Qt::ShiftModifier ? 10 : 1;
        const QSize pixels = core_->outputPixels();
        switch (e->key()) {
        case Qt::Key_Left: core_->nudgeCorner(-step, 0, pixels); return true;
        case Qt::Key_Right: core_->nudgeCorner(step, 0, pixels); return true;
        case Qt::Key_Up: core_->nudgeCorner(0, -step, pixels); return true;
        case Qt::Key_Down: core_->nudgeCorner(0, step, pixels); return true;
        default: break;
        }
    }
    // Ins and Shift+Ins add files or a folder while a playlist is on the screen.
    if (e->key() == Qt::Key_Insert && !(e->modifiers() & (Qt::ControlModifier | Qt::AltModifier))) {
        if (PlaylistView* list = shownList()) {
            e->modifiers() & Qt::ShiftModifier ? list->addFolder() : list->addFiles();
            return true;
        }
    }
    const Shortcuts::Entry* shortcut = Shortcuts::find(Shortcuts::pressed(*e));
    if (!shortcut) return false;
    // A key that is held down moves through the file or the volume; it does not skip files or flicker.
    switch (shortcut->action) {
    case Action::Back: case Action::Forward: case Action::VolumeUp: case Action::VolumeDown: case Action::Undo: case Action::Redo: break;
    default:
        if (e->isAutoRepeat()) return true;
    }
    core_->command(shortcut->action);
    return true;
}

PlaylistView* Ui::shownList() const {
    if (dual()) return panel_->playlist();
    return playlist_->isVisible() ? list_ : nullptr;
}

bool Ui::eventFilter(QObject* watched, QEvent* event) {
    if (watched == bar_ && (event->type() == QEvent::Enter || event->type() == QEvent::Leave)) {
        bar_->setWindowOpacity(event->type() == QEvent::Enter || !core_->settings().seeThroughBar ? 1.0 : seeThrough);
        return false;
    }
    // What one press of the mouse or a row of keys changes is one step for Undo.
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::Wheel) core_->newMaskStep();
    if (event->type() == QEvent::MouseButtonPress) core_->newStep();
    if (event->type() == QEvent::Wheel) core_->newStep(true);
    if (event->type() != QEvent::KeyPress) return false;
    if (!static_cast<QKeyEvent*>(event)->isAutoRepeat()) {
        core_->newStep(true);
        core_->newMaskStep();
    }
    if (qobject_cast<QMenu*>(QApplication::activePopupWidget())) return false;  // a menu has its own keys
    // Widgets and the video window only; dialogs keep their own keys.
    if (!watched->isWidgetType() && watched != video_) return false;
    if (QApplication::activeModalWidget()) return false;
    if (settings_->isVisible() && settingsPanel_->capture(*static_cast<QKeyEvent*>(event))) return true;
    // An open list (the monitors, a combo box) closes on Esc by itself; the windows behind it stay.
    if (QApplication::activePopupWidget() && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) return false;
    auto* e = static_cast<QKeyEvent*>(event);
    // A number field gets its own keys; Tab, Esc and the Ctrl shortcuts stay with the program.
    if (auto* field = qobject_cast<QAbstractSpinBox*>(watched)) {
        if (e->key() == Qt::Key_Escape) {
            field->clearFocus();
            return true;
        }
        const bool editing = e->matches(QKeySequence::Copy) || e->matches(QKeySequence::Paste) ||
                             e->matches(QKeySequence::Cut) || e->matches(QKeySequence::SelectAll) ||
                             (e->matches(QKeySequence::Undo) && field->findChild<QLineEdit*>()->isUndoAvailable());
        const bool program = e->key() == Qt::Key_Tab || (e->modifiers() & (Qt::ControlModifier | Qt::AltModifier) && !editing);
        if (!program) {
            // Handed over here: a key the field does not use must not travel on and become a shortcut.
            field->event(e);
            // After Enter the keys belong to the player again.
            if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) field->clearFocus();
            e->accept();  // an ignored key would still be offered to the parent
            return true;
        }
    }
    return key(e);
}

void Ui::askSecondScreen(QScreen* screen) {
    auto* content = new QWidget;
    content->setObjectName("bar");
    content->setAttribute(Qt::WA_StyledBackground);
    auto* column = new QVBoxLayout(content);
    column->setContentsMargins(24, 18, 24, 18);
    const QSize size = screen->size() * screen->devicePixelRatio();
    auto* details = new QLabel(QStringLiteral("%1, %2 × %3, %4")
                                   .arg(screen->model().isEmpty() ? screen->name() : screen->model())
                                   .arg(size.width())
                                   .arg(size.height())
                                   .arg(size.width() >= size.height() ? T("landscape") : T("portrait")));
    details->setObjectName("dim");
    column->addWidget(details);
    column->addSpacing(6);
    column->addWidget(new QLabel(T("Move the picture there?")));
    auto* buttons = new QHBoxLayout;
    column->addLayout(buttons);
    buttons->addStretch();
    const auto add = [&](const char* text, bool move, Settings::SecondScreen remember) {
        auto* b = new QPushButton(T(text));
        b->setFocusPolicy(Qt::NoFocus);
        buttons->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, screen, move, remember] {
            core_->settings().secondScreen = remember;
            if (move) core_->settings().outputScreen = screen->name();
            core_->saveLater();
            prompt_->hide();
            if (move) setOutput(screen);
        });
    };
    add("Yes", true, Settings::SecondScreen::Ask);
    add("Always", true, Settings::SecondScreen::Always);
    buttons->itemAt(buttons->count() - 1)->widget()->setToolTip(T("Now and every time, without asking"));
    add("No", false, Settings::SecondScreen::Ask);
    delete prompt_;
    prompt_ = overlay(content, T("Second screen detected"));
    prompt_->adjustSize();
    // The question is asked while the picture is still on the primary screen.
    const QRect s = area();
    prompt_->resize(std::max(420, prompt_->width()), prompt_->height());
    prompt_->move(s.center() - prompt_->rect().center());
    applyLook();
    prompt_->show();
    video_->setCursor(Qt::ArrowCursor);
}

QList<QWidget*> Ui::visibleWindows() const {
    QList<QWidget*> windows;
    for (QWidget* w : {bar_, playlist_, adjust_, settings_, prompt_})
        if (w && w->isVisible()) windows << w;
    return windows;
}
