#include "app/ControlBar.h"

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QScreen>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include "app/Shortcuts.h"
#include "app/Theme.h"
#include "core/Lang.h"
#include "media/MpvPlayer.h"

ControlBar::ControlBar(AppCore* core, bool withHide, QWidget* parent) : QWidget(parent), core_(core) {
    setObjectName("bar");
    setAttribute(Qt::WA_StyledBackground);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(16, 8, 16, 12);
    column->setSpacing(6);
    // Position, In and Out of the current file, volume.
    auto* top = new QHBoxLayout;
    top->setSpacing(6);
    column->addLayout(top);
    const auto mark = [this](Action action) {
        auto* b = new QPushButton;
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QAbstractButton::clicked, this, [this, action] { core_->command(action); });
        return b;
    };
    in_ = mark(Action::MarkIn);
    out_ = mark(Action::MarkOut);
    clear_ = mark(Action::ClearMarks);
    in_->setCheckable(true);
    out_->setCheckable(true);
    seek_ = new SeekBar;
    top->addWidget(in_);
    top->addWidget(seek_, 1);
    top->addWidget(out_);
    top->addWidget(clear_);
    top->addSpacing(18);
    auto* caption = new QLabel(T("Volume").toUpper());
    caption->setObjectName("dim");
    top->addWidget(caption);
    volume_ = new Fader;
    volume_->setRange(0, 100);
    volume_->setFixedWidth(160);
    top->addWidget(volume_);
    percent_ = new QLabel;
    percent_->setFixedWidth(38);
    top->addWidget(percent_);
    auto* loudness = new QPushButton(T("Reset"));
    loudness->setObjectName("reset");
    loudness->setFocusPolicy(Qt::NoFocus);
    top->addWidget(loudness);
    connect(loudness, &QPushButton::clicked, this, [this] { core_->setVolume(Settings{}.volume); });
    connect(seek_, &SeekBar::seek, this, [this](double s) { core_->engine()->seekTo(s); });
    connect(volume_, &QSlider::valueChanged, this, [this](int v) { core_->setVolume(v); });

    // Groups of buttons, spread over the whole width.
    auto* row = new QHBoxLayout;
    row->setSpacing(4);
    column->addLayout(row);
    const auto group = [this, row](QColor tint, std::initializer_list<Action> actions) {
        if (row->count()) {
            row->addSpacing(12);  // the least that keeps two groups apart
            row->addStretch(1);
        }
        for (Action a : actions) add(row, a)->setTint(tint);
    };
    group(QColor(0x9aa8bd), {Action::OpenFiles});
    group(QColor(0x4aa3f0), {Action::PlayStop, Action::Pause, Action::Previous, Action::Back, Action::Forward, Action::Next, Action::Loop,
           Action::Playlist});
    group(QColor(0xb98be0), {Action::Colour, Action::Geometry});
    group(QColor(0x34c2b0), {Action::Mute, Action::VolumeDown, Action::VolumeUp});
    // Full screen, and where the picture goes: one button for every connected monitor.
    group(QColor(0xdcb354), {Action::FullScreen, Action::Monitor1, Action::Monitor2, Action::Monitor3, Action::Monitor4});
    if (withHide) group(QColor(0x8c8c8c), {Action::ToggleUi});
    group(QColor(0xe06060), {Action::Quit});

    connect(core_, &AppCore::changed, this, &ControlBar::refresh);
    connect(core_, &AppCore::pictureChanged, this, &ControlBar::refresh);  // moved to another monitor
    connect(qApp, &QGuiApplication::screenAdded, this, &ControlBar::refresh);
    connect(qApp, &QGuiApplication::screenRemoved, this, &ControlBar::refresh, Qt::QueuedConnection);
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] {
        if (!isVisible()) return;
        MpvPlayer* p = core_->engine()->current();
        const Trim trim = core_->engine()->trim();
        seek_->set(p->position(), p->duration(), trim.in, trim.out);
    });
    timer->start(100);
    refresh();
}

ControlButton* ControlBar::add(QHBoxLayout* row, Action action) {
    auto* b = new ControlButton;
    row->addWidget(b);
    buttons_.append({action, b});
    connect(b, &QAbstractButton::clicked, this, [this, action] { core_->command(action); });
    return b;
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
                      : s.loop == Engine::Loop::One || core_->single() ? T("Loop: file")
                                                                        : T("Loop: list");
            if (s.loop != Engine::Loop::Off) accent = Theme::orange;
            break;
        case Action::Mute:
            icon = Icon::Mute;
            caption = T("Mute");
            if (s.muted) accent = Theme::red;
            break;
        case Action::VolumeDown: icon = Icon::VolumeDown; caption = T("Quieter"); break;
        case Action::VolumeUp: icon = Icon::VolumeUp; caption = T("Louder"); break;
        case Action::Playlist: icon = Icon::Playlist; caption = T("Playlist"); break;
        case Action::Colour: icon = Icon::Colour; caption = T("Colour"); break;
        case Action::Geometry: icon = Icon::Geometry; caption = T("Geometry"); break;
        case Action::FullScreen: icon = Icon::FullScreen; caption = T("Full screen"); break;
        case Action::ToggleUi: icon = Icon::Hide; caption = T("Hide"); break;
        case Action::Monitor1:
        case Action::Monitor2:
        case Action::Monitor3:
        case Action::Monitor4: {
            const int n = static_cast<int>(action) - static_cast<int>(Action::Monitor1);
            const QList<QScreen*> screens = QGuiApplication::screens();
            button->setVisible(n < screens.size());
            if (n >= screens.size()) continue;
            const QScreen* screen = screens[n];
            const QSize size = screen->size() * screen->devicePixelRatio();
            icon = Icon::Monitor;
            caption = T("Monitor") + ' ' + QString::number(n + 1);
            if (screen->name() == core_->screenName()) accent = Theme::orange;
            button->setToolTip(QStringLiteral("%1: %2, %3 × %4")
                                   .arg(T("Move the picture here"),
                                        screen->model().isEmpty() ? screen->name() : screen->model())
                                   .arg(size.width())
                                   .arg(size.height()));
            button->set(icon, caption, Shortcuts::label(action));
            button->setAccent(accent);
            continue;
        }
        default: break;
        }
        button->set(icon, caption, Shortcuts::label(action));
        button->setAccent(accent);
        // A file opened on its own has no list to walk through.
        button->setVisible(!(core_->single() && (action == Action::Playlist || action == Action::Previous ||
                                                  action == Action::Next)));
    }
    const QSignalBlocker block(volume_);
    volume_->setValue(s.volume);
    percent_->setText(QStringLiteral("%1%").arg(s.volume));
    const Trim trim = e->trim();
    const auto text = [](const char* name, Action action) { return T(name) + "  (" + Shortcuts::label(action) + ")"; };
    in_->setText(text("In point", Action::MarkIn));
    out_->setText(text("Out point", Action::MarkOut));
    clear_->setText(text("Clear In/Out", Action::ClearMarks));
    in_->setChecked(trim.in > 0);
    out_->setChecked(trim.out > 0);
}
