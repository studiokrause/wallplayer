#include "app/Widgets.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

#include "app/Theme.h"

namespace {
// Icons are drawn into a 20 x 16 box around the centre.
void paintIcon(QPainter& p, Icon icon, QPointF c, const QColor& color) {
    p.save();
    p.translate(c);
    p.setRenderHint(QPainter::Antialiasing);
    const QPen line(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    const auto triangle = [&p](double x, double width, double h) {  // pointing right from x, or left if width < 0
        p.drawPolygon(QPolygonF{{x, -h}, {x + width, 0}, {x, h}});
    };
    const auto speaker = [&p] {
        p.drawPolygon(QPolygonF{{-10, -3}, {-6, -3}, {-1, -8}, {-1, 8}, {-6, 3}, {-10, 3}});
    };
    switch (icon) {
    case Icon::Play: triangle(-5, 12, 7); break;
    case Icon::Stop: p.drawRect(QRectF(-6, -6, 12, 12)); break;
    case Icon::Pause: p.drawRect(QRectF(-6, -7, 4, 14)); p.drawRect(QRectF(2, -7, 4, 14)); break;
    case Icon::Back: triangle(0, -9, 6); triangle(9, -9, 6); break;
    case Icon::Forward: triangle(-9, 9, 6); triangle(0, 9, 6); break;
    case Icon::Previous: p.drawRect(QRectF(-10, -6, 2.5, 12)); triangle(1, -8, 6); triangle(9, -8, 6); break;
    case Icon::Next: triangle(-9, 8, 6); triangle(-1, 8, 6); p.drawRect(QRectF(7.5, -6, 2.5, 12)); break;
    case Icon::Loop: {  // infinity
        QPainterPath eight;
        eight.moveTo(0, 0);
        eight.cubicTo(3, -4, 4.5, -6, 7, -6);
        eight.cubicTo(12.5, -6, 12.5, 6, 7, 6);
        eight.cubicTo(4.5, 6, 3, 4, 0, 0);
        eight.cubicTo(-3, -4, -4.5, -6, -7, -6);
        eight.cubicTo(-12.5, -6, -12.5, 6, -7, 6);
        eight.cubicTo(-4.5, 6, -3, 4, 0, 0);
        p.setPen(QPen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPath(eight);
        break;
    }
    case Icon::VolumeUp:
    case Icon::VolumeDown:
        speaker();
        p.setPen(line);
        p.drawLine(QPointF(3, 0), QPointF(10, 0));
        if (icon == Icon::VolumeUp) p.drawLine(QPointF(6.5, -3.5), QPointF(6.5, 3.5));
        break;
    case Icon::Mute:
        speaker();
        p.setPen(line);
        p.drawLine(QPointF(3, -4), QPointF(10, 4));
        p.drawLine(QPointF(10, -4), QPointF(3, 4));
        break;
    case Icon::Playlist:
        p.setPen(line);
        for (int y : {-6, 0, 6}) p.drawLine(QPointF(-4, y), QPointF(9, y));
        p.setPen(Qt::NoPen);
        for (int y : {-6, 0, 6}) p.drawEllipse(QPointF(-8, y), 1.5, 1.5);
        break;
    case Icon::Colour:
        p.setPen(line);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(0, 0), 7.5, 7.5);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPie(QRectF(-7.5, -7.5, 15, 15), 90 * 16, 180 * 16);
        break;
    case Icon::Geometry:
        p.setPen(line);
        p.setBrush(Qt::NoBrush);
        p.drawPolygon(QPolygonF{{-5, -6}, {7, -7}, {9, 7}, {-9, 5}});
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        for (const QPointF& q : {QPointF(-5, -6), QPointF(7, -7), QPointF(9, 7), QPointF(-9, 5)}) p.drawEllipse(q, 2, 2);
        break;
    case Icon::FullScreen:
        p.setPen(line);
        for (int sx : {-1, 1})
            for (int sy : {-1, 1}) {
                p.drawLine(QPointF(sx * 9, sy * 7), QPointF(sx * 4, sy * 7));
                p.drawLine(QPointF(sx * 9, sy * 7), QPointF(sx * 9, sy * 3));
            }
        break;
    case Icon::Close:
        p.setPen(QPen(color, 2.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(-7, -7), QPointF(7, 7));
        p.drawLine(QPointF(-7, 7), QPointF(7, -7));
        break;
    case Icon::Gear:
        p.setPen(QPen(color, 3, Qt::SolidLine, Qt::FlatCap));
        for (int tooth = 0; tooth < 8; ++tooth) {
            p.drawLine(QPointF(0, -5.5), QPointF(0, -8.5));
            p.rotate(45);
        }
        p.setPen(QPen(color, 2.4));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(0, 0), 4.8, 4.8);
        break;
    case Icon::Open:  // a folder
        p.setPen(line);
        p.setBrush(Qt::NoBrush);
        p.drawPolygon(QPolygonF{{-10, -7}, {-3, -7}, {0, -4}, {10, -4}, {10, 7}, {-10, 7}});
        break;
    case Icon::Monitor:
        p.setPen(line);
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(-10, -8, 20, 13), 2, 2);
        p.drawLine(QPointF(0, 5), QPointF(0, 8));
        p.drawLine(QPointF(-5, 8), QPointF(5, 8));
        break;
    case Icon::Hide:  // two chevrons pointing away
        p.setPen(QPen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{-8, -7}, {0, 0}, {8, -7}});
        p.drawPolyline(QPolygonF{{-8, 1}, {0, 8}, {8, 1}});
        break;
    }
    p.restore();
}

