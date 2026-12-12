#pragma once
#include <QWidget>
#include <functional>

#include "app/Widgets.h"
#include "core/AppCore.h"

// The bottom bar: position, transport, loop, volume and the panels.
class ControlBar : public QWidget {
public:
    // withHide: the overlay over the video can be hidden, the fixed panel cannot.
    ControlBar(AppCore* core, bool withHide, QWidget* parent = nullptr);

private:
    ControlButton* add(class QHBoxLayout* row, Action action);
    void refresh();

    AppCore* core_;
    SeekBar* seek_;
    Fader* volume_;
    class QLabel* percent_;
    class QPushButton *in_, *out_, *clear_;
    QList<std::pair<Action, ControlButton*>> buttons_;
};
