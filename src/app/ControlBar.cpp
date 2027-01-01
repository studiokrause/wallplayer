#include "app/ControlBar.h"

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QScreen>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QTimer>
#include <QVBoxLayout>

#include "app/ScreensPopup.h"
#include "app/Shortcuts.h"
#include "app/Theme.h"
#include "core/Displays.h"
#include "core/Lang.h"
#include "media/MpvPlayer.h"

ControlBar::ControlBar(AppCore* core, bool withHide, QWidget* parent)
    : QWidget(parent), core_(core), withHide_(withHide) {
    setObjectName("bar");
    setAttribute(Qt::WA_StyledBackground);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(16, 8, 16, 12);
    column->setSpacing(6);
    // Position, In and Out of the current file, volume.
    line_ = new QWidget(this);
    line_->setObjectName("bar");
    line_->setAttribute(Qt::WA_StyledBackground);
    auto* lines = new QVBoxLayout(line_);
    lines->setContentsMargins(0, 0, 0, 0);
    lines->setSpacing(6);
    column->addWidget(line_);
    auto* top = new QHBoxLayout;
    top->setSpacing(6);
    lines->addLayout(top);
    const auto mark = [this](Action action) {
        auto* b = new QPushButton;
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QAbstractButton::clicked, this, [this, action] { core_->command(action); });
        return b;
    };
    in_ = mark(Action::MarkIn);
    out_ = mark(Action::MarkOut);
    clear_ = mark(Action::ClearMarks);
    in_->setToolTip(T("Play this file from the current moment"));
    out_->setToolTip(T("End this file at the current moment"));
    clear_->setToolTip(T("Play the whole file again"));
    in_->setCheckable(true);
    out_->setCheckable(true);
    seek_ = new SeekBar;
    top->addWidget(in_);
    top->addWidget(seek_, 1);
    top->addWidget(out_);
    top->addWidget(clear_);
    top_ = top;
    loudness_ = new QWidget;
    auto* sound = new QHBoxLayout(loudness_);
    sound->setContentsMargins(12, 0, 0, 0);
    sound->setSpacing(6);
    top->addWidget(loudness_);
    mute_ = mark(Action::Mute);
    mute_->setObjectName("mute");
    mute_->setCheckable(true);
    mute_->setIcon(iconOf(Icon::Mute, Theme::t1, 16));
    sound->addWidget(mute_);
    auto* caption = new QLabel(T("Volume").toUpper());
    caption->setObjectName("dim");
    sound->addWidget(caption);
    volume_ = new Fader;
    volume_->setRange(0, 100);
    volume_->setFixedWidth(160);
    volume_->setToolTip(T("Drag with the right button: ten times finer"));
    sound->addWidget(volume_);
    percent_ = new QLabel;
    percent_->setFixedWidth(38);
    sound->addWidget(percent_);
    fullVolume_ = new QPushButton(T("Reset"));
    fullVolume_->setObjectName("reset");
    fullVolume_->setFocusPolicy(Qt::NoFocus);
    sound->addWidget(fullVolume_);
    connect(fullVolume_, &QPushButton::clicked, this, [this] { core_->setVolume(Settings{}.volume); });
    connect(seek_, &SeekBar::seek, this, [this](double s) { core_->engine()->seekTo(s); });
    connect(seek_, &SeekBar::markHeld, this, [this] { core_->holdMark(); });
    connect(seek_, &SeekBar::markMoved, this, [this](double s) { core_->moveMark(s); });
    connect(seek_, &SeekBar::markDropped, this, [this](bool out, double s) { core_->dropMark(out, s); });
    seek_->setToolTip(T("Click or drag to move; the In and Out marks can be dragged too"));
    connect(volume_, &QSlider::valueChanged, this, [this](int v) { core_->setVolume(v); });

    // Groups of buttons, spread over the whole width; a narrow (portrait) screen gets more rows.
    rows_ = new QVBoxLayout;
    rows_->setSpacing(6);
    column->addLayout(rows_);
    column->setSizeConstraint(QLayout::SetNoConstraint);
    setMinimumWidth(320);
    const auto group = [this](QColor tint, const QList<Action>& actions) {
        QList<ControlButton*> members;
        for (Action action : actions) {
            auto* b = new ControlButton(this);
            b->setTint(tint);
            buttons_.append({action, b});
            connect(b, &QAbstractButton::clicked, this, [this, action, b] {
                if (action == Action::Screens)
                    openScreens(b);
                else
                    core_->command(action);
            });
            // Windows may hand the click that closed the list on to the button: it must not reopen it.
            if (action == Action::Screens)
                connect(b, &QAbstractButton::pressed, this, [this] {
                    screensClosing_ = screens_ || (screensGone_.isValid() && screensGone_.elapsed() < 100);
                });
            members << b;
        }
        groups_ << members;
    };
    // Only what is needed during a show. Everything else has a place in the windows, and a key.
    group(QColor(0x9aa8bd), {Action::OpenFiles});
    // The list is always open on the two-screen panel: no button for it there.
    QList<Action> playback{Action::PlayStop, Action::Pause, Action::Previous, Action::Back, Action::Forward,
                           Action::Next, Action::Loop};
    if (withHide) playback << Action::Playlist;
    group(QColor(0x4aa3f0), playback);
    group(QColor(0xb98be0), {Action::Colour, Action::Geometry, Action::Masks, Action::TestCard, Action::Blackout});
    group(QColor(0xdcb354), {Action::Screens});
    if (withHide) group(QColor(0x8c8c8c), {Action::ToggleUi});
    group(QColor(0xe06060), {Action::Quit});
    group(QColor(0x8c8c8c), {Action::AppSettings});

    connect(core_, &AppCore::changed, this, &ControlBar::refresh);
    connect(core_, &AppCore::shortcutsChanged, this, &ControlBar::refresh);
    connect(core_, &AppCore::pictureChanged, this, &ControlBar::refresh);  // moved to another monitor
    connect(core_, &AppCore::masksChanged, this, &ControlBar::refresh);
    connect(qApp, &QGuiApplication::screenAdded, this, &ControlBar::refresh);
    connect(qApp, &QGuiApplication::screenRemoved, this, &ControlBar::refresh, Qt::QueuedConnection);
    duplicated_ = Displays::duplicated();
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] {
        if (!isVisible()) return;
        if (column_) stack(line_->width() - 32);  // it is resized apart from this widget
        // Duplicating (Win+P) does not always tell the program: look once a second.
        if (++tick_ % 10 == 0) {
            if (const auto now = Displays::duplicated(); now != duplicated_) {
                duplicated_ = now;
                refresh();
            }
        }
        MpvPlayer* p = core_->engine()->current();
        const Trim trim = core_->engine()->trim();
        seek_->set(p->position(), p->duration(), trim.in, trim.out, core_->endsSoon());
    });
    timer->start(100);
    refresh();
}