constexpr double knobRadius = 8;

void paintKnob(QPainter& p, QPointF c) {
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(0x0c, 0x0c, 0x0c), 1));
    p.setBrush(QColor(0xe4, 0xe4, 0xe4));
    p.drawEllipse(c, knobRadius, knobRadius);
    p.fillRect(QRectF(c.x() - 1, c.y() - 5, 2, 10), QColor(0x1a, 0x1a, 0x1a));
}
}  // namespace

QIcon linkIcon() {
    QIcon icon;
    for (const auto& [state, colour] : {std::pair{QIcon::Off, QColor(0xd6, 0xd6, 0xd6)}, {QIcon::On, QColor(0x15, 0x15, 0x15)}}) {
        QPixmap picture(64, 64);
        picture.fill(Qt::transparent);
        QPainter p(&picture);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(32, 32);
        p.rotate(-45);
        p.setPen(QPen(colour, 6.5, Qt::SolidLine, Qt::RoundCap));
        p.drawRoundedRect(QRectF(-28, -11, 34, 22), 11, 11);
        p.drawRoundedRect(QRectF(-6, -11, 34, 22), 11, 11);
        p.end();
        icon.addPixmap(picture, QIcon::Normal, state);
    }
    return icon;
}

Fader::Fader(QWidget* parent) : QSlider(Qt::Horizontal, parent) {
    setFocusPolicy(Qt::NoFocus);
    setMinimumHeight(22);
}

double Fader::x(int value) const {
    const double span = std::max(1, maximum() - minimum());
    return knobRadius + 1 + (value - minimum()) / span * (width() - 2 * (knobRadius + 1));
}

void Fader::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double y = height() / 2.0, left = x(minimum()), right = x(maximum()), at = x(value()), from = x(origin_);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x0e, 0x0e, 0x0e));
    p.drawRoundedRect(QRectF(left - 2, y - 2, right - left + 4, 4), 2, 2);
    p.fillRect(QRectF(std::min(from, at), y - 2, std::abs(at - from), 4), Theme::orange);
    if (origin_ > minimum() && origin_ < maximum()) p.fillRect(QRectF(from - 1, y - 7, 2, 14), Theme::t3);
    paintKnob(p, {at, y});
}

void Fader::pick(QMouseEvent* e) {
    const double f = (e->position().x() - x(minimum())) / (x(maximum()) - x(minimum()));
    setValue(minimum() + static_cast<int>(std::lround(std::clamp(f, 0.0, 1.0) * (maximum() - minimum()))));
}

