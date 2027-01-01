#include "core/Masks.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QMutex>
#include <QPainter>
#include <QRegularExpression>
#include <QXmlStreamReader>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace mask {
namespace {

constexpr double kPi = std::numbers::pi;

QTransform fromMat(const geom::Mat3& a) {
    const auto& m = a.m;
    return QTransform(m[0], m[3], m[6], m[1], m[4], m[7], m[2], m[5], m[8]);
}

QPolygonF ellipsePoints(const QRectF& r, int count = 96) {
    QPolygonF ring;
    for (int i = 0; i < count; ++i) {
        const double a = 2 * kPi * i / count;
        ring << QPointF(r.center().x() + r.width() / 2 * std::cos(a), r.center().y() + r.height() / 2 * std::sin(a));
    }
    return ring;
}

// Three passes of a box blur come close to a gaussian; the soft edge is about "width" pixels wide.
void blur(QImage& image, double width) {
    const int radius = static_cast<int>(std::lround(width / 6));
    if (radius < 1) return;
    const int w = image.width(), h = image.height();
    std::vector<int> line(std::max(w, h));
    const auto pass = [radius, &line](uchar* first, int count, int stride) {
        for (int i = 0; i < count; ++i) line[i] = first[i * stride];
        int sum = 0;
        const auto at = [&line, count](int i) { return i < 0 || i >= count ? 0 : line[i]; };
        for (int i = -radius; i <= radius; ++i) sum += at(i);
        const int size = 2 * radius + 1;
        for (int i = 0; i < count; ++i) {
            first[i * stride] = static_cast<uchar>(sum / size);
            sum += at(i + radius + 1) - at(i - radius);
        }
    };
    for (int round = 0; round < 3; ++round) {
        for (int y = 0; y < h; ++y) pass(image.scanLine(y), w, 1);
        for (int x = 0; x < w; ++x) pass(image.bits() + x, h, int(image.bytesPerLine()));
    }
}

double clamp(double v, double low, double high) { return std::isfinite(v) ? std::clamp(v, low, high) : low; }

QJsonArray numbers(std::initializer_list<double> values) {
    QJsonArray a;
    for (double v : values) a << v;
    return a;
}

const char* kindName(Shape::Kind k) {
    switch (k) {
    case Shape::Kind::Ellipse: return "ellipse";
    case Shape::Kind::Polygon: return "polygon";
    case Shape::Kind::Image: return "image";
    default: return "rectangle";
    }
}

}  // namespace

namespace {
// A turn about a point, in fractions of a screen of that width to height.
QTransform turn(double degrees, QPointF around, double aspect) {
    if (aspect <= 0) aspect = 1;
    return QTransform::fromTranslate(-around.x(), -around.y()) * QTransform::fromScale(aspect, 1) * QTransform().rotate(degrees) *
           QTransform::fromScale(1 / aspect, 1) * QTransform::fromTranslate(around.x(), around.y());
}
}  // namespace

QTransform Shape::spin() const {
    if (kind != Kind::Image || angle == 0) return {};
    return turn(angle, box.normalized().center(), aspect);
}

void Shape::rotate(double degrees, QPointF around, double screenAspect) {
    if (degrees == 0) return;
    if (kind == Kind::Rectangle || kind == Kind::Ellipse) *this = toPolygon(*this);
    const QTransform t = turn(degrees, around, screenAspect);
    if (kind == Kind::Image) {
        QRectF b = box.normalized();
        b.moveCenter(t.map(b.center()));
        box = b;
        angle = std::remainder(angle + degrees, 360.0);
        if (std::abs(angle) < 1e-9) angle = 0;
        aspect = screenAspect;
        return;
    }
    for (QPolygonF& ring : rings) ring = t.map(ring);
}

QRectF Shape::bounds() const {
    if (kind == Kind::Image && angle != 0) return spin().mapRect(box.normalized());
    if (kind != Kind::Polygon) return box.normalized();
    QRectF r;
    for (const QPolygonF& ring : rings) r = r.isNull() ? ring.boundingRect() : r.united(ring.boundingRect());
    return r;
}

QPainterPath Shape::path() const {
    QPainterPath p;
    p.setFillRule(Qt::OddEvenFill);
    switch (kind) {
    case Kind::Ellipse: p.addEllipse(box.normalized()); break;
    case Kind::Polygon:
        for (const QPolygonF& ring : rings)
            if (ring.size() >= 3) p.addPolygon(ring), p.closeSubpath();
        break;
    default: p.addRect(box.normalized()); break;
    }
    if (kind == Kind::Image && angle != 0) return spin().map(p);
    return p;
}

