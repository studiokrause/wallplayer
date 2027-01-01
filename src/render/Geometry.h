#pragma once
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <algorithm>
#include <array>
#include <cmath>

// Geometry of the projected picture. No OpenGL here, so it can be tested.
namespace geom {

struct Geometry {
    // Cut from each side of the source picture, as a fraction of its size (before rotation).
    double cropLeft = 0, cropTop = 0, cropRight = 0, cropBottom = 0;
    int rotation = 0;  // clockwise: 0, 90, 180, 270
    bool flipH = false, flipV = false;
    enum class Fit { Contain, Cover, Stretch } fit = Fit::Contain;
    double scaleX = 1, scaleY = 1;  // of the fitted picture, around its centre
    double shiftX = 0, shiftY = 0;  // of the fitted picture, in screen widths and heights; right and down
    // Corner pin: top-left, top-right, bottom-right, bottom-left, in screen fractions.
    std::array<QPointF, 4> corners{QPointF(0, 0), QPointF(1, 0), QPointF(1, 1), QPointF(0, 1)};

    bool operator==(const Geometry&) const = default;
};

// Row-major 3x3 matrix.
struct Mat3 {
    std::array<double, 9> m{1, 0, 0, 0, 1, 0, 0, 0, 1};

    QPointF map(QPointF p) const {
        const double w = m[6] * p.x() + m[7] * p.y() + m[8];
        return {(m[0] * p.x() + m[1] * p.y() + m[2]) / w, (m[3] * p.x() + m[4] * p.y() + m[5]) / w};
    }
};

inline Mat3 operator*(const Mat3& a, const Mat3& b) {  // b first, then a
    Mat3 r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r.m[i * 3 + j] = a.m[i * 3] * b.m[j] + a.m[i * 3 + 1] * b.m[3 + j] + a.m[i * 3 + 2] * b.m[6 + j];
    return r;
}

inline double determinant(const Mat3& a) {
    const auto& m = a.m;
    return m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) +
           m[2] * (m[3] * m[7] - m[4] * m[6]);
}

// Returns false (and leaves out unchanged) when the matrix cannot be inverted.
inline bool invert(const Mat3& a, Mat3& out) {
    const auto& m = a.m;
    const double d = determinant(a);
    if (std::abs(d) < 1e-12) return false;
    out.m = {(m[4] * m[8] - m[5] * m[7]) / d, (m[2] * m[7] - m[1] * m[8]) / d, (m[1] * m[5] - m[2] * m[4]) / d,
             (m[5] * m[6] - m[3] * m[8]) / d, (m[0] * m[8] - m[2] * m[6]) / d, (m[2] * m[3] - m[0] * m[5]) / d,
             (m[3] * m[7] - m[4] * m[6]) / d, (m[1] * m[6] - m[0] * m[7]) / d, (m[0] * m[4] - m[1] * m[3]) / d};
    return true;
}

// Perspective mapping of the unit square onto a quad (Heckbert).
inline Mat3 squareToQuad(const std::array<QPointF, 4>& q) {
    const double x0 = q[0].x(), y0 = q[0].y(), x1 = q[1].x(), y1 = q[1].y();
    const double x2 = q[2].x(), y2 = q[2].y(), x3 = q[3].x(), y3 = q[3].y();
    const double dx1 = x1 - x2, dx2 = x3 - x2, sx = x0 - x1 + x2 - x3;
    const double dy1 = y1 - y2, dy2 = y3 - y2, sy = y0 - y1 + y2 - y3;
    double g = 0, h = 0;
    const double den = dx1 * dy2 - dx2 * dy1;
    if (std::abs(den) > 1e-12) {
        g = (sx * dy2 - dx2 * sy) / den;
        h = (dx1 * sy - sx * dy1) / den;
    }
    Mat3 r;
    r.m = {x1 - x0 + g * x1, x3 - x0 + h * x3, x0, y1 - y0 + g * y1, y3 - y0 + h * y3, y0, g, h, 1};
    return r;
}