ControlButton::ControlButton(QWidget* parent) : QAbstractButton(parent) {
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    setFocusPolicy(Qt::NoFocus);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void ControlButton::set(Icon icon, const QString& caption, const QString& shortcut) {
    icon_ = icon;
    caption_ = caption;
    shortcut_ = shortcut;
    state_ = false;
    const auto wide = [](const QString& text, QFont::Weight weight) {
        return int(std::ceil(QFontMetricsF(Theme::font(11, weight)).horizontalAdvance(text)));
    };
    need_ = std::max({56, wide(caption.toUpper(), QFont::Bold) + 8, wide(shortcut, QFont::DemiBold) + 18});
    updateGeometry();
    update();
}

void ControlButton::setState(const QString& state) {
    set(icon_, caption_, state);
    state_ = true;
}

void ControlButton::setAccent(const QColor& color) {
    accent_ = color;
    update();
}

void ControlButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool lit = accent_.isValid(), down = isDown(), over = underMouse();
    const QColor white(0xf4, 0xf4, 0xf4);
    // Under the mouse and pressed both get a thick outline that reads over any fill.
    QColor fill = lit ? accent_ : Theme::button;
    if (down)
        fill = lit ? accent_.darker(135) : Theme::edge;
    else if (over)
        fill = lit ? accent_.lighter(115) : QColor(0x4a, 0x4a, 0x4a);
    p.setPen(down ? QPen(lit ? white : Theme::orange, 2) : over ? QPen(white, 2) : QPen(Theme::edge, 1));
    p.setBrush(fill);
    const double inset = down || over ? 1 : 0.5;
    p.drawRoundedRect(QRectF(rect()).adjusted(inset, inset, -inset, -inset), 3, 3);
    // The group shows as a stripe and in the icon; a filled button always means a state.
    const bool grouped = tint_.isValid() && !lit;
    if (grouped && !down && !over) p.fillRect(QRectF(3, 0, width() - 6, 3), tint_);
    if (down) p.translate(0, 1);
    const QColor ink = lit ? QColor(0x10, 0x10, 0x10) : Theme::t1;
    paintIcon(p, icon_, QPointF(width() / 2.0, 17), grouped ? tint_.lighter(115) : ink);
    p.setPen(ink);
    // Long translations get a smaller font instead of being cut.
    int size = 11;
    QFont font = Theme::font(size, QFont::Bold);
    while (size > 8 && QFontMetrics(font).horizontalAdvance(caption_.toUpper()) > width() - 6)
        font = Theme::font(--size, QFont::Bold);
    p.setFont(font);
    p.drawText(QRect(0, 28, width(), 17), Qt::AlignCenter, caption_.toUpper());
    if (shortcut_.isEmpty()) return;
    if (state_) {  // plain text: a key cap would look like something to press
        p.setFont(Theme::font(11, QFont::DemiBold));
        p.drawText(QRect(0, 45, width(), 18), Qt::AlignCenter, shortcut_);
        return;
    }
    // The shortcut looks like a key: light text on a dark cap.
    p.setFont(Theme::font(11, QFont::DemiBold));
    const double keyWidth = std::min(QFontMetricsF(p.font()).horizontalAdvance(shortcut_) + 12, width() - 6.0);
    const QRectF key((width() - std::max(keyWidth, 22.0)) / 2.0, 46.5, std::max(keyWidth, 22.0), 16);
    p.setPen(QPen(QColor(0x70, 0x70, 0x70), 1));
    p.setBrush(QColor(0x12, 0x12, 0x12));
    p.drawRoundedRect(key, 3, 3);
    p.setPen(white);
    p.drawText(key, Qt::AlignCenter, shortcut_);
}

SeekBar::SeekBar(QWidget* parent) : QWidget(parent) {
    setFixedHeight(26);
    setMouseTracking(true);
}

void SeekBar::set(double position, double duration, double in, double out) {
    position_ = position;
    duration_ = duration;
    if (held_ == Mark::None) {  // a mark in the hand is where the mouse is
        in_ = in;
        out_ = out;
    }
    update();
}

