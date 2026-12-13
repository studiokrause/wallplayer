#include "app/ScreensPopup.h"

#include <QGuiApplication>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>

#include "app/Shortcuts.h"
#include "core/Displays.h"
#include "core/Lang.h"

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
        auto* b = new QPushButton(QStringLiteral("%1   %2      %3\n%4")
                                      .arg(n + 1)
                                      .arg(screen->model().isEmpty() ? screen->name() : screen->model(),
                                           Shortcuts::label(action), facts.join(QStringLiteral(", "))));
        b->setFocusPolicy(Qt::NoFocus);
        b->setCheckable(true);
        b->setChecked(picture);
        b->setToolTip(T("Move the picture here"));
        b->setStyleSheet(QStringLiteral("text-align:left; padding:7px 14px; font-size:12px;"));
        column->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, core, action] {
            close();
            core->command(action);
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
    move(std::clamp(top.x() - width() / 2, s.left() + 4, std::max(s.left() + 4, s.right() - width() - 4)),
         std::max(s.top() + 4, top.y() - height() - 14));
    show();
}
