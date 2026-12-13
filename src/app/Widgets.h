#pragma once
#include <QIcon>
#include <QAbstractButton>
#include <QSlider>
#include <QWidget>
#include <algorithm>

QIcon linkIcon();  // two links of a chain, dark while the button is on

enum class Icon { Play, Stop, Pause, Back, Forward, Previous, Next, Loop, VolumeUp, VolumeDown, Mute, Playlist, Colour,
                  Geometry, FullScreen, Hide, Monitor, Open, Close, Gear };

// Icon, caption and keyboard shortcut in one button.
class ControlButton : public QAbstractButton {
public:
    explicit ControlButton(QWidget* parent = nullptr);
    void set(Icon icon, const QString& caption, const QString& shortcut);
    void setState(const QString& state);  // a line of status text in place of the shortcut
    void setAccent(const QColor& color);  // invalid = normal button
    void setTint(const QColor& color) { tint_ = color; }  // colour of the button's group
    // Icons, labels and keys are never scaled: a button may only get as narrow as its texts.
    QSize sizeHint() const override { return {std::max(82, need_), 66}; }
    QSize minimumSizeHint() const override { return {need_, 66}; }

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override { update(); }
    void leaveEvent(QEvent*) override { update(); }

private:
    Icon icon_ = Icon::Play;
    QString caption_, shortcut_;
    QColor accent_, tint_;
    int need_ = 56;
    bool state_ = false;
};

// Slider with a round knob; the line in the middle of the knob marks the exact value.
class Fader : public QSlider {
public:
    explicit Fader(QWidget* parent = nullptr);
    void setOrigin(int value) { origin_ = value; }  // the fill starts here (the neutral value)

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override { pick(e); }
    void mouseMoveEvent(QMouseEvent* e) override { pick(e); }
    void mouseReleaseEvent(QMouseEvent*) override {}

private:
    void pick(QMouseEvent* e);
    double x(int value) const;

    int origin_ = 0;
};

// Position bar: click or drag to seek.
class SeekBar : public QWidget {
    Q_OBJECT
public:
    explicit SeekBar(QWidget* parent = nullptr);
    // in, out: the part of the file that is played; out = 0 means up to the end.
    void set(double position, double duration, double in = 0, double out = 0);
    static QString time(double seconds);

signals:
    void seek(double seconds);
    void markHeld();
    void markMoved(double seconds);
    void markDropped(bool out, double seconds);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent*) override;

private:
    enum class Mark { None, In, Out };
    void pick(QMouseEvent* e);
    QRect track() const;
    double secondsAt(double x) const;
    Mark markAt(double x) const;  // the In or Out mark under the mouse

    double position_ = 0, duration_ = 0, in_ = 0, out_ = 0;
    Mark held_ = Mark::None;
};
