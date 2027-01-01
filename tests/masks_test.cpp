#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

#include "core/Masks.h"

using mask::Shape;

namespace {
// How much of the picture is seen at a point of the screen (fractions), 0..255.
int seenAt(const mask::Bitmap& b, QPointF at) {
    const double span = 1 + 2 * mask::kReach;
    const int x = std::clamp(int((at.x() + mask::kReach) / span * b.size.width()), 0, b.size.width() - 1);
    const int y = std::clamp(int((at.y() + mask::kReach) / span * b.size.height()), 0, b.size.height() - 1);
    return static_cast<uchar>(b.pixels[(qsizetype(y) * b.size.width() + x) * 2]);
}
int lineAt(const mask::Bitmap& b, QPointF at) {
    const double span = 1 + 2 * mask::kReach;
    const int x = std::clamp(int((at.x() + mask::kReach) / span * b.size.width()), 0, b.size.width() - 1);
    const int y = std::clamp(int((at.y() + mask::kReach) / span * b.size.height()), 0, b.size.height() - 1);
    return static_cast<uchar>(b.pixels[(qsizetype(y) * b.size.width() + x) * 2 + 1]);
}
}  // namespace

class MasksTest : public QObject {
    Q_OBJECT
private slots:
    void nothingShownGivesNoBitmap() {
        QVERIFY(!mask::compose({}, {800, 600}, 0));
        mask::Set set;
        set.shapes << mask::rectangle("a");
        set.shapes[0].hidden = true;
        QVERIFY(!mask::compose(set, {800, 600}, 0));
    }

    void coveringShapeBlacksOutOnlyItself() {
        mask::Set set;
        set.shapes << mask::rectangle("cover");
        const auto b = mask::compose(set, {800, 600}, 0);
        QVERIFY(b);
        QCOMPARE(b->size, QSize(1600, 1200));
        QCOMPARE(b->outside, 1.f);
        QCOMPARE(seenAt(*b, {0.5, 0.5}), 0);
        QCOMPARE(seenAt(*b, {0.1, 0.1}), 255);
    }

    // A higher shape wins; a shape that brings the picture back cuts a hole into a covering one.
    void higherShapeWins() {
        mask::Set set;
        Shape cover = mask::rectangle("cover");
        cover.box = {0.1, 0.1, 0.8, 0.8};
        Shape hole = mask::ellipse("hole");
        hole.additive = true;
        hole.box = {0.4, 0.4, 0.2, 0.2};
        set.shapes << cover << hole;
        auto b = mask::compose(set, {800, 600}, 0);
        QCOMPARE(seenAt(*b, {0.5, 0.5}), 255);
        QCOMPARE(seenAt(*b, {0.2, 0.2}), 0);
        set.shapes.swapItemsAt(0, 1);  // the covering one on top now
        set.shapes[0].additive = true;
        b = mask::compose(set, {800, 600}, 0);
        QCOMPARE(seenAt(*b, {0.5, 0.5}), 0);
    }

    void onlyRevealingShapesShowOnlyThemselves() {
        mask::Set set;
        Shape window = mask::rectangle("window");
        window.additive = true;
        set.shapes << window;
        const auto b = mask::compose(set, {800, 600}, 0);
        QCOMPARE(b->outside, 0.f);
        QCOMPARE(seenAt(*b, {0.5, 0.5}), 255);
        QCOMPARE(seenAt(*b, {0.1, 0.1}), 0);
    }

    void featherMakesASoftEdge() {
        mask::Set set;
        Shape cover = mask::rectangle("soft");
        cover.box = {0.25, 0, 0.5, 1};
        cover.feather = 60;
        set.shapes << cover;
        const auto b = mask::compose(set, {1000, 1000}, 0);
        const int edge = seenAt(*b, {0.25, 0.5});
        QVERIFY2(edge > 60 && edge < 200, qPrintable(QString::number(edge)));
        QVERIFY(seenAt(*b, {0.2, 0.5}) > edge);
        QVERIFY(seenAt(*b, {0.3, 0.5}) < edge);
        QCOMPARE(seenAt(*b, {0.5, 0.5}), 0);
    }