// The corner closest to a point given in screen fractions; aspect = screen width / height,
// so that "closest" is meant in pixels.
inline int nearestCorner(const std::array<QPointF, 4>& corners, QPointF point, double aspect) {
    int best = 0;
    double least = 1e18;
    for (int i = 0; i < 4; ++i) {
        const QPointF d = corners[i] - point;
        const double distance = std::hypot(d.x() * aspect, d.y());
        if (distance < least) {
            least = distance;
            best = i;
        }
    }
    return best;
}

// Size of the picture after crop and rotation, in source pixels.
inline QSizeF visibleSize(const Geometry& g, QSizeF video) {
    QSizeF s(video.width() * std::max(0.0, 1.0 - g.cropLeft - g.cropRight),
             video.height() * std::max(0.0, 1.0 - g.cropTop - g.cropBottom));
    return (g.rotation % 180) ? s.transposed() : s;
}

// Where the picture lands on a screen of the given size (before corner pin), in pixels.
inline QRectF fitRect(const Geometry& g, QSizeF video, QSizeF screen) {
    const QSizeF v = visibleSize(g, video);
    if (v.width() <= 0 || v.height() <= 0) return {};
    const double sx = screen.width() / v.width(), sy = screen.height() / v.height();
    const double k = g.fit == Geometry::Fit::Contain ? std::min(sx, sy) : std::max(sx, sy);
    QSizeF r = g.fit == Geometry::Fit::Stretch ? screen : v * k;
    r = QSizeF(r.width() * g.scaleX, r.height() * g.scaleY);
    return {QPointF((screen.width() - r.width()) / 2 + g.shiftX * screen.width(),
                    (screen.height() - r.height()) / 2 + g.shiftY * screen.height()),
            r};
}

// Where a corner of the picture itself lands on the screen, in pixels, corner pin included. The picture
// reaches the pinned corner only when it fills the screen. Corners are counted as the pinned ones.
inline QPointF pictureCorner(const Geometry& g, QSizeF video, QSizeF screen, int corner) {
    const QRectF fit = fitRect(g, video, screen);
    const QPointF flat((corner == 1 || corner == 2 ? fit.right() : fit.left()) / screen.width(),
                       (corner >= 2 ? fit.bottom() : fit.top()) / screen.height());
    std::array<QPointF, 4> quad = g.corners;
    for (QPointF& c : quad) c = {c.x() * screen.width(), c.y() * screen.height()};
    return squareToQuad(quad).map(flat);
}

// Maps a point of the shown picture (0..1, top-left origin) to the source picture (0..1).
inline Mat3 pictureToSource(const Geometry& g) {
    // Undo flip (applied last on screen), then rotation, then place into the crop window.
    auto src = [&g](QPointF p) {
        if (g.flipH) p.setX(1 - p.x());
        if (g.flipV) p.setY(1 - p.y());
        switch (((g.rotation % 360) + 360) % 360) {
        case 90: p = {p.y(), 1 - p.x()}; break;
        case 180: p = {1 - p.x(), 1 - p.y()}; break;
        case 270: p = {1 - p.y(), p.x()}; break;
        default: break;
        }
        return QPointF(g.cropLeft + p.x() * (1 - g.cropLeft - g.cropRight),
                       g.cropTop + p.y() * (1 - g.cropTop - g.cropBottom));
    };
    const QPointF o = src({0, 0}), x = src({1, 0}) - o, y = src({0, 1}) - o;
    Mat3 r;
    r.m = {x.x(), y.x(), o.x(), x.y(), y.y(), o.y(), 0, 0, 1};
    return r;
}

// Where a point of the masks (screen fractions) lands on the output (fractions). The masks are treated
// as a picture of the screen's own size, never cropped, so they move with scale, shift, rotation,
// mirroring and the corners exactly as the video does.
inline Mat3 masksToScreen(const Geometry& g, QSizeF screen) {
    Geometry own = g;
    own.cropLeft = own.cropTop = own.cropRight = own.cropBottom = 0;
    const QRectF fit = fitRect(own, screen, screen);
    Mat3 shown;  // masks -> shown picture
    if (fit.isEmpty() || !invert(pictureToSource(own), shown)) return {};
    Mat3 place;
    place.m = {fit.width() / screen.width(), 0, fit.x() / screen.width(), 0, fit.height() / screen.height(),
               fit.y() / screen.height(), 0, 0, 1};
    return squareToQuad(g.corners) * (place * shown);
}

}  // namespace geom
