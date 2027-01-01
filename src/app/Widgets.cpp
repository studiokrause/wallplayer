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
    case Icon::Gear: {  // one solid shape: eight broad teeth and a hole
        QPainterPath gear;
        constexpr double pi = 3.14159265358979;
        constexpr int teeth = 8;
        for (int i = 0; i < teeth; ++i) {
            const double middle = i * 2 * pi / teeth;
            for (const auto& [angle, radius] : {std::pair{-0.30, 6.6}, {-0.19, 9.2}, {0.19, 9.2}, {0.30, 6.6}}) {
                const QPointF at(std::sin(middle + angle) * radius, -std::cos(middle + angle) * radius);
                i == 0 && angle < -0.25 ? gear.moveTo(at) : gear.lineTo(at);
            }
        }
        gear.closeSubpath();
        gear.addEllipse(QPointF(0, 0), 3.2, 3.2);
        p.drawPath(gear);  // the hole comes from the odd-even rule
        break;
    }
    case Icon::Open:  // a folder
        p.setPen(line);
        p.setBrush(Qt::NoBrush);
        p.drawPolygon(QPolygonF{{-10, -7}, {-3, -7}, {0, -4}, {10, -4}, {10, 7}, {-10, 7}});
        break;
    case Icon::Monitor:  // square corners, a foot
        p.setPen(QPen(color, 2, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(-11, -8, 22, 13));
        p.fillRect(QRectF(-1.5, 5, 3, 3), color);
        p.fillRect(QRectF(-6, 7, 12, 2), color);
        break;
    case Icon::Sliders:
        p.setPen(line);
        for (int y : {-6, 0, 6}) p.drawLine(QPointF(-9, y), QPointF(9, y));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(4, -6), 2.8, 2.8);
        p.drawEllipse(QPointF(-4, 0), 2.8, 2.8);
        p.drawEllipse(QPointF(2, 6), 2.8, 2.8);
        break;
    case Icon::Corners: {  // the picture of the program's own icon: a distorted frame held by its corners
        const QPolygonF frame{{-9, -5}, {9, -7.5}, {7, 7.5}, {-7, 5}};
        p.setPen(QPen(color, 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawPolygon(frame);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        for (const QPointF& corner : frame) p.drawEllipse(corner, 2.6, 2.6);
        break;
    }
    case Icon::Masks: {  // a covered frame with a shape cut out of it
        QPainterPath cover;
        cover.setFillRule(Qt::OddEvenFill);
        cover.addRect(QRectF(-10.5, -7.5, 21, 15));
        cover.addPolygon(QPolygonF{{-6, 4.5}, {-2, -4.5}, {7.5, -2}, {5, 4.5}});
        cover.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPath(cover);
        break;
    }
    case Icon::TestCard:
        p.setPen(QPen(color, 1.6, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(-10.5, -7.5, 21, 15));
        for (double x : {-3.5, 3.5}) p.drawLine(QPointF(x, -7.5), QPointF(x, 7.5));
        for (double y : {-2.5, 2.5}) p.drawLine(QPointF(-10.5, y), QPointF(10.5, y));
        break;
    case Icon::Blackout: {  // a picture crossed out, with a gap beside the stroke
        QPainterPath gap;
        gap.addRect(QRectF(-14, -12, 28, 24));
        QPainterPath stroke;
        stroke.addPolygon(QPolygonF{{-10.5, -11}, {-6.5, -11}, {10.5, 9}, {10.5, 11}, {6.5, 11}, {-10.5, -9}});
        p.save();
        p.setClipPath(gap.subtracted(stroke));
        p.drawRect(QRectF(-11, -7, 22, 14));
        p.restore();
        p.setPen(QPen(color, 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(-8.5, -9.5), QPointF(8.5, 9.5));
        break;
    }
    case Icon::Hide:  // down and away
        p.setPen(QPen(color, 2.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{-9, -4}, {0, 5}, {9, -4}});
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

QPixmap iconOf(Icon icon, const QColor& color, int height) {
    constexpr int sharp = 2;  // enough pixels for a scaled desktop
    const double scale = height / 18.0;
    QPixmap picture(int(std::ceil(24 * scale)) * sharp, height * sharp);
    picture.setDevicePixelRatio(sharp);
    picture.fill(Qt::transparent);
    QPainter p(&picture);
    p.scale(scale, scale);
    paintIcon(p, icon, {12, 9}, color);
    return picture;
}

QIcon undoIcon(bool redo) {
    QIcon icon;
    for (const auto& [mode, colour] : {std::pair{QIcon::Normal, QColor(0xd6, 0xd6, 0xd6)}, {QIcon::Disabled, QColor(0x5a, 0x5a, 0x5a)}}) {
        QPixmap picture(64, 64);
        picture.fill(Qt::transparent);
        QPainter p(&picture);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(32, 32);
        if (redo) p.scale(-1, 1);
        p.setPen(QPen(colour, 6.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        QPainterPath path;
        path.moveTo(-22, -8);
        path.lineTo(8, -8);
        path.cubicTo(28, -8, 28, 20, 8, 20);
        path.lineTo(-6, 20);
        p.drawPath(path);
        p.drawPolyline(QPolygonF{{-10, -21}, {-23, -8}, {-10, 5}});
        p.end();
        icon.addPixmap(picture, mode);
    }
    return icon;
}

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

void Fader::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::RightButton) {
        fineX_ = e->position().x();
        fineValue_ = value();
    } else if (e->button() == Qt::LeftButton) {
        pick(e);
    }
}

void Fader::mouseMoveEvent(QMouseEvent* e) {
    if (e->buttons() & Qt::RightButton) {
        const double perPixel = (maximum() - minimum()) / std::max(1.0, x(maximum()) - x(minimum()));
        setValue(fineValue_ + static_cast<int>(std::lround((e->position().x() - fineX_) * perPixel / 10)));
    } else if (e->buttons() & Qt::LeftButton) {
        pick(e);
    }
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
    flatNeed_ = 40 + wide(caption.toUpper(), QFont::Bold) + 14 + std::max(22, wide(shortcut, QFont::DemiBold) + 12) + 8;
    updateGeometry();
    update();
}

void ControlButton::setFlat(bool on) {
    flat_ = on;
    setSizePolicy(QSizePolicy::Preferred, on ? QSizePolicy::Preferred : QSizePolicy::Fixed);
    updateGeometry();
}

void ControlButton::paintFlat(QPainter& p, const QColor& ink, const QColor& iconInk) {
    const double middle = height() / 2.0;
    paintIcon(p, icon_, QPointF(22, middle), iconInk);
    p.setPen(ink);
    p.setFont(Theme::font(11, QFont::Bold));
    p.drawText(QRect(40, 0, width() - 40, height()), Qt::AlignVCenter | Qt::AlignLeft, caption_.toUpper());
    if (shortcut_.isEmpty()) return;
    p.setFont(Theme::font(11, QFont::DemiBold));
    const double wide = std::max(22.0, QFontMetricsF(p.font()).horizontalAdvance(shortcut_) + 12);
    const QRectF key(width() - 8 - wide, middle - 8, wide, 16);
    if (!state_) {
        p.setPen(QPen(QColor(0x70, 0x70, 0x70), 1));
        p.setBrush(QColor(0x12, 0x12, 0x12));
        p.drawRoundedRect(key, 3, 3);
        p.setPen(QColor(0xf4, 0xf4, 0xf4));
    }
    p.drawText(key, Qt::AlignCenter, shortcut_);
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
    if (grouped && !down && !over)
        p.fillRect(flat_ ? QRectF(0, 3, 3, height() - 6) : QRectF(3, 0, width() - 6, 3), tint_);
    if (down) p.translate(0, 1);
    const QColor ink = lit ? QColor(0x10, 0x10, 0x10) : Theme::t1;
    if (flat_) {
        paintFlat(p, ink, grouped ? tint_.lighter(115) : ink);
        return;
    }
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

void SeekBar::set(double position, double duration, double in, double out, bool endsSoon) {
    endsSoon_ = endsSoon;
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
        p.fillRect(QRectF(first, t.top(), std::max(0.0, at - first), t.height()), endsSoon_ ? Theme::red : Theme::orange);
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