    void shapesMayReachBeyondTheScreen() {
        mask::Set set;
        Shape cover = mask::rectangle("big");
        cover.box = {-0.4, -0.4, 0.6, 0.6};
        set.shapes << cover;
        const auto b = mask::compose(set, {800, 600}, 0);
        QCOMPARE(seenAt(*b, {-0.3, -0.3}), 0);
        QCOMPARE(seenAt(*b, {0.1, 0.1}), 0);
        QCOMPARE(seenAt(*b, {0.3, 0.3}), 255);
    }

    void outlinesAreDrawnApart() {
        mask::Set set;
        set.shapes << mask::rectangle("r");
        const auto b = mask::compose(set, {800, 600}, 5);
        QVERIFY(lineAt(*b, {0.35, 0.5}) > 200);
        QCOMPARE(lineAt(*b, {0.5, 0.5}), 0);
        QCOMPARE(seenAt(*b, {0.5, 0.5}), 0);
    }

    // White lets the picture through, whichever way the layer works.
    void imageUsesTheChosenChannel() {
        QTemporaryDir dir;
        QImage image(100, 100, QImage::Format_ARGB32);
        image.fill(qRgba(255, 0, 0, 255));
        for (int y = 0; y < 100; ++y)
            for (int x = 50; x < 100; ++x) image.setPixel(x, y, qRgba(0, 255, 0, 0));
        const QString file = dir.filePath("matte.png");
        QVERIFY(image.save(file));
        QVERIFY(mask::hasAlpha(file));
        mask::Set set;
        Shape matte;
        matte.kind = Shape::Kind::Image;
        matte.box = {0, 0, 1, 1};
        matte.file = file;
        matte.channel = 1;  // red: the left half is white
        set.shapes << matte;
        auto b = mask::compose(set, {400, 400}, 0);
        QCOMPARE(seenAt(*b, {0.2, 0.5}), 255);
        QCOMPARE(seenAt(*b, {0.8, 0.5}), 0);
        set.shapes[0].invert = true;
        b = mask::compose(set, {400, 400}, 0);
        QCOMPARE(seenAt(*b, {0.2, 0.5}), 0);
        QCOMPARE(seenAt(*b, {0.8, 0.5}), 255);
        set.shapes[0] = matte;
        set.shapes[0].channel = 0;  // transparency: opaque on the left
        set.shapes[0].additive = true;
        b = mask::compose(set, {400, 400}, 0);
        QCOMPARE(seenAt(*b, {0.2, 0.5}), 255);
        QCOMPARE(seenAt(*b, {0.8, 0.5}), 0);
    }

    void jsonRoundTrip() {
        mask::Set set;
        set.followGeometry = false;
        Shape a = mask::ellipse("Okno Ä…Ä™");
        a.feather = 12;
        a.additive = true;
        Shape b = mask::toPolygon(mask::rectangle("poly"));
        b.rings << QPolygonF{{0.1, 0.1}, {0.2, 0.1}, {0.15, 0.2}};
        b.hidden = true;
        b.group = "frame";
        Shape c;
        c.kind = Shape::Kind::Image;
        c.box = {-0.2, 0.1, 1.2, 0.5};
        c.file = "C:/masks/matte.png";
        c.channel = 2;
        c.invert = true;
        c.angle = 30;
        c.aspect = 1.5;
        set.shapes << a << b << c;
        const QByteArray text = QJsonDocument(mask::toJson(set)).toJson();
        QCOMPARE(mask::fromJson(QJsonDocument::fromJson(text).object()), set);
    }

    void turnsAsOnTheScreen() {
        // A square of the screen's fractions is wider than high on a 16:9 screen; turned, it stands up.
        Shape r = mask::rectangle("r");
        r.box = {0.4, 0.4, 0.2, 0.2};
        r.rotate(90, r.box.center(), 16.0 / 9);
        QCOMPARE(r.kind, Shape::Kind::Polygon);
        const QRectF b = r.bounds();
        QVERIFY(std::abs(b.width() - 0.2 * 9 / 16) < 1e-6);
        QVERIFY(std::abs(b.height() - 0.2 * 16 / 9) < 1e-6);
        QVERIFY(std::abs(b.center().x() - 0.5) < 1e-6 && std::abs(b.center().y() - 0.5) < 1e-6);
        // An image keeps its box and gets an angle; its path and bounds are turned.
        Shape i;
        i.kind = Shape::Kind::Image;
        i.box = {0.4, 0.4, 0.2, 0.2};
        i.rotate(90, {0.5, 0.5}, 1);
        QCOMPARE(i.box, QRectF(0.4, 0.4, 0.2, 0.2));
        QCOMPARE(i.angle, 90.0);
        i.rotate(45, {0.5, 0.5}, 1);
        QVERIFY(i.bounds().width() > 0.28);  // a square on its corner
        i.rotate(-135, {0.5, 0.5}, 1);
        QCOMPARE(i.angle, 0.0);
    }