void ControlBar::showState(ControlButton* button) {
    const QList<QScreen*> screens = QGuiApplication::screens();
    int picture = 1;
    for (int i = 0; i < screens.size(); ++i)
        if (screens[i]->name() == core_->screenName()) picture = i + 1;
    button->setState(duplicated_.isEmpty() ? T("picture: %1").arg(picture) : T("duplicated"));
    button->setAccent(duplicated_.isEmpty() ? QColor() : Theme::amber);
}

void ControlBar::openScreens(ControlButton* button) {
    if (screensClosing_) {
        if (screens_) screens_->close();
        screensClosing_ = false;
        return;
    }
    duplicated_ = Displays::duplicated();
    refresh();
    auto* list = new ScreensPopup(core_, duplicated_, this);
    screens_ = list;
    list->closed = [this] {
        screens_ = nullptr;
        screensGone_.start();
    };
    list->openAbove(button);
}

void ControlBar::clearRows() {
    while (QLayoutItem* old = rows_->takeAt(0)) delete old;  // the buttons stay
}

void ControlBar::setColumn(bool on) {
    if (column_ == on) return;
    column_ = on;
    clearRows();
    shape_.clear();
    auto* column = static_cast<QVBoxLayout*>(layout());
    column->setContentsMargins(on ? 10 : 16, 8, on ? 10 : 16, on ? 10 : 12);
    line_->setMinimumWidth(on ? 560 : 0);  // the volume goes to a second row, see stack()
    line_->layout()->setContentsMargins(on ? 16 : 0, on ? 8 : 0, on ? 16 : 0, on ? 8 : 0);
    if (on) {
        column->removeWidget(line_);
    } else {
        column->insertWidget(0, line_);
        setMinimumWidth(320);
        setMaximumWidth(QWIDGETSIZE_MAX);
    }
    for (const auto& [action, button] : buttons_) button->setFlat(on);
    rows_->setSpacing(on ? 4 : 6);
    if (on) {
        for (int i = 0; i < groups_.size(); ++i) {
            // Close and Settings at the bottom, away from what is pressed during a show.
            if (i == groups_.size() - 2) rows_->addStretch(1);
            if (i) rows_->addSpacing(6);
            for (ControlButton* b : std::as_const(groups_[i])) rows_->addWidget(b);
        }
    }
    arrange(width());
}

