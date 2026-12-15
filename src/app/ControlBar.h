#pragma once
#include <QElapsedTimer>
#include <QPointer>
#include <QWidget>
#include <functional>

#include "app/Widgets.h"
#include "core/AppCore.h"

// The bottom bar: position, transport, loop, volume and the panels.
class ControlBar : public QWidget {
public:
    // withHide: the overlay over the video can be hidden, the fixed panel cannot.
    ControlBar(AppCore* core, bool withHide, QWidget* parent = nullptr);
    // Puts the button groups into as many rows as this width needs; true if that changed.
    bool arrange(int width);
    // All buttons in one column. The position bar with the marks and the volume is then a widget of its own,
    // line(), for another place of the window.
    void setColumn(bool on);
    QWidget* line() const { return line_; }
    std::function<void()> rowsChanged;

protected:
    void resizeEvent(class QResizeEvent* e) override;

private:
    void refresh();
    void stack(int room);  // the volume under the position bar where they do not fit side by side
    void clearRows();
    void showState(ControlButton* button);  // of the "Screens" button
    void openScreens(ControlButton* button);

    AppCore* core_;
    bool withHide_;
    SeekBar* seek_;
    Fader* volume_;
    class QLabel* percent_;
    class QPushButton *in_, *out_, *clear_, *mute_;
    QList<std::pair<Action, ControlButton*>> buttons_;
    class QVBoxLayout* rows_;
    QList<QList<ControlButton*>> groups_;
    QList<int> shape_;  // groups in each row
    class QHBoxLayout* top_;
    QPushButton* fullVolume_;
    QWidget* loudness_;  // the volume gets a line of its own when the position bar needs the room
    QWidget* line_;
    bool stacked_ = false, column_ = false;
    QList<QStringList> duplicated_;  // monitors that show the same picture
    int tick_ = 0;
    QPointer<QWidget> screens_;   // the open list of monitors
    QElapsedTimer screensGone_;   // since it was closed
    bool screensClosing_ = false;  // this click on the button is the one that closes the list
};
