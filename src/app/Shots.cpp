#include "app/Shots.h"

#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QKeyEvent>
#include <QListWidget>
#include <QPainter>
#include <QScreen>
#include <QWidget>
#include <QTimer>
#include <functional>
#include <memory>

#include "app/Ui.h"
#include "app/VideoWindow.h"
#include "core/AppCore.h"
#include "core/Engine.h"
#include "render/RenderThread.h"

namespace {
struct Step {
    int wait;  // milliseconds before the step
    std::function<void()> run;
};
}  // namespace

void takeShots(const QString& dir, Ui& ui, AppCore& core, VideoWindow& video) {
    QDir().mkpath(dir);
    auto name = std::make_shared<QString>();
    // The video is read back from the GPU; the overlay windows are painted on top of it.
    QObject::connect(core.renderer(), &RenderThread::grabbed, qApp, [dir, name, &ui, &video](const QImage& frame) {
        QImage image = frame.convertToFormat(QImage::Format_RGB32);
        QPainter p(&image);
        for (QWidget* w : ui.visibleWindows()) {
            p.setOpacity(w->windowOpacity());
            p.drawPixmap(w->geometry().topLeft() - video.geometry().topLeft(), w->grab());
        }
        p.end();
        image.save(dir + '/' + *name + ".png");
    });
    const auto grab = [name, &core](const char* file) {
        *name = QString::fromLatin1(file);
        core.renderer()->requestGrab();
    };

    // Keys go through the same event filter as the keyboard.
    const auto press = [&video](int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        QKeyEvent event(QEvent::KeyPress, key, modifiers);
        QCoreApplication::sendEvent(&video, &event);
    };

    auto steps = std::make_shared<QList<Step>>(QList<Step>{
        {3500, [grab] { grab("1-clean"); }},
        {300,
         [&core, press] {
             press(Qt::Key_Tab);
             core.engine()->seekTo(3);  // In and Out on the playing file, set as with the keys
         }},
        {700, [press] { press(Qt::Key_I); }},
        {200, [&core] { core.engine()->seekTo(14); }},
        {700, [press] { press(Qt::Key_O); }},
        {200, [&core] { core.engine()->seekTo(7); }},
        {600, [grab] { grab("2-bar"); }},
        {300, [press] { press(Qt::Key_P); }},
        {200,
         [&ui] {
             for (QWidget* w : ui.visibleWindows())
                 if (auto* list = w->findChild<QListWidget*>())
                     for (int i : {1, 2}) list->item(i)->setCheckState(Qt::Checked);
         }},
        {3000, [grab] { grab("3-playlist"); }},  // thumbnails are made in the background
        {300,
         [&core, press] {
             press(Qt::Key_P);
             // Straight architectural lines show the distortion well.
             for (int i = 0; i < core.files().size(); ++i)
                 if (core.files()[i].contains("neon", Qt::CaseInsensitive)) core.playIndex(i);
             press(Qt::Key_G);
             const QPointF corner(0.9, 0.12);
             core.pointerPressed({1.0, 0.0});
             core.pointerMoved(corner);
             core.pointerReleased();
             core.pointerPressed({0.0, 0.0});
             core.pointerMoved({0.06, 0.05});
             core.pointerReleased();
             core.pointerPressed(corner);
             core.pointerReleased();
             press(Qt::Key_Left, Qt::ShiftModifier);  // 10 px, the crosshair follows
             qInfo("corner 2 after Shift+Left: %.5f", core.picture().geometry.corners[1].x());
         }},
        {1200, [grab] { grab("4-keystone"); }},
        {300, [press] { press(Qt::Key_C); }},
        {600, [grab] { grab("5-colour"); }},
        {300,
         [&ui] {
             ui.showBar(false);
             ui.askSecondScreen(QGuiApplication::screens().value(1, QGuiApplication::primaryScreen()));
         }},
        {600, [grab] { grab("6-second-screen"); }},
        {300,
         [&ui, &core] {
             ui.forcePanel();
             core.command(Action::Geometry);
         }},
        {1500,
         [&ui, dir] {
             for (QWidget* w : QApplication::topLevelWidgets())
                 if (w->isVisible() && w->width() > 1200 && w->height() > 700) w->grab().save(dir + "/7-panel.png");
             Q_UNUSED(ui);
         }},
        {300, [&core] { core.command(Action::AppSettings); }},
        {800,
         [&ui, dir] {
             for (QWidget* w : ui.visibleWindows())
                 if (w->findChild<QCheckBox*>() && w->width() < 900) w->grab().save(dir + "/8-settings.png");
         }},
        {300,
         [&core] {
             Picture p = core.picture();
             p.geometry.corners = geom::Geometry().corners;
             core.setPicture(p);
             core.command(Action::Quit);
         }},
    });
    auto run = std::make_shared<std::function<void(int)>>();
    *run = [steps, run](int i) {
        if (i >= steps->size()) return;
        QTimer::singleShot(steps->at(i).wait, qApp, [steps, run, i] {
            steps->at(i).run();
            (*run)(i + 1);
        });
    };
    (*run)(0);
}