void ControlBar::stack(int room) {
    // The position bar needs some length to be of use.
    const int beside = in_->sizeHint().width() + out_->sizeHint().width() + clear_->sizeHint().width() +
                       loudness_->sizeHint().width() + 360;
    const bool stacked = beside > room;
    if (stacked == stacked_) return;
    auto* lines = static_cast<QVBoxLayout*>(line_->layout());
    if (stacked) {
        top_->removeWidget(loudness_);
        lines->addWidget(loudness_, 0, Qt::AlignRight);
    } else {
        lines->removeWidget(loudness_);
        top_->addWidget(loudness_);
    }
    stacked_ = stacked;
}

bool ControlBar::arrange(int width) {
    if (column_) {
        int widest = 0;
        for (const auto& [action, button] : buttons_) widest = std::max(widest, button->sizeHint().width());
        setFixedWidth(widest + 20);
        stack(line_->width() - 32);
        return false;
    }
    constexpr int apart = 12;  // the least that keeps two groups apart
    const int room = width - 32;
    QList<int> widths;
    for (const auto& group : groups_) {
        int wide = -4;
        for (const ControlButton* b : group)
            if (!b->isHidden()) wide += b->minimumSizeHint().width() + 4;
        widths << wide;
    }
    QList<int> shape;
    int used = 0;
    for (int i = 0; i < widths.size(); ++i) {
        int wide = widths[i], count = 1;
        // Hide, Close and Settings stay together: none should be left alone in a row.
        if (i == widths.size() - (withHide_ ? 3 : 2)) {
            while (i + 1 < widths.size()) {
                wide += apart + widths[++i];
                ++count;
            }
        }
        if (shape.isEmpty() || used + apart + wide > room) {
            shape << count;
            used = wide;
        } else {
            shape.last() += count;
            used += apart + wide;
        }
    }
    const bool was = stacked_;
    stack(room);
    if (shape == shape_ && stacked_ == was) return false;
    shape_ = shape;
    clearRows();
    int next = 0;
    for (int count : shape) {
        auto* row = new QHBoxLayout;
        row->setSpacing(0);
        rows_->addLayout(row);
        if (count == 1 && shape.size() > 1) row->addStretch(1);
        for (int i = 0; i < count; ++i) {
            if (i) {
                row->addSpacing(apart);
                row->addStretch(1);
            }
            auto* group = new QHBoxLayout;
            group->setSpacing(4);
            row->addLayout(group);
            for (ControlButton* b : groups_[next]) group->addWidget(b);
            ++next;
        }
        if (count == 1 && shape.size() > 1) row->addStretch(1);
    }
    layout()->invalidate();
    layout()->activate();
    updateGeometry();
    return true;
}

void ControlBar::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    if (arrange(e->size().width()) && rowsChanged) rowsChanged();
}

