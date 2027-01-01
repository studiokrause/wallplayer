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

#include "app/PanelWindow.h"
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

    // The panel on the first screen with the windows over it.
    const auto panelShot = [&ui, dir](const QString& file) {
        for (QWidget* top : QApplication::topLevelWidgets())
            if (top->isVisible() && dynamic_cast<PanelWindow*>(top)) {
                QImage image = top->grab().toImage();
                QPainter p(&image);
                for (QWidget* w : ui.visibleWindows())
                    if (w != top) p.drawPixmap(w->geometry().topLeft() - top->mapToGlobal(QPoint(0, 0)), w->grab());
                p.end();
                image.save(dir + "/" + file + ".png");
                return;
            }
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
        {1500, [panelShot] { panelShot("7-panel"); }},
        {300,
         [&core] {
             // Masks as they are set up: seen through, over the picture in the preview.
             mask::Set set;
             mask::Shape band = mask::rectangle("Band");
             band.box = {0.05, 0.64, 0.9, 0.28};
             band.feather = 30;
             mask::Shape window = mask::ellipse("Window");
             window.additive = true;
             window.box = {0.42, 0.56, 0.16, 0.3};
             mask::Shape roof = mask::rectangle("Roof");
             roof.box = {-0.1, -0.15, 0.5, 0.3};
             roof.rotate(-12, roof.box.center(), 16.0 / 9);
             set.shapes << band << window << roof;
             core.setMasks(set);
             core.setMaskDisplay(mask::Display::Translucent);
             core.command(Action::Masks);
         }},
        {2000, [panelShot] { panelShot("9-masks"); }},
        {300,
         [&core] {
             core.setMasks({});
             core.setMaskDisplay(mask::Display::On);
             core.command(Action::Masks);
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