void Shape::moveBy(QPointF delta) {
    box.translate(delta);
    for (QPolygonF& ring : rings) ring.translate(delta);
}

void Shape::mapBounds(const QRectF& to) {
    const QRectF from = bounds();
    if (kind == Kind::Image && angle != 0) {  // the turned box keeps its turn; its middle and size follow
        const double sx = from.width() > 1e-9 ? to.width() / from.width() : 1;
        const double sy = from.height() > 1e-9 ? to.height() / from.height() : 1;
        const QPointF c = box.normalized().center();
        QRectF b(0, 0, box.normalized().width() * sx, box.normalized().height() * sy);
        b.moveCenter({to.left() + (c.x() - from.left()) * sx, to.top() + (c.y() - from.top()) * sy});
        box = b;
        return;
    }
    if (kind != Kind::Polygon) {
        box = to;
        return;
    }
    const double sx = from.width() > 1e-9 ? to.width() / from.width() : 1;
    const double sy = from.height() > 1e-9 ? to.height() / from.height() : 1;
    for (QPolygonF& ring : rings)
        for (QPointF& p : ring) p = {to.left() + (p.x() - from.left()) * sx, to.top() + (p.y() - from.top()) * sy};
}

QJsonObject toJson(const Set& set) {
    QJsonArray shapes;
    for (const Shape& s : set.shapes) {
        QJsonObject o{{"kind", kindName(s.kind)}, {"name", s.name}, {"additive", s.additive}, {"feather", s.feather}};
        if (s.hidden) o.insert("hidden", true);
        if (!s.group.isEmpty()) o.insert("group", s.group);
        if (s.kind == Shape::Kind::Polygon) {
            QJsonArray rings;
            for (const QPolygonF& ring : s.rings) {
                QJsonArray points;
                for (const QPointF& p : ring) points << p.x() << p.y();
                rings << points;
            }
            o.insert("rings", rings);
        } else {
            o.insert("box", numbers({s.box.x(), s.box.y(), s.box.width(), s.box.height()}));
        }
        if (s.kind == Shape::Kind::Image) {
            o.insert("file", s.file);
            o.insert("channel", s.channel);
            o.insert("invert", s.invert);
            if (s.angle != 0) {
                o.insert("angle", s.angle);
                o.insert("aspect", s.aspect);
            }
        }
        shapes << o;
    }
    return {{"shapes", shapes}, {"followGeometry", set.followGeometry}};
}

Set fromJson(const QJsonObject& o) {
    Set set;
    set.followGeometry = o.value("followGeometry").toBool(true);
    constexpr double low = -kReach - 1, high = 1 + kReach + 1;  // far enough to be dragged back
    for (const QJsonValue& v : o.value("shapes").toArray()) {
        const QJsonObject j = v.toObject();
        Shape s;
        const QString kind = j.value("kind").toString();
        s.kind = kind == "ellipse" ? Shape::Kind::Ellipse
                 : kind == "polygon" ? Shape::Kind::Polygon
                 : kind == "image"   ? Shape::Kind::Image
                                     : Shape::Kind::Rectangle;
        s.name = j.value("name").toString().left(80);
        s.group = j.value("group").toString().left(80);
        s.additive = j.value("additive").toBool();
        s.hidden = j.value("hidden").toBool();
        s.feather = clamp(j.value("feather").toDouble(), 0, 500);
        if (s.kind == Shape::Kind::Polygon) {
            for (const QJsonValue& r : j.value("rings").toArray()) {
                const QJsonArray points = r.toArray();
                QPolygonF ring;
                for (int i = 0; i + 1 < points.size() && ring.size() < 20000; i += 2)
                    ring << QPointF(clamp(points[i].toDouble(), low, high), clamp(points[i + 1].toDouble(), low, high));
                if (ring.size() >= 3) s.rings << ring;
            }
            if (s.rings.isEmpty()) continue;
        } else {
            const QJsonArray b = j.value("box").toArray();
            if (b.size() != 4) continue;
            s.box = QRectF(clamp(b[0].toDouble(), low, high), clamp(b[1].toDouble(), low, high),
                           clamp(b[2].toDouble(), 1e-4, 4), clamp(b[3].toDouble(), 1e-4, 4));
        }
        if (s.kind == Shape::Kind::Image) {
            s.file = j.value("file").toString();
            s.channel = std::clamp(j.value("channel").toInt(), 0, 3);
            s.invert = j.value("invert").toBool();
            s.angle = std::remainder(j.value("angle").toDouble(), 360.0);
            s.aspect = clamp(j.value("aspect").toDouble(16.0 / 9), 0.05, 20);
        }
        set.shapes << s;
        if (set.shapes.size() >= 200) break;
    }
    return set;
}