    void polygonKeepsItsPlace() {
        const Shape r = mask::rectangle("r");
        const Shape p = mask::toPolygon(r);
        QCOMPARE(p.kind, Shape::Kind::Polygon);
        QCOMPARE(p.bounds(), r.box);
        const Shape e = mask::toPolygon(mask::ellipse("e"));
        QVERIFY(std::abs(e.bounds().width() - r.box.width()) < 1e-9);
        Shape moved = p;
        moved.mapBounds({0, 0, 0.6, 0.15});
        QVERIFY(std::abs(moved.bounds().width() - 0.6) < 1e-9);
        QVERIFY(std::abs(moved.bounds().height() - 0.15) < 1e-9);
    }

    void followsTheCornersOnlyWhenAsked() {
        geom::Geometry g;
        g.corners[1] = {0.9, 0.1};
        const QTransform on = mask::toOutput(g, {1920, 1080}, true);
        const QPointF corner = on.map(QPointF(1, 0));
        QVERIFY(std::abs(corner.x() - 0.9) < 1e-9 && std::abs(corner.y() - 0.1) < 1e-9);
        QVERIFY(mask::toOutput(g, {1920, 1080}, false).isIdentity());
        QVERIFY(mask::toOutput(geom::Geometry{}, {1920, 1080}, true).map(QPointF(0.3, 0.7)) == QPointF(0.3, 0.7));
        geom::Geometry mirrored;
        mirrored.flipH = true;
        const QPointF m = mask::toOutput(mirrored, {1920, 1080}, true).map(QPointF(0.2, 0.5));
        QVERIFY(std::abs(m.x() - 0.8) < 1e-9);
        geom::Geometry shifted;
        shifted.shiftX = 0.1;
        QVERIFY(std::abs(mask::toOutput(shifted, {1920, 1080}, true).map(QPointF(0.5, 0.5)).x() - 0.6) < 1e-9);
    }

    void svgShapesArePlacedOnTheScreen() {
        const QByteArray svg =
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 200 100'>"
            "<defs><rect id='hidden' width='5' height='5'/></defs>"
            "<rect id='left' x='0' y='0' width='100' height='100'/>"
            "<g transform='translate(100 0)'><circle cx='50' cy='50' r='25'/></g>"
            "<path id='tri' d='M10,90 l20-20 h20 z m100 0 a10 10 0 0 1 20 0 Q130 60 110 90z'/>"
            "<polygon points='150,10 190,10 170,40'/>"
            "</svg>";
        QString error;
        const QList<Shape> shapes = mask::parseSvg(svg, {1920, 960}, &error);
        QVERIFY2(shapes.size() == 4, qPrintable(error));
        QCOMPARE(shapes[0].name, QString("left"));
        // 200 x 100 fills a 2:1 screen: the left square is the left half.
        const QRectF left = shapes[0].bounds();
        QVERIFY(std::abs(left.right() - 0.5) < 1e-9 && std::abs(left.bottom() - 1) < 1e-9);
        const QRectF circle = shapes[1].bounds();
        QVERIFY(std::abs(circle.center().x() - 0.75) < 1e-6 && std::abs(circle.width() - 0.25) < 1e-3);
        QCOMPARE(shapes[2].rings.size(), 2);
        QVERIFY(mask::parseSvg("<svg/>", {100, 100}, &error).isEmpty());
        QVERIFY(mask::parseSvg("not xml", {100, 100}, &error).isEmpty());
    }
};

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    MasksTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "masks_test.moc"