QString SeekBar::time(double seconds) {
    const int s = static_cast<int>(std::max(0.0, seconds));
    return QStringLiteral("%1:%2:%3").arg(s / 3600, 2, 10, QChar('0')).arg(s / 60 % 60, 2, 10, QChar('0'))
        .arg(s % 60, 2, 10, QChar('0'));
}

QRect SeekBar::track() const { return rect().adjusted(72, 9, -72, -9); }

void SeekBar::paintEvent(QPaintEvent*) {
    QPainter p(this);
    const QRect t = track();
    p.fillRect(t, QColor(0x11, 0x11, 0x11));
    if (duration_ > 0) {
        const auto x = [&](double seconds) { return t.left() + t.width() * std::clamp(seconds / duration_, 0.0, 1.0); };
        const double first = x(in_), last = out_ > 0 ? x(out_) : x(duration_), at = x(position_);
        // The part that is played is lighter than what In and Out cut away.
        if (in_ > 0 || out_ > 0) p.fillRect(QRectF(first, t.top(), last - first, t.height()), QColor(0x50, 0x50, 0x50));
        p.fillRect(QRectF(first, t.top(), std::max(0.0, at - first), t.height()), Theme::orange);
        if (in_ > 0) {
            p.fillRect(QRectF(first - 1, 3, 3, height() - 6), Theme::green);
            p.fillRect(QRectF(first, 3, 6, 3), Theme::green);
        }
        if (out_ > 0) {
            p.fillRect(QRectF(last - 1, 3, 3, height() - 6), Theme::red);
            p.fillRect(QRectF(last - 5, height() - 6, 6, 3), Theme::red);
        }
        paintKnob(p, {at, height() / 2.0});
    }
    p.setFont(Theme::font(12, QFont::DemiBold));
    p.setPen(Theme::t1);
    p.drawText(QRect(0, 0, 62, height()), Qt::AlignRight | Qt::AlignVCenter, time(position_));
    p.drawText(QRect(width() - 62, 0, 62, height()), Qt::AlignLeft | Qt::AlignVCenter, time(duration_));
}

void SeekBar::pick(QMouseEvent* e) {
    if (duration_ > 0) emit seek(secondsAt(e->position().x()));
}

double SeekBar::secondsAt(double x) const {
    const QRect t = track();
    return duration_ * std::clamp((x - t.left()) / t.width(), 0.0, 1.0);
}

SeekBar::Mark SeekBar::markAt(double x) const {
    if (duration_ <= 0) return Mark::None;
    const QRect t = track();
    const auto away = [&](double seconds) {
        return seconds > 0 ? std::abs(x - (t.left() + t.width() * std::min(seconds / duration_, 1.0))) : 1e9;
    };
    const double in = away(in_), out = away(out_);
    if (std::min(in, out) > 8) return Mark::None;
    return in <= out ? Mark::In : Mark::Out;
}

void SeekBar::mousePressEvent(QMouseEvent* e) {
    held_ = e->button() == Qt::LeftButton ? markAt(e->position().x()) : Mark::None;
    if (held_ == Mark::None)
        pick(e);
    else
        emit markHeld();
}

void SeekBar::mouseMoveEvent(QMouseEvent* e) {
    if (held_ != Mark::None) {
        double at = secondsAt(e->position().x());
        // The two marks do not pass each other.
        if (held_ == Mark::In)
            at = in_ = std::min(at, (out_ > 0 ? out_ : duration_) - 0.2);
        else
            at = out_ = std::max(at, in_ + 0.2);
        emit markMoved(at);
        update();
    } else if (e->buttons() & Qt::LeftButton) {
        pick(e);
    } else {
        setCursor(markAt(e->position().x()) == Mark::None ? Qt::ArrowCursor : Qt::SizeHorCursor);
    }
}

void SeekBar::mouseReleaseEvent(QMouseEvent*) {
    if (held_ == Mark::None) return;
    const bool out = held_ == Mark::Out;
    held_ = Mark::None;
    emit markDropped(out, out ? out_ : in_);
}