Shape rectangle(const QString& name) {
    Shape s;
    s.name = name;
    s.box = QRectF(0.35, 0.35, 0.3, 0.3);
    return s;
}

Shape ellipse(const QString& name) {
    Shape s = rectangle(name);
    s.kind = Shape::Kind::Ellipse;
    return s;
}

Shape toPolygon(const Shape& shape) {
    if (shape.kind != Shape::Kind::Rectangle && shape.kind != Shape::Kind::Ellipse) return shape;
    Shape s = shape;
    const QRectF r = shape.box.normalized();
    s.rings = {shape.kind == Shape::Kind::Ellipse ? ellipsePoints(r, 48)
                                                  : QPolygonF{r.topLeft(), r.topRight(), r.bottomRight(), r.bottomLeft()}};
    s.kind = Shape::Kind::Polygon;
    s.box = {};
    return s;
}

QTransform toOutput(const geom::Geometry& g, QSizeF screen, bool follow) {
    if (!follow || screen.isEmpty()) return {};
    return fromMat(geom::masksToScreen(g, screen));
}

std::shared_ptr<const Bitmap> compose(const Set& set, QSize screen, int outline) {
    QList<const Shape*> shown;
    for (const Shape& s : set.shapes)
        if (!s.hidden) shown << &s;
    if (shown.isEmpty() || screen.isEmpty()) return nullptr;
    constexpr double span = 1 + 2 * kReach;
    constexpr double largest = 4096;
    const double density = std::min({1.0, largest / (screen.width() * span), largest / (screen.height() * span)});
    const QSize size(static_cast<int>(std::lround(screen.width() * span * density)),
                     static_cast<int>(std::lround(screen.height() * span * density)));
    const QTransform toPixels = QTransform::fromTranslate(kReach, kReach) * QTransform::fromScale(size.width() / span, size.height() / span);

    // With a shape that brings the picture back at the bottom, nothing is seen outside the shapes.
    const uchar start = shown.first()->additive ? 0 : 255;
    std::vector<uchar> seen(size_t(size.width()) * size.height(), start);
    for (const Shape* shape : shown) {
        const double soft = shape->feather * density;
        const QRect box = toPixels.mapRect(shape->bounds()).adjusted(-soft - 2, -soft - 2, soft + 2, soft + 2).toAlignedRect() &
                          QRect(QPoint(0, 0), size);
        if (box.isEmpty()) continue;
        QImage layer(box.size(), QImage::Format_Alpha8);
        layer.fill(0);
        {
            QPainter p(&layer);
            p.setRenderHint(QPainter::Antialiasing);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.setTransform(shape->spin() * toPixels * QTransform::fromTranslate(-box.x(), -box.y()));
            if (shape->kind == Shape::Kind::Image) {
                // White lets the picture through: a covering image covers where it is dark.
                const QImage values = channel(shape->file, shape->channel, shape->invert != !shape->additive);
                if (!values.isNull()) {
                    const QImage alpha(values.constBits(), values.width(), values.height(), values.bytesPerLine(), QImage::Format_Alpha8);
                    p.drawImage(shape->box.normalized(), alpha);
                }
            } else {
                p.fillPath(shape->path(), Qt::black);
            }
        }
        blur(layer, soft);
        for (int y = 0; y < box.height(); ++y) {
            const uchar* from = layer.constScanLine(y);
            uchar* to = seen.data() + size_t(box.y() + y) * size.width() + box.x();
            for (int x = 0; x < box.width(); ++x) {
                const int a = from[x], v = to[x];
                to[x] = static_cast<uchar>(shape->additive ? v + ((255 - v) * a + 127) / 255 : (v * (255 - a) + 127) / 255);
            }
        }
    }

    QImage lines;
    if (outline > 0) {
        lines = QImage(size, QImage::Format_Alpha8);
        lines.fill(0);
        QPainter p(&lines);
        p.setRenderHint(QPainter::Antialiasing);
        QPen pen(Qt::black, std::max(1.0, outline * density));
        pen.setCosmetic(true);
        pen.setJoinStyle(Qt::MiterJoin);
        p.setPen(pen);
        for (const Shape* shape : shown) {
            p.drawPath(toPixels.map(shape->path()));
        }
    }

    auto bitmap = std::make_shared<Bitmap>();
    bitmap->size = size;
    bitmap->outside = start / 255.f;
    bitmap->pixels.resize(qsizetype(seen.size()) * 2);
    char* out = bitmap->pixels.data();
    for (int y = 0; y < size.height(); ++y) {
        const uchar* line = lines.isNull() ? nullptr : lines.constScanLine(y);
        const uchar* row = seen.data() + size_t(y) * size.width();
        for (int x = 0; x < size.width(); ++x) {
            *out++ = static_cast<char>(row[x]);
            *out++ = static_cast<char>(line ? line[x] : 0);
        }
    }
    return bitmap;
}

