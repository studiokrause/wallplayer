#include "render/TestCard.h"

#include <QPainter>
#include <algorithm>
#include <cmath>

namespace render {
namespace {

QFont font(double pixels) {
    QFont f;
    f.setFamilies({QStringLiteral("Open Sans"), QStringLiteral("Segoe UI")});
    f.setPixelSize(std::max(6, int(std::lround(pixels))));
    f.setWeight(QFont::Bold);
    return f;
}

// Square cells counted from the centre, so that the middle lines cross exactly there.
void grid(QPainter& p, double w, double h, double cell, const QColor& color, int line) {
    const auto bar = [&](double at, bool upright) {
        const double from = std::round(at - line / 2.0);
        p.fillRect(upright ? QRectF(from, 0, line, h) : QRectF(0, from, w, line), color);
    };
    for (double d = 0; d <= w / 2; d += cell)
        for (double at : {w / 2 - d, w / 2 + d}) bar(at, true);
    for (double d = 0; d <= h / 2; d += cell)
        for (double at : {h / 2 - d, h / 2 + d}) bar(at, false);
}

// Reading order: grey from black to white, the same steps of each primary, pure colours, and at the bottom the
// tones that a wrong black or white level swallows. Black around it all, so nothing tints the eye.
void colours(QPainter& p, double w, double h, QSize real, const QString& clock) {
    p.setRenderHint(QPainter::Antialiasing, false);  // patches meet without a seam
    p.fillRect(QRectF(0, 0, w, h), Qt::black);
    const double left = w * 0.05, width = w * 0.9;
    const double text = std::min(h * 0.022, w * 0.0155);
    const QColor quiet(0x9a, 0x9a, 0x9a);
    const auto patch = [&p](double x, double y, double wide, double high, const QColor& c) {
        const QPoint from(int(std::lround(x)), int(std::lround(y))), to(int(std::lround(x + wide)), int(std::lround(y + high)));
        p.fillRect(QRect(from, QSize(to.x() - from.x(), to.y() - from.y())), c);
    };
    const auto write = [&](double x, double y, double wide, double high, const QString& s, const QColor& c, double size = 1) {
        p.setFont(font(text * size));
        p.setPen(c);
        p.drawText(QRectF(x, y, wide, high), Qt::AlignCenter, s);
    };

    // Eleven steps of 10 %, the values above them; the smooth ramp below shows banding.
    constexpr int steps = 11;
    const double step = width / steps;
    const auto level = [](int i) { return int(std::lround(i * 25.5)); };
    for (int i = 0; i < steps; ++i) {
        const int v = level(i);
        write(left + i * step, h * 0.035, step, h * 0.035, QString::number(v), quiet);
        patch(left + i * step, h * 0.075, step, h * 0.165, QColor(v, v, v));
        patch(left + i * step, h * 0.36, step, h * 0.065, QColor(v, 0, 0));
        patch(left + i * step, h * 0.425, step, h * 0.065, QColor(0, v, 0));
        patch(left + i * step, h * 0.49, step, h * 0.065, QColor(0, 0, v));
    }
    for (int x = 0; x < int(width); ++x) {
        const int v = int(x * 256.0 / int(width));
        p.fillRect(QRect(int(std::lround(left)) + x, int(std::lround(h * 0.24)), 1, int(std::lround(h * 0.08))), QColor(v, v, v));
    }

    // Pure and mixed colours, and two of skin, each with its RGB value.
    const QColor pure[8] = {QColor(255, 0, 0), QColor(0, 255, 0), QColor(0, 0, 255), QColor(0, 255, 255),
                            QColor(255, 0, 255), QColor(255, 255, 0), QColor(244, 208, 177), QColor(141, 85, 54)};
    const double gap = width * 0.01, wide = (width - 7 * gap) / 8;
    for (int i = 0; i < 8; ++i) {
        const double x = left + i * (wide + gap);
        patch(x, h * 0.6, wide, h * 0.13, pure[i]);
        write(x, h * 0.735, wide, h * 0.035, QStringLiteral("%1 %2 %3").arg(pure[i].red()).arg(pure[i].green()).arg(pure[i].blue()), quiet);
    }

    // Every square has to be told from its ground: black and white point.
    const double field = width * 0.36, top = h * 0.82, high = h * 0.1;
    const auto limits = [&](double x, int ground, std::initializer_list<int> values) {
        patch(x, top, field, high, QColor(ground, ground, ground));
        const double cell = field / double(values.size());
        int i = 0;
        for (int v : values) {
            patch(x + (i + 0.2) * cell, top + high * 0.2, cell * 0.6, high * 0.6, QColor(v, v, v));
            write(x + i * cell, top + high + h * 0.005, cell, h * 0.035, QString::number(v), quiet);
            ++i;
        }
    };
    limits(left, 0, {4, 8, 12, 16, 20, 25});
    limits(left + width - field, 255, {230, 235, 239, 243, 247, 251});
    write(left + field, top, width - 2 * field, high * 0.6, clock, QColor(0xe6, 0xe6, 0xe6), 2);
    write(left + field, top + high * 0.6, width - 2 * field, high * 0.4, QStringLiteral("%1 × %2").arg(real.width()).arg(real.height()), quiet);
}

void plain(QPainter& p, double w, double h) {
    const double cell = std::min(w, h) / 12;
    const int line = std::max(1, int(std::lround(cell / 45)));
    p.fillRect(QRectF(0, 0, w, h), Qt::black);
    grid(p, w, h, cell, Qt::white, line);
    p.setPen(QPen(QColor(0x80, 0x80, 0x80), line));
    p.drawLine(QPointF(0, 0), QPointF(w, h));
    p.drawLine(QPointF(w, 0), QPointF(0, h));
    const QColor middle(0xff, 0xd0, 0x00);
    p.fillRect(QRectF(std::round(w / 2 - line), 0, line * 2, h), middle);
    p.fillRect(QRectF(0, std::round(h / 2 - line), w, line * 2), middle);
    // The very edge of the picture.
    const double edge = line * 2;
    for (const QRectF& r : {QRectF(0, 0, w, edge), QRectF(0, h - edge, w, edge), QRectF(0, 0, edge, h), QRectF(w - edge, 0, edge, h)})
        p.fillRect(r, middle);
    p.setFont(font(cell * 0.7));
    const QPointF corners[4] = {{cell, cell}, {w - cell, cell}, {w - cell, h - cell}, {cell, h - cell}};
    for (int i = 0; i < 4; ++i) {
        p.setPen(QPen(Qt::white, line));
        p.setBrush(Qt::black);
        p.drawEllipse(corners[i], cell * 0.55, cell * 0.55);
        p.drawText(QRectF(corners[i].x() - cell, corners[i].y() - cell, cell * 2, cell * 2), Qt::AlignCenter, QString::number(i + 1));
    }
}

}  // namespace

QImage drawTestCard(TestCard kind, QSize size, QSize real, const QString& clock) {
    if (kind == TestCard::None || size.isEmpty()) return {};
    QImage image(size, QImage::Format_RGB32);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    if (kind == TestCard::Colour)
        colours(p, size.width(), size.height(), real, clock);
    else
        plain(p, size.width(), size.height());
    return image;
}

}  // namespace render
