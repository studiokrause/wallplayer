#include "app/VideoWindow.h"

#include <QDragEnterEvent>
#include <QMimeData>
#include <QMouseEvent>

#include "render/RenderThread.h"

VideoWindow::VideoWindow() {
    setSurfaceType(QSurface::Direct3DSurface);
    setFlags(Qt::Window | Qt::FramelessWindowHint);
    setTitle(QStringLiteral("WallPlayer"));
    setCursor(Qt::BlankCursor);
}

bool VideoWindow::event(QEvent* e) {
    if (!core_) return QWindow::event(e);
    switch (e->type()) {
    case QEvent::Expose:
    case QEvent::Resize: core_->renderer()->redraw(); break;
    case QEvent::MouseButtonPress:
        core_->pointerPressed(fraction(static_cast<QMouseEvent*>(e)->position()));
        break;
    case QEvent::MouseMove: core_->pointerMoved(fraction(static_cast<QMouseEvent*>(e)->position())); break;
    case QEvent::MouseButtonRelease: core_->pointerReleased(); break;
    case QEvent::MouseButtonDblClick: core_->command(Action::ToggleUi); break;
    case QEvent::DragEnter:
    case QEvent::DragMove:
        static_cast<QDropEvent*>(e)->acceptProposedAction();
        return true;
    case QEvent::Drop: {
        auto* drop = static_cast<QDropEvent*>(e);
        QStringList paths;
        for (const QUrl& url : drop->mimeData()->urls())
            if (url.isLocalFile()) paths << url.toLocalFile();
        core_->addPaths(paths);
        drop->acceptProposedAction();
        return true;
    }
    case QEvent::Close:  // the program closes, or the person changes their mind
        e->ignore();
        core_->command(Action::Quit);
        return true;
    default: break;
    }
    return QWindow::event(e);
}