QImage channel(const QString& file, int which, bool invert) {
    static QMutex mutex;
    static QHash<QString, QImage> cache;
    const QFileInfo info(file);
    if (!info.isFile()) return {};
    const QString key = QStringLiteral("%1|%2|%3|%4").arg(file).arg(info.lastModified().toMSecsSinceEpoch()).arg(which).arg(invert);
    QMutexLocker lock(&mutex);
    if (const auto it = cache.constFind(key); it != cache.constEnd()) return *it;
    QImage source(file);
    if (source.isNull()) return {};
    if (source.width() > 4096 || source.height() > 4096) source = source.scaled(4096, 4096, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    source = source.convertToFormat(QImage::Format_ARGB32);
    QImage values(source.size(), QImage::Format_Grayscale8);
    for (int y = 0; y < source.height(); ++y) {
        const QRgb* from = reinterpret_cast<const QRgb*>(source.constScanLine(y));
        uchar* to = values.scanLine(y);
        for (int x = 0; x < source.width(); ++x) {
            const QRgb c = from[x];
            const int v = which == 1 ? qRed(c) : which == 2 ? qGreen(c) : which == 3 ? qBlue(c) : qAlpha(c);
            to[x] = static_cast<uchar>(invert ? 255 - v : v);
        }
    }
    if (cache.size() > 16) cache.clear();
    cache.insert(key, values);
    return values;
}

bool hasAlpha(const QString& file) {
    const QImage image(file);
    if (!image.hasAlphaChannel()) return false;
    const QImage a = image.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < a.height(); ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(a.constScanLine(y));
        for (int x = 0; x < a.width(); ++x)
            if (qAlpha(line[x]) < 255) return true;
    }
    return false;  // the format could hold it, but every pixel is opaque
}

// ---- SVG ----------------------------------------------------------------------------------

