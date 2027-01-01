#pragma once
#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QPainterPath>
#include <QPolygonF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QTransform>
#include <memory>

#include "render/Geometry.h"

// Masks: shapes and pictures that black out parts of the output. Nothing here draws on the screen,
// so it can be tested.
namespace mask {

// Shapes are kept in fractions of the output screen (0..1). They may reach this far beyond each edge.
constexpr double kReach = 0.5;
constexpr int kUndoSteps = 20;

struct Shape {
    enum class Kind { Rectangle, Ellipse, Polygon, Image };
    Kind kind = Kind::Rectangle;
    QString name;
    QString group;          // shapes with the same group are chosen and moved together; empty: none
    bool additive = false;  // brings the picture back; otherwise the shape covers it
    bool hidden = false;    // left out for a while, kept in the list
    double feather = 0;     // width of the soft edge, in output pixels
    QRectF box;             // Rectangle, Ellipse and Image
    QList<QPolygonF> rings;  // Polygon; more than one ring leaves holes (even-odd)
    QString file;            // Image
    int channel = 0;         // of the image: 0 transparency, 1 red, 2 green, 3 blue
    bool invert = false;     // of the image
    double angle = 0;        // of the image: turned about the middle of its box, degrees clockwise
    double aspect = 16.0 / 9;  // of the image: width to height of the screen the angle is meant for

    QRectF bounds() const;
    QTransform spin() const;  // the turn of an image, in screen fractions
    QPainterPath path() const;  // in screen fractions
    void moveBy(QPointF delta);
    void mapBounds(const QRectF& to);  // stretches the shape into another bounding box
    // Turns the shape about a point, as it is seen on a screen of that width to height; rectangles and
    // ellipses become polygons.
    void rotate(double degrees, QPointF around, double aspect);
    bool operator==(const Shape&) const = default;
};

// The masks of one output screen, lowest first: a higher one wins where they overlap.
struct Set {
    QList<Shape> shapes;
    bool followGeometry = true;  // the masks go through corners, scale, shift, rotation and mirroring
    bool operator==(const Set&) const = default;
};

// How the masks are shown. Outlines and Translucent are for setting up, not for a show.
enum class Display { Off, On, Outlines, Translucent };

struct Preset {
    QString name;
    Set set;
};

QJsonObject toJson(const Set& set);
Set fromJson(const QJsonObject& o);  // values are limited to what the program can show

Shape rectangle(const QString& name);  // a new shape in the middle of the screen
Shape ellipse(const QString& name);
Shape toPolygon(const Shape& shape);  // rectangles and ellipses become points that can be moved

// From the masks (screen fractions) to where they land on the output (fractions). Identity when the
// masks do not follow the geometry. Perspective included, so it is a full 3x3 transform.
QTransform toOutput(const geom::Geometry& g, QSizeF screen, bool follow);

// The mask for the render thread: two bytes a pixel, how much of the picture is seen and the outline.
struct Bitmap {
    QSize size;          // covers -kReach .. 1 + kReach of the screen on both axes
    QByteArray pixels;   // rows of (seen, outline) pairs, no padding
    float outside = 1;   // beyond the bitmap
};
// Null when no shape is shown. outline: line width in output pixels, 0 = none.
std::shared_ptr<const Bitmap> compose(const Set& set, QSize screen, int outline);

// An image file as one channel (Grayscale8), white = the picture is seen. Cached; null if unreadable.
QImage channel(const QString& file, int channel, bool invert);
bool hasAlpha(const QString& file);

// The shapes of an SVG file, fitted into the middle of the screen. Empty, with a reason, if none.
QList<Shape> readSvg(const QString& file, QSizeF screen, QString* error);
QList<Shape> parseSvg(const QByteArray& data, QSizeF screen, QString* error);

}  // namespace mask