void ControlBar::refresh() {
    const Engine* e = core_->engine();
    const Settings& s = core_->settings();
    const bool playing = e->playing(), paused = e->paused();
    for (const auto& [action, button] : buttons_) {
        Icon icon = Icon::Play;
        QString caption;
        QColor accent;
        switch (action) {
        case Action::Quit: icon = Icon::Close; caption = T("Close"); break;
        case Action::AppSettings: icon = Icon::Gear; caption = T("Settings"); break;
        case Action::OpenFiles: icon = Icon::Open; caption = T("Open"); break;
        case Action::PlayStop:
            icon = playing && !paused ? Icon::Stop : Icon::Play;
            caption = playing && !paused ? T("Stop") : T("Play");
            if (playing && !paused) accent = Theme::green;
            break;
        case Action::Pause:
            icon = Icon::Pause;
            caption = T("Pause");
            if (paused) accent = Theme::amber;
            break;
        case Action::Back: icon = Icon::Back; caption = T("Back 5 s"); break;
        case Action::Forward: icon = Icon::Forward; caption = T("Fwd 5 s"); break;
        case Action::Previous: icon = Icon::Previous; caption = T("Previous"); break;
        case Action::Next: icon = Icon::Next; caption = T("Next"); break;
        case Action::Loop:
            icon = Icon::Loop;
            caption = s.loop == Engine::Loop::Off                     ? T("Loop off")
                      : s.loop == Engine::Loop::One ? T("Loop: file")
                                                                        : T("Loop: list");
            if (s.loop != Engine::Loop::Off) accent = Theme::orange;
            break;
        case Action::Playlist: icon = Icon::Playlist; caption = T("Playlist"); break;
        case Action::Colour: icon = Icon::Sliders; caption = T("Colour"); break;
        case Action::Geometry: icon = Icon::Corners; caption = T("Geometry"); break;
        case Action::Masks:
            icon = Icon::Masks;
            caption = T("Masks");
            // Outlines and see-through masks are for setting up: the button warns until the show.
            if (s.maskDisplay == mask::Display::Outlines || s.maskDisplay == mask::Display::Translucent) accent = Theme::orange;
            break;
        case Action::TestCard:
            icon = Icon::TestCard;
            caption = core_->testCard() == render::TestCard::Grid     ? T("Grid")
                      : core_->testCard() == render::TestCard::Colour ? T("Colours")
                                                                      : T("Test card");
            if (core_->testCard() != render::TestCard::None) accent = Theme::orange;
            break;
        case Action::Blackout:
            icon = Icon::Blackout;
            caption = T("Blackout");
            if (core_->blackout()) accent = Theme::red;
            break;
        case Action::ToggleUi: icon = Icon::Hide; caption = T("Hide"); break;
        case Action::Screens:
            button->set(Icon::Monitor, T("Screens"), {});
            button->setToolTip(T("Move the picture to another monitor"));
            showState(button);
            continue;
        default: break;
        }
        // One button plays and stops, two keys do; the pause key also plays.
        const Action keyed = action == Action::PlayStop ? (playing && !paused ? Action::Stop : Action::PlayPause)
                             : action == Action::Pause  ? Action::PlayPause
                                                        : action;
        button->set(icon, caption, Shortcuts::label(keyed));
        button->setAccent(accent);
        // Only where the caption does not say it all.
        const char* hint = nullptr;
        switch (action) {
        case Action::OpenFiles: hint = "Open a file or a playlist"; break;
        case Action::PlayStop:
            hint = playing && !paused ? "Stop and go back to the start of the file"
                   : paused           ? "Go on playing"
                                      : "Play from the start of the file";
            break;
        case Action::Pause: hint = "Freeze the picture; press again to go on"; break;
        case Action::Previous: hint = "Previous file on the list"; break;
        case Action::Next: hint = "Next file on the list"; break;
        case Action::Loop: hint = "Click to change: the whole list, one file, no loop"; break;
        case Action::Playlist: hint = "Add, remove and reorder files"; break;
        case Action::TestCard: hint = "Click to change: grid, colours, back to the video"; break;
        case Action::Masks: hint = "Black out parts of the picture with shapes and images"; break;
        case Action::Blackout: hint = "Fades the picture to black and back; playback and sound go on"; break;
        case Action::ToggleUi: hint = "Hide all controls; the same key or a double click brings them back"; break;
        default: break;
        }
        button->setToolTip(hint ? T(hint) : QString());
    }
    const QSignalBlocker block(volume_);
    volume_->setValue(s.volume);
    fullVolume_->setEnabled(s.volume != Settings{}.volume);
    percent_->setText(QStringLiteral("%1%").arg(s.volume));
    const Trim trim = e->trim();
    const auto text = [](const char* name, Action action) { return Shortcuts::withKey(T(name), action); };
    in_->setText(text("In point", Action::MarkIn));
    out_->setText(text("Out point", Action::MarkOut));
    clear_->setText(text("Clear In/Out", Action::ClearMarks));
    mute_->setText(QStringLiteral(" ") + text("Mute", Action::Mute));
    mute_->setChecked(s.muted);
    in_->setChecked(trim.in > 0);
    out_->setChecked(trim.out > 0);
    // Longer captions or another monitor can need another row.
    if (arrange(this->width()) && rowsChanged) rowsChanged();
}