namespace {

// Numbers of an SVG attribute, as SVG writes them: "1-2", ".5.5" and "1e-3" are all allowed.
class Numbers {
public:
    explicit Numbers(const QString& text) : s_(text) {}
    void skip() {
        while (i_ < s_.size() && (s_[i_].isSpace() || s_[i_] == ',')) ++i_;
    }
    bool atNumber() {
        skip();
        if (i_ >= s_.size()) return false;
        const QChar c = s_[i_];
        return c.isDigit() || c == '-' || c == '+' || c == '.';
    }
    bool number(double& out) {
        if (!atNumber()) return false;
        const int start = i_;
        if (s_[i_] == '-' || s_[i_] == '+') ++i_;
        bool dot = false, digits = false;
        while (i_ < s_.size() && (s_[i_].isDigit() || (s_[i_] == '.' && !dot))) {
            if (s_[i_] == '.') dot = true;
            else digits = true;
            ++i_;
        }
        if (digits && i_ < s_.size() && (s_[i_] == 'e' || s_[i_] == 'E')) {
            int j = i_ + 1;
            if (j < s_.size() && (s_[j] == '-' || s_[j] == '+')) ++j;
            if (j < s_.size() && s_[j].isDigit()) {
                i_ = j;
                while (i_ < s_.size() && s_[i_].isDigit()) ++i_;
            }
        }
        if (!digits) {
            i_ = start + 1;
            return false;
        }
        out = s_.mid(start, i_ - start).toDouble();
        return true;
    }
    bool flag(bool& out) {  // arc flags may stand without a separator: "a1 1 0 01 1 1"
        skip();
        if (i_ >= s_.size() || (s_[i_] != '0' && s_[i_] != '1')) return false;
        out = s_[i_++] == '1';
        return true;
    }
    bool command(QChar& out) {
        skip();
        if (i_ >= s_.size() || !s_[i_].isLetter()) return false;
        out = s_[i_++];
        return true;
    }
    bool done() {
        skip();
        return i_ >= s_.size();
    }
    void next() { ++i_; }

private:
    QString s_;
    int i_ = 0;
};

double length(const QString& text, double fallback = 0) {
    Numbers n(text);
    double v = fallback;
    return n.number(v) ? v : fallback;
}

void curve(QPolygonF& ring, QPointF p0, QPointF c1, QPointF c2, QPointF p1) {
    constexpr int steps = 20;
    for (int i = 1; i <= steps; ++i) {
        const double t = double(i) / steps, u = 1 - t;
        ring << u * u * u * p0 + 3 * u * u * t * c1 + 3 * u * t * t * c2 + t * t * t * p1;
    }
}

void arc(QPolygonF& ring, QPointF p0, double rx, double ry, double degrees, bool large, bool sweep, QPointF p1) {
    rx = std::abs(rx);
    ry = std::abs(ry);
    if (rx < 1e-12 || ry < 1e-12 || p0 == p1) {
        ring << p1;
        return;
    }
    const double phi = degrees * kPi / 180, c = std::cos(phi), s = std::sin(phi);
    const double dx = (p0.x() - p1.x()) / 2, dy = (p0.y() - p1.y()) / 2;
    const double x1 = c * dx + s * dy, y1 = -s * dx + c * dy;
    const double lambda = x1 * x1 / (rx * rx) + y1 * y1 / (ry * ry);
    if (lambda > 1) {
        rx *= std::sqrt(lambda);
        ry *= std::sqrt(lambda);
    }
    const double num = rx * rx * ry * ry - rx * rx * y1 * y1 - ry * ry * x1 * x1;
    const double den = rx * rx * y1 * y1 + ry * ry * x1 * x1;
    double k = den > 0 ? std::sqrt(std::max(0.0, num / den)) : 0;
    if (large == sweep) k = -k;
    const double cxp = k * rx * y1 / ry, cyp = -k * ry * x1 / rx;
    const double cx = c * cxp - s * cyp + (p0.x() + p1.x()) / 2, cy = s * cxp + c * cyp + (p0.y() + p1.y()) / 2;
    const auto angle = [](double ux, double uy, double vx, double vy) { return std::atan2(ux * vy - uy * vx, ux * vx + uy * vy); };
    const double ux = (x1 - cxp) / rx, uy = (y1 - cyp) / ry, vx = (-x1 - cxp) / rx, vy = (-y1 - cyp) / ry;
    const double start = angle(1, 0, ux, uy);
    double delta = angle(ux, uy, vx, vy);
    if (!sweep && delta > 0) delta -= 2 * kPi;
    else if (sweep && delta < 0) delta += 2 * kPi;
    const int steps = std::max(4, static_cast<int>(std::ceil(std::abs(delta) / (kPi / 24))));
    for (int i = 1; i <= steps; ++i) {
        const double t = start + delta * i / steps;
        ring << QPointF(cx + rx * std::cos(t) * c - ry * std::sin(t) * s, cy + rx * std::cos(t) * s + ry * std::sin(t) * c);
    }
}

// The outlines of a path, curves and arcs turned into points.
QList<QPolygonF> parsePath(const QString& d) {
    QList<QPolygonF> rings;
    QPolygonF ring;
    Numbers n(d);
    QPointF at, start, control;
    QChar cmd, last;
    const auto close = [&] {
        if (ring.size() >= 3) rings << ring;
        ring.clear();
    };
    while (!n.done()) {
        QChar c;
        if (n.command(c)) cmd = c;
        else if (cmd.isNull()) break;
        else if (!n.atNumber()) {  // something unknown: leave it
            n.next();
            continue;
        }
        const bool rel = cmd.isLower();
        const QChar up = cmd.toUpper();
        const QPointF base = rel ? at : QPointF();
        double a[7];
        const auto read = [&n, &a](int count) {
            for (int i = 0; i < count; ++i)
                if (!n.number(a[i])) return false;
            return true;
        };
        if (up == 'Z') {
            close();
            at = start;
            last = up;
            cmd = QChar();  // numbers after Z are not allowed
            continue;
        }
        if (up == 'M') {
            if (!read(2)) break;
            close();
            at = start = base + QPointF(a[0], a[1]);
            ring << at;
            cmd = rel ? 'l' : 'L';  // further pairs are lines
        } else if (up == 'L') {
            if (!read(2)) break;
            at = base + QPointF(a[0], a[1]);
            ring << at;
        } else if (up == 'H') {
            if (!read(1)) break;
            at.setX((rel ? at.x() : 0) + a[0]);
            ring << at;
        } else if (up == 'V') {
            if (!read(1)) break;
            at.setY((rel ? at.y() : 0) + a[0]);
            ring << at;
        } else if (up == 'C' || up == 'S') {
            QPointF c1, c2, to;
            if (up == 'C') {
                if (!read(6)) break;
                c1 = base + QPointF(a[0], a[1]);
                c2 = base + QPointF(a[2], a[3]);
                to = base + QPointF(a[4], a[5]);
            } else {
                if (!read(4)) break;
                c1 = (last == 'C' || last == 'S') ? 2 * at - control : at;
                c2 = base + QPointF(a[0], a[1]);
                to = base + QPointF(a[2], a[3]);
            }
            curve(ring, at, c1, c2, to);
            control = c2;
            at = to;
        } else if (up == 'Q' || up == 'T') {
            QPointF q, to;
            if (up == 'Q') {
                if (!read(4)) break;
                q = base + QPointF(a[0], a[1]);
                to = base + QPointF(a[2], a[3]);
            } else {
                if (!read(2)) break;
                q = (last == 'Q' || last == 'T') ? 2 * at - control : at;
                to = base + QPointF(a[0], a[1]);
            }
            curve(ring, at, at + 2.0 / 3 * (q - at), to + 2.0 / 3 * (q - to), to);
            control = q;
            at = to;
        } else if (up == 'A') {
            bool large = false, sweep = false;
            double rx = 0, ry = 0, turn = 0, x = 0, y = 0;
            if (!n.number(rx) || !n.number(ry) || !n.number(turn) || !n.flag(large) || !n.flag(sweep) || !n.number(x) || !n.number(y)) break;
            const QPointF to = base + QPointF(x, y);
            arc(ring, at, rx, ry, turn, large, sweep, to);
            at = to;
        } else {
            break;
        }
        last = up;
    }
    close();
    return rings;
}

// "translate(10 20) rotate(45)": the last one is applied to the points first.
QTransform parseTransform(const QString& text) {
    static const QRegularExpression item(QStringLiteral("([a-zA-Z]+)\\s*\\(([^)]*)\\)"));
    QTransform all;
    for (auto it = item.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        const QString name = m.captured(1);
        Numbers n(m.captured(2));
        QList<double> v;
        for (double x = 0; n.number(x);) v << x;
        QTransform t;
        if (name == "matrix" && v.size() == 6) t = QTransform(v[0], v[1], v[2], v[3], v[4], v[5]);
        else if (name == "translate" && !v.isEmpty()) t = QTransform::fromTranslate(v[0], v.value(1));
        else if (name == "scale" && !v.isEmpty()) t = QTransform::fromScale(v[0], v.size() > 1 ? v[1] : v[0]);
        else if (name == "rotate" && !v.isEmpty()) {
            const QPointF c(v.value(1), v.value(2));
            t = QTransform::fromTranslate(-c.x(), -c.y()) * QTransform().rotate(v[0]) * QTransform::fromTranslate(c.x(), c.y());
        } else if (name == "skewX" && !v.isEmpty()) t = QTransform(1, 0, std::tan(v[0] * kPi / 180), 1, 0, 0);
        else if (name == "skewY" && !v.isEmpty()) t = QTransform(1, std::tan(v[0] * kPi / 180), 0, 1, 0, 0);
        all = t * all;
    }
    return all;
}

QPolygonF points(const QString& text) {
    Numbers n(text);
    QPolygonF ring;
    double x = 0, y = 0;
    while (n.number(x) && n.number(y)) ring << QPointF(x, y);
    return ring;
}

}  // namespace

