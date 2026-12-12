#pragma once
#include <QWindow>

#include "core/AppCore.h"

// The output: a plain window that Direct3D draws into.
class VideoWindow : public QWindow {
public:
    VideoWindow();
    void attach(AppCore* core) { core_ = core; }

protected:
    bool event(QEvent* e) override;

private:
    QPointF fraction(QPointF pos) const { return {pos.x() / width(), pos.y() / height()}; }

    AppCore* core_ = nullptr;
};
