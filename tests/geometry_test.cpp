#include <QTest>

#include "render/Geometry.h"

using namespace geom;

static bool near(QPointF a, QPointF b) { return std::hypot(a.x() - b.x(), a.y() - b.y()) < 1e-9; }

class GeometryTest : public QObject {
    Q_OBJECT
private slots:
    void cornersMapToQuad() {
        const std::array<QPointF, 4> q{QPointF(10, 20), QPointF(900, 5), QPointF(1000, 700), QPointF(0, 600)};
        const Mat3 m = squareToQuad(q);
        const std::array<QPointF, 4> unit{QPointF(0, 0), QPointF(1, 0), QPointF(1, 1), QPointF(0, 1)};
        for (int i = 0; i < 4; ++i) QVERIFY(near(m.map(unit[i]), q[i]));
    }

    void inverseReturnsToSquare() {
        const Mat3 m = squareToQuad({QPointF(0.1, 0.05), QPointF(0.95, 0), QPointF(1, 1), QPointF(0, 0.9)});
        Mat3 inv;
        QVERIFY(invert(m, inv));
        QVERIFY(near(inv.map(m.map({0.3, 0.7})), {0.3, 0.7}));
    }

    void perspectiveIsNotBilinear() {
        // Trapezoid: the centre of the square must land on the crossing of the diagonals.
        const Mat3 m = squareToQuad({QPointF(1, 0), QPointF(3, 0), QPointF(4, 2), QPointF(0, 2)});
        QVERIFY(near(m.map({0.5, 0.5}), {2, 2.0 / 3}));
    }

    void rotationMovesCorners() {
        Geometry g;
        g.rotation = 90;  // clockwise: the top-left of the screen shows the bottom-left of the source
        const Mat3 m = pictureToSource(g);
        QVERIFY(near(m.map({0, 0}), {0, 1}));
        QVERIFY(near(m.map({1, 0}), {0, 0}));
        g.rotation = 270;
        QVERIFY(near(pictureToSource(g).map({0, 0}), {1, 0}));
    }

    void flipAfterRotation() {
        Geometry g;
        g.flipH = true;
        QVERIFY(near(pictureToSource(g).map({0, 0}), {1, 0}));
        g.rotation = 90;  // mirror of the rotated picture: screen top-left shows source top-left
        QVERIFY(near(pictureToSource(g).map({0, 0}), {0, 0}));
    }

    void cropLimitsSource() {
        Geometry g;
        g.cropLeft = 0.1;
        g.cropTop = 0.2;
        g.cropRight = 0.3;
        g.cropBottom = 0.1;
        const Mat3 m = pictureToSource(g);
        QVERIFY(near(m.map({0, 0}), {0.1, 0.2}));
        QVERIFY(near(m.map({1, 1}), {0.7, 0.9}));
    }

    void nearestCornerInPixels() {
        const Geometry g;
        QCOMPARE(nearestCorner(g.corners, {0.3, 0.2}, 16.0 / 9), 0);
        QCOMPARE(nearestCorner(g.corners, {0.7, 0.4}, 16.0 / 9), 1);
        QCOMPARE(nearestCorner(g.corners, {0.9, 0.9}, 16.0 / 9), 2);
        QCOMPARE(nearestCorner(g.corners, {0.1, 0.8}, 16.0 / 9), 3);
    }

    void containKeepsAspect() {
        Geometry g;
        QCOMPARE(fitRect(g, {1920, 1080}, {1080, 1920}), QRectF(0, 656.25, 1080, 607.5));
        g.rotation = 90;
        QCOMPARE(fitRect(g, {1920, 1080}, {1080, 1920}), QRectF(0, 0, 1080, 1920));
    }

    void scaleKeepsTheCentre() {
        Geometry g;
        g.scaleX = 0.5;
        g.scaleY = 1.5;
        QCOMPARE(fitRect(g, {1920, 1080}, {1920, 1080}), QRectF(480, -270, 960, 1620));
        g.fit = Geometry::Fit::Stretch;
        QCOMPARE(fitRect(g, {100, 100}, {1920, 1080}), QRectF(480, -270, 960, 1620));
    }

    void shiftMovesByScreens() {
        Geometry g;
        g.shiftX = 0.5;
        g.shiftY = -3;
        QCOMPARE(fitRect(g, {1920, 1080}, {1920, 1080}), QRectF(960, -3240, 1920, 1080));
        QVERIFY(near(pictureCorner(g, {1920, 1080}, {1920, 1080}, 0), {960, -3240}));
    }

    void pictureCornerFollowsThePin() {
        Geometry g;
        const QSizeF screen(1920, 1080);
        QVERIFY(near(pictureCorner(g, {1920, 1080}, screen, 2), {1920, 1080}));  // fills the screen
        g.scaleX = 0.5;
        QVERIFY(near(pictureCorner(g, {1920, 1080}, screen, 0), {480, 0}));
        QVERIFY(near(pictureCorner(g, {1920, 1080}, screen, 1), {1440, 0}));
        g.scaleX = 1;
        g.corners = {QPointF(0.1, 0.1), QPointF(0.9, 0), QPointF(1, 1), QPointF(0, 0.8)};
        for (int i = 0; i < 4; ++i)  // a picture that fills the screen ends at the pinned corners
            QVERIFY(near(pictureCorner(g, {1920, 1080}, screen, i), {g.corners[i].x() * 1920, g.corners[i].y() * 1080}));
    }
};

QTEST_APPLESS_MAIN(GeometryTest)
#include "geometry_test.moc"