QList<Shape> parseSvg(const QByteArray& data, QSizeF screen, QString* error) {
    struct Found {
        QString name;
        QList<QPolygonF> rings;
    };
    QList<Found> found;
    QRectF view;
    QList<QTransform> stack{QTransform()};
    int skipping = 0;  // inside definitions, clip paths and the like, which draw nothing themselves
    QXmlStreamReader xml(data);
    int counter = 0;
    while (!xml.atEnd()) {
        const auto token = xml.readNext();
        if (token == QXmlStreamReader::EndElement) {
            if (skipping) --skipping;
            else if (stack.size() > 1) stack.removeLast();
            continue;
        }
        if (token != QXmlStreamReader::StartElement) continue;
        const QString tag = xml.name().toString();
        const auto attr = [&xml](const char* name) { return xml.attributes().value(QLatin1String(name)).toString(); };
        if (skipping || tag == "defs" || tag == "clipPath" || tag == "mask" || tag == "symbol" || tag == "marker" ||
            tag == "pattern" || tag == "linearGradient" || tag == "radialGradient" || tag == "style" || tag == "metadata") {
            ++skipping;
            continue;
        }
        const QTransform here = parseTransform(attr("transform")) * stack.last();
        stack << here;
        if (tag == "svg" && view.isNull()) {
            Numbers n(attr("viewBox"));
            double v[4];
            if (n.number(v[0]) && n.number(v[1]) && n.number(v[2]) && n.number(v[3]) && v[2] > 0 && v[3] > 0)
                view = QRectF(v[0], v[1], v[2], v[3]);
            else if (length(attr("width")) > 0 && length(attr("height")) > 0)
                view = QRectF(0, 0, length(attr("width")), length(attr("height")));
            continue;
        }
        if (attr("display") == "none") continue;
        QList<QPolygonF> rings;
        if (tag == "rect") {
            const QRectF r(length(attr("x")), length(attr("y")), length(attr("width")), length(attr("height")));
            if (r.width() > 0 && r.height() > 0) rings << QPolygonF(r);
        } else if (tag == "circle" || tag == "ellipse") {
            const double rx = tag == "circle" ? length(attr("r")) : length(attr("rx"));
            const double ry = tag == "circle" ? rx : length(attr("ry"));
            if (rx > 0 && ry > 0) rings << ellipsePoints(QRectF(length(attr("cx")) - rx, length(attr("cy")) - ry, 2 * rx, 2 * ry));
        } else if (tag == "polygon" || tag == "polyline") {
            const QPolygonF ring = points(attr("points"));
            if (ring.size() >= 3) rings << ring;
        } else if (tag == "path") {
            rings = parsePath(attr("d"));
        }
        if (rings.isEmpty()) continue;
        for (QPolygonF& ring : rings) {
            if (ring.size() > 1 && ring.first() == ring.last()) ring.removeLast();
            ring = here.map(ring);
        }
        QString name = attr("id");
        if (name.isEmpty()) name = QStringLiteral("%1 %2").arg(tag).arg(++counter);
        found << Found{name.left(80), rings};
        if (found.size() >= 200) break;
    }
    if (xml.hasError() && found.isEmpty()) {
        if (error) *error = xml.errorString();
        return {};
    }
    if (found.isEmpty()) {
        if (error) *error = QStringLiteral("no shapes");
        return {};
    }
    // The drawing fills the screen as far as its proportions allow, in the middle.
    if (view.isNull())
        for (const Found& f : found)
            for (const QPolygonF& ring : f.rings) view = view.isNull() ? ring.boundingRect() : view.united(ring.boundingRect());
    if (view.width() <= 0 || view.height() <= 0) view.setSize(view.size().expandedTo(QSizeF(1, 1)));
    const double k = std::min(screen.width() / view.width(), screen.height() / view.height());
    const QPointF offset((screen.width() - view.width() * k) / 2, (screen.height() - view.height() * k) / 2);
    const QTransform place = QTransform::fromTranslate(-view.x(), -view.y()) * QTransform::fromScale(k, k) *
                             QTransform::fromTranslate(offset.x(), offset.y()) *
                             QTransform::fromScale(1 / screen.width(), 1 / screen.height());
    QList<Shape> shapes;
    for (const Found& f : found) {
        Shape s;
        s.kind = Shape::Kind::Polygon;
        s.name = f.name;
        for (const QPolygonF& ring : f.rings) s.rings << place.map(ring);
        shapes << s;
    }
    return shapes;
}

QList<Shape> readSvg(const QString& file, QSizeF screen, QString* error) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = f.errorString();
        return {};
    }
    return parseSvg(f.read(50 * 1024 * 1024), screen, error);
}

}  // namespace mask
