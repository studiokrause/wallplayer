#include "app/ScreensPopup.h"

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>

#include "app/Shortcuts.h"
#include "app/Theme.h"
#include "app/Widgets.h"
#include "core/Displays.h"
#include "core/Lang.h"

namespace {
// A large number or icon, and two lines of text beside it.
class WideButton : public QPushButton {
public:
    WideButton(const QString& number, Icon icon, const QString& title, const QString& facts, const QString& key, bool chosen) {
        setFocusPolicy(Qt::NoFocus);
        setCheckable(chosen);
        setChecked(chosen);
        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(10, 6, 14, 6);
        row->setSpacing(12);
        const auto label = [this, chosen](const QString& text, const char* style) {
            auto* l = new QLabel(text, this);
            l->setAttribute(Qt::WA_TransparentForMouseEvents);
            l->setStyleSheet(QStringLiteral("background:transparent; color:%1; %2").arg(chosen ? "#151515" : "#e6e6e6", style));
            return l;
        };
        auto* mark = label(number, "font-size:34px; font-weight:800;");
        if (number.isEmpty()) mark->setPixmap(iconOf(icon, Theme::t1, 30));
        mark->setFixedSize(44, 42);
        mark->setAlignment(Qt::AlignCenter);
        row->addWidget(mark);
        auto* lines = new QVBoxLayout;
        lines->setSpacing(1);
        lines->addStretch();
        lines->addWidget(label(title, "font-size:13px; font-weight:700;"));
        if (!facts.isEmpty()) lines->addWidget(label(facts, "font-size:11px;"));
        lines->addStretch();
        row->addLayout(lines, 1);
        row->addSpacing(10);
        row->addWidget(label(key, "font-size:11px; font-weight:600;"));
    }
    QSize sizeHint() const override { return layout()->sizeHint(); }
    QSize minimumSizeHint() const override { return sizeHint(); }
};
}  // namespace

ScreensPopup::ScreensPopup(AppCore* core, const QList<QStringList>& duplicated, QWidget* parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint) {
    setObjectName("bar");
    setAttribute(Qt::WA_StyledBackground);
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_NoMouseReplay);  // a click outside only closes, also on the button itself
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(10, 10, 10, 10);
    column->setSpacing(4);

    const QList<QScreen*> screens = QGuiApplication::screens();
    for (int n = 0; n < screens.size() && n < 4; ++n) {  // as many as there are shortcuts
        const QScreen* screen = screens[n];
        const QSize size = screen->size() * screen->devicePixelRatio();
        const bool picture = screen->name() == core->screenName();
        const Action action = static_cast<Action>(static_cast<int>(Action::Monitor1) + n);
        QStringList facts{QStringLiteral("%1 × %2").arg(size.width()).arg(size.height()),
                          size.width() >= size.height() ? T("landscape") : T("portrait")};
        if (screen == QGuiApplication::primaryScreen()) facts << T("main screen");
        if (picture) facts << T("picture here");
        auto* b = new WideButton(QString::number(n + 1), Icon::Monitor, screen->model().isEmpty() ? screen->name() : screen->model(),
                                 facts.join(QStringLiteral(", ")), Shortcuts::label(action), picture);
        b->setToolTip(T("Move the picture here"));
        column->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, core, action] {
            close();
            core->command(action);
        });
    }
    // On another monitor the picture is always full screen.
    if (core->screenName() == QGuiApplication::primaryScreen()->name()) {
        auto* full = new WideButton({}, Icon::FullScreen, T("Full screen or a window"), {}, Shortcuts::label(Action::FullScreen), false);
        column->addWidget(full);
        connect(full, &QPushButton::clicked, this, [this, core] {
            close();
            core->command(Action::FullScreen);
        });
    }
    if (duplicated.isEmpty()) return;

    for (const QStringList& group : duplicated) {
        auto* note = new QLabel(T("Duplicated, showing the same picture:") + '\n' + group.join(QStringLiteral(" + ")));
        note->setContentsMargins(4, 6, 4, 0);
        column->addWidget(note);
    }
    auto* extend = new QPushButton(T("Extend desktop"));
    extend->setFocusPolicy(Qt::NoFocus);
    extend->setToolTip(T("Gives every monitor its own picture, as Win+P, Extend"));
    column->addWidget(extend);
    connect(extend, &QPushButton::clicked, this, [this] {
        close();
        if (!Displays::extend()) {
            QMessageBox box(QMessageBox::Warning, "WallPlayer", T("Windows could not extend the desktop."));
            box.setWindowFlag(Qt::WindowStaysOnTopHint);
            box.exec();
        }
    });
}

void ScreensPopup::hideEvent(QHideEvent* e) {
    QWidget::hideEvent(e);
    if (closed) closed();
}

void ScreensPopup::openAbove(const QWidget* button) {
    adjustSize();
    const QPoint top = button->mapToGlobal(QPoint(button->width() / 2, 0));
    const QRect s = button->screen()->geometry();
    if (button->width() > button->height() * 3) {  // in a column of buttons: beside it
        const QPoint left = button->mapToGlobal(QPoint(0, 0));
        move(std::max(s.left() + 4, left.x() - width() - 14),
             std::clamp(left.y(), s.top() + 4, std::max(s.top() + 4, s.bottom() - height() - 4)));
        show();
        return;
    }
    move(std::clamp(top.x() - width() / 2, s.left() + 4, std::max(s.left() + 4, s.right() - width() - 4)),
         std::max(s.top() + 4, top.y() - height() - 14));
    show();
}
