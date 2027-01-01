#include "app/MaskEditor.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QScrollBar>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <tuple>

#include "app/Dialogs.h"
#include "app/Shortcuts.h"
#include "app/Theme.h"
#include "app/Widgets.h"
#include "core/Lang.h"
#include "render/RenderThread.h"

namespace {

const QColor coverColor{0xff, 0x6a, 0x3d}, revealColor{0x4c, 0xd9, 0x7b};
constexpr double kGrab = 7;  // pixels around a point or an edge that still take it

double distance(QPointF a, QPointF b) { return std::hypot(a.x() - b.x(), a.y() - b.y()); }

// How far a point lies from a segment, and where on it.
double toSegment(QPointF p, QPointF a, QPointF b, QPointF* at) {
    const QPointF d = b - a;
    const double length = d.x() * d.x() + d.y() * d.y();
    const double t = length > 0 ? std::clamp(((p.x() - a.x()) * d.x() + (p.y() - a.y()) * d.y()) / length, 0.0, 1.0) : 0;
    *at = a + t * d;
    return distance(p, *at);
}

QPushButton* flatButton(const QString& text, const QString& tip = {}) {
    auto* b = new QPushButton(text);
    b->setFocusPolicy(Qt::NoFocus);
    if (!tip.isEmpty()) b->setToolTip(tip);
    return b;
}

MaskEditor* shownEditor = nullptr;
int shownEditors = 0;

}  // namespace

// ---- the drawing -----------------------------------------------------------------------------

MaskCanvas::MaskCanvas(AppCore* core, QWidget* parent) : QWidget(parent), core_(core) {
    setMouseTracking(true);
    setFocusPolicy(Qt::ClickFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    connect(core_, &AppCore::masksChanged, this, [this] {
        const int n = int(core_->masks().shapes.size());
        if (!selection_.isEmpty() && selection_.last() >= n) {
            QList<int> kept;
            for (int i : selection_)
                if (i < n) kept << i;
            setSelection(kept);
        }
        update();
    });
    connect(core_, &AppCore::pictureChanged, this, qOverload<>(&QWidget::update));
}

void MaskCanvas::setBackground(const QImage& image) {
    background_ = image;
    update();
}

QSizeF MaskCanvas::output() const { return QSizeF(core_->outputPixels()); }

double MaskCanvas::scale() const {
    const QSizeF o = output();
    return zoom_ * std::min(width() / (o.width() * 1.2), height() / (o.height() * 1.2));
}

QTransform MaskCanvas::maskToOutput() const {
    return mask::toOutput(core_->picture().geometry, output(), core_->masks().followGeometry);
}

QTransform MaskCanvas::outputToWidget() const {
    const QSizeF o = output() * scale();
    return QTransform::fromTranslate(-centre_.x(), -centre_.y()) * QTransform::fromScale(o.width(), o.height()) *
           QTransform::fromTranslate(width() / 2.0, height() / 2.0);
}

QPointF MaskCanvas::toMask(QPointF widget) const {
    bool ok = false;
    const QTransform back = maskToWidget().inverted(&ok);
    return ok ? back.map(widget) : QPointF();
}

void MaskCanvas::fit() {
    zoom_ = 1;
    centre_ = {0.5, 0.5};
    update();
}

void MaskCanvas::zoomBy(double factor) {
    zoom_ = std::clamp(zoom_ * factor, 0.3, 12.0);
    update();
}

void MaskCanvas::setTool(Tool tool) {
    if (tool_ == tool) return;
    tool_ = tool;
    drawing_.clear();
    setCursor(tool == Tool::Draw ? Qt::CrossCursor : Qt::ArrowCursor);
    if (toolChanged) toolChanged();
    update();
}

void MaskCanvas::setSelection(QList<int> indices) {
    std::sort(indices.begin(), indices.end());
    indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
    if (indices == selection_) return;
    selection_ = indices;
    if (tool_ == Tool::Points && single() < 0) {
        tool_ = Tool::Select;
        setCursor(Qt::ArrowCursor);
    }
    if (selectionChanged) selectionChanged();
    update();
}

int MaskCanvas::shapeAt(QPointF widget) const {
    const QPointF m = toMask(widget);
    const auto& shapes = core_->masks().shapes;
    for (int i = int(shapes.size()) - 1; i >= 0; --i) {  // the top one first
        const mask::Shape& s = shapes[i];
        if (s.hidden) continue;
        if (s.path().contains(m)) return i;
    }
    return -1;
}

QList<int> MaskCanvas::together(int index) const {
    const auto& shapes = core_->masks().shapes;
    if (index < 0 || index >= shapes.size()) return {};
    const QString group = shapes[index].group;
    if (group.isEmpty()) return {index};
    QList<int> all;
    for (int i = 0; i < shapes.size(); ++i)
        if (shapes[i].group == group) all << i;
    return all;
}

QRectF MaskCanvas::selectionBounds() const {
    QRectF all;
    const auto& shapes = core_->masks().shapes;
    for (int i : selection_)
        if (i < shapes.size()) all = all.isNull() ? shapes[i].bounds() : all.united(shapes[i].bounds());
    return all;
}

int MaskCanvas::handleAt(QPointF widget) const {
    if (selection_.isEmpty()) return -1;
    const QRectF b = selectionBounds();
    const QPointF points[8] = {b.topLeft(), {b.center().x(), b.top()}, b.topRight(), {b.right(), b.center().y()},
                               b.bottomRight(), {b.center().x(), b.bottom()}, b.bottomLeft(), {b.left(), b.center().y()}};
    const QTransform t = maskToWidget();
    for (int i = 0; i < 8; ++i)
        if (distance(t.map(points[i]), widget) <= kGrab) return i;
    return -1;
}

double MaskCanvas::aspect() const {
    const QSizeF o = output();
    return o.height() > 0 ? o.width() / o.height() : 16.0 / 9;
}

QPointF MaskCanvas::turnHandle() const {
    const QRectF b = selectionBounds();
    return maskToWidget().map(QPointF(b.center().x(), b.top())) + QPointF(0, -24);
}

bool MaskCanvas::snapping(const QMouseEvent* e) const { return snap_ && !(e->modifiers() & Qt::AltModifier); }

void MaskCanvas::targets(QList<double>* xs, QList<double>* ys, bool points) const {
    *xs = {0, 0.5, 1};
    *ys = {0, 0.5, 1};
    const auto& shapes = core_->masks().shapes;
    for (int i = 0; i < shapes.size(); ++i) {
        if (selection_.contains(i) && !(points && drag_ == Drag::Point)) continue;
        const mask::Shape& s = shapes[i];
        const bool own = selection_.contains(i);  // only its other points: its box moves with the point
        if (!own) {
            const QRectF b = s.bounds();
            *xs << b.left() << b.center().x() << b.right();
            *ys << b.top() << b.center().y() << b.bottom();
        }
        if (!points || s.kind == mask::Shape::Kind::Image) continue;
        const QList<QPolygonF> rings = mask::toPolygon(s).rings;
        for (int r = 0; r < rings.size(); ++r)
            for (int k = 0; k < rings[r].size(); ++k) {
                if (own && r == ring_ && k == point_) continue;  // not the point being dragged
                *xs << rings[r][k].x();
                *ys << rings[r][k].y();
            }
    }
}

bool MaskCanvas::pull(const QList<double>& mine, const QList<double>& targets, double tolerance, double* shift, double* line) const {
    double best = tolerance;
    bool found = false;
    for (double m : mine)
        for (double t : targets)
            if (const double d = std::abs(t - m); d < best) {
                best = d;
                *shift = t - m;
                *line = t;
                found = true;
            }
    return found;
}

QList<QPolygonF> MaskCanvas::points() const {
    if (single() < 0) return {};
    const mask::Shape& s = core_->masks().shapes[single()];
    if (s.kind == mask::Shape::Kind::Image) return {};
    return mask::toPolygon(s).rings;
}

bool MaskCanvas::pointAt(QPointF widget, int* ring, int* point) const {
    const QList<QPolygonF> rings = points();
    const QTransform t = maskToWidget();
    double best = kGrab;
    bool found = false;
    for (int r = 0; r < rings.size(); ++r)
        for (int i = 0; i < rings[r].size(); ++i)
            if (const double d = distance(t.map(rings[r][i]), widget); d <= best) {
                best = d;
                *ring = r;
                *point = i;
                found = true;
            }
    return found;
}

bool MaskCanvas::edgeAt(QPointF widget, int* ring, int* after, QPointF* at) const {
    const QList<QPolygonF> rings = points();
    const QTransform t = maskToWidget();
    double best = kGrab;
    bool found = false;
    for (int r = 0; r < rings.size(); ++r) {
        const QPolygonF shown = t.map(rings[r]);
        for (int i = 0; i < shown.size(); ++i) {
            QPointF on;
            if (const double d = toSegment(widget, shown[i], shown[(i + 1) % shown.size()], &on); d <= best) {
                best = d;
                *ring = r;
                *after = i;
                *at = toMask(on);
                found = true;
            }
        }
    }
    return found;
}

void MaskCanvas::change(const mask::Shape& shape) {
    if (single() < 0) return;
    mask::Set set = core_->masks();
    set.shapes[single()] = shape;
    core_->setMasks(set);
}

void MaskCanvas::changeSelected(const std::function<void(mask::Shape&, const mask::Shape& before)>& f) {
    mask::Set set = core_->masks();
    for (int k = 0; k < selection_.size(); ++k) {
        const int i = selection_[k];
        if (i >= set.shapes.size()) continue;
        f(set.shapes[i], k < pressShapes_.size() ? pressShapes_[k] : set.shapes[i]);
    }
    core_->setMasks(set);
}

void MaskCanvas::removePoint(int ring, int point) {
    mask::Shape s = mask::toPolygon(core_->masks().shapes[single()]);
    if (s.rings[ring].size() <= 3) {
        if (s.rings.size() == 1) return;  // a polygon keeps at least three points
        s.rings.removeAt(ring);
    } else {
        s.rings[ring].removeAt(point);
    }
    core_->newMaskStep();
    change(s);
}

void MaskCanvas::finishDrawing() {
    // A double click leaves the last point twice.
    while (drawing_.size() > 3 && distance(drawing_.last(), drawing_[drawing_.size() - 2]) < 1e-4) drawing_.removeLast();
    if (drawing_.size() >= 3) {
        mask::Shape s;
        s.kind = mask::Shape::Kind::Polygon;
        s.rings = {drawing_};
        drawing_.clear();
        if (drawn) drawn(s);
    }
    drawing_.clear();
    update();
}

void MaskCanvas::mousePressEvent(QMouseEvent* e) {
    const QPointF p = e->position();
    pressWidget_ = p;
    pressMask_ = toMask(p);
    pressCentre_ = centre_;
    if (e->button() == Qt::MiddleButton || e->button() == Qt::RightButton) {
        drag_ = Drag::Pan;
        rightClick_ = e->button() == Qt::RightButton;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (e->button() != Qt::LeftButton) return;
    if (tool_ == Tool::Draw) {
        if (drawing_.size() >= 3 && distance(maskToWidget().map(drawing_.first()), p) <= kGrab * 1.5) {
            finishDrawing();
            return;
        }
        drawing_ << pressMask_;
        update();
        return;
    }
    const auto keep = [this] {
        pressShapes_.clear();
        for (int i : selection_) pressShapes_ << core_->masks().shapes[i];
        pressBounds_ = selectionBounds();
    };
    if (tool_ == Tool::Points && pointAt(p, &ring_, &point_)) {
        drag_ = Drag::Point;
        pressShape_ = mask::toPolygon(core_->masks().shapes[single()]);
        return;
    }
    if (tool_ == Tool::Select && !selection_.isEmpty() && distance(turnHandle(), p) <= kGrab + 1) {
        drag_ = Drag::Turn;
        keep();
        pivot_ = pressBounds_.center();
        const QPointF v = pressMask_ - pivot_;
        pressAngle_ = std::atan2(v.y(), v.x() * aspect()) * 180 / std::numbers::pi;
        turned_ = 0;
        return;
    }
    if (tool_ == Tool::Select && (handle_ = handleAt(p)) >= 0) {
        drag_ = Drag::Handle;
        keep();
        return;
    }
    const int hit = shapeAt(p);
    const QList<int> unit = together(hit);
    // Ctrl takes one shape, also out of its group; Shift adds the whole group. Again: away again.
    if (e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier)) {
        if (hit < 0) return;
        const bool one = e->modifiers() & Qt::ControlModifier;
        QList<int> chosen = selection_;
        bool wholeGroup = unit.size() > 1;
        for (int i : unit) wholeGroup = wholeGroup && selection_.contains(i);
        if (one && wholeGroup) chosen = {hit};  // inside a chosen group: only this shape of it
        else if (one && selection_.contains(hit)) chosen.removeAll(hit);
        else if (one) chosen << hit;
        else if (selection_.contains(hit))
            for (int i : unit) chosen.removeAll(i);
        else
            chosen << unit;
        setSelection(chosen);
        return;
    }
    // A click on something already chosen keeps the whole choice, to move it.
    if (hit < 0 || !selection_.contains(hit)) setSelection(unit);
    if (hit >= 0) {
        drag_ = Drag::Move;
        keep();
    } else {
        drag_ = Drag::Pan;  // empty space moves the view
    }
}

void MaskCanvas::mouseMoveEvent(QMouseEvent* e) {
    const QPointF p = e->position();
    hover_ = p;
    const QPointF m = toMask(p);
    switch (drag_) {
    case Drag::Pan: {
        const QSizeF o = output() * scale();
        centre_ = pressCentre_ - QPointF((p.x() - pressWidget_.x()) / o.width(), (p.y() - pressWidget_.y()) / o.height());
        update();
        return;
    }
    case Drag::Move: {
        QPointF by = m - pressMask_;
        guideX_.clear();
        guideY_.clear();
        if (snapping(e)) {
            QList<double> xs, ys;
            targets(&xs, &ys, false);
            const QRectF b = pressBounds_.translated(by);
            const QSizeF px = output() * scale();
            double shift, line;
            if (pull({b.left(), b.center().x(), b.right()}, xs, 8 / px.width(), &shift, &line)) {
                by.rx() += shift;
                guideX_ << line;
            }
            if (pull({b.top(), b.center().y(), b.bottom()}, ys, 8 / px.height(), &shift, &line)) {
                by.ry() += shift;
                guideY_ << line;
            }
        }
        changeSelected([by](mask::Shape& s, const mask::Shape& before) {
            s = before;
            s.moveBy(by);
        });
        return;
    }
    case Drag::Point: {
        QPointF to = m;
        guideX_.clear();
        guideY_.clear();
        if (snapping(e)) {
            QList<double> xs, ys;
            targets(&xs, &ys, true);
            const QSizeF px = output() * scale();
            double shift, line;
            if (pull({m.x()}, xs, 8 / px.width(), &shift, &line)) {
                to.rx() += shift;
                guideX_ << line;
            }
            if (pull({m.y()}, ys, 8 / px.height(), &shift, &line)) {
                to.ry() += shift;
                guideY_ << line;
            }
        }
        mask::Shape s = pressShape_;
        s.rings[ring_][point_] = to;
        change(s);
        return;
    }
    case Drag::Handle: {
        const QRectF b = pressBounds_;
        const int h = handle_;
        double left = b.left(), top = b.top(), right = b.right(), bottom = b.bottom();
        if (h == 0 || h == 6 || h == 7) left = m.x();
        if (h == 2 || h == 3 || h == 4) right = m.x();
        if (h == 0 || h == 1 || h == 2) top = m.y();
        if (h == 4 || h == 5 || h == 6) bottom = m.y();
        QRectF r = QRectF(QPointF(left, top), QPointF(right, bottom));
        // Shift keeps the proportions at a corner.
        if (e->modifiers() & Qt::ShiftModifier && h % 2 == 0 && b.width() > 0 && b.height() > 0) {
            const double k = std::max(std::abs(r.width()) / b.width(), std::abs(r.height()) / b.height());
            const QPointF fixed = h == 0 ? b.bottomRight() : h == 2 ? b.bottomLeft() : h == 4 ? b.topLeft() : b.topRight();
            const QPointF dir((h == 2 || h == 4) ? 1 : -1, (h == 4 || h == 6) ? 1 : -1);
            r = QRectF(fixed, fixed + QPointF(dir.x() * b.width() * k, dir.y() * b.height() * k));
        }
        guideX_.clear();
        guideY_.clear();
        if (snapping(e) && !(e->modifiers() & Qt::ShiftModifier)) {
            QList<double> xs, ys;
            targets(&xs, &ys, false);
            const QSizeF px = output() * scale();
            const auto edge = [&](double value, QList<double>& lines, const QList<double>& to, double tolerance) {
                double shift, line;
                if (!pull({value}, to, tolerance, &shift, &line)) return value;
                lines << line;
                return value + shift;
            };
            if (h == 0 || h == 6 || h == 7) r.setLeft(edge(r.left(), guideX_, xs, 8 / px.width()));
            if (h == 2 || h == 3 || h == 4) r.setRight(edge(r.right(), guideX_, xs, 8 / px.width()));
            if (h == 0 || h == 1 || h == 2) r.setTop(edge(r.top(), guideY_, ys, 8 / px.height()));
            if (h == 4 || h == 5 || h == 6) r.setBottom(edge(r.bottom(), guideY_, ys, 8 / px.height()));
        }
        r = r.normalized();
        if (r.width() < 0.002) r.setWidth(0.002);
        if (r.height() < 0.002) r.setHeight(0.002);
        // Every shape keeps its place inside the box of the whole choice.
        const double sx = b.width() > 1e-9 ? r.width() / b.width() : 1, sy = b.height() > 1e-9 ? r.height() / b.height() : 1;
        changeSelected([&](mask::Shape& s, const mask::Shape& before) {
            s = before;
            const QRectF own = before.bounds();
            s.mapBounds(QRectF(r.left() + (own.left() - b.left()) * sx, r.top() + (own.top() - b.top()) * sy,
                               std::max(own.width() * sx, 1e-4), std::max(own.height() * sy, 1e-4)));
        });
        return;
    }
    case Drag::Turn: {
        const QPointF v = m - pivot_;
        double angle = std::atan2(v.y(), v.x() * aspect()) * 180 / std::numbers::pi - pressAngle_;
        angle = std::remainder(angle, 360.0);
        if (e->modifiers() & Qt::ShiftModifier) angle = std::round(angle / 15) * 15;  // steps of 15 degrees
        else if (snapping(e) && std::abs(angle - std::round(angle / 90) * 90) < 4) angle = std::round(angle / 90) * 90;
        turned_ = angle;
        const double a = aspect();
        const QPointF pivot = pivot_;
        changeSelected([angle, pivot, a](mask::Shape& s, const mask::Shape& before) {
            s = before;
            s.rotate(angle, pivot, a);
        });
        return;
    }
    default: break;
    }
    // What the mouse would take.
    int ring, point;
    if (tool_ == Tool::Draw) setCursor(Qt::CrossCursor);
    else if (tool_ == Tool::Points && pointAt(p, &ring, &point)) setCursor(Qt::SizeAllCursor);
    else if (tool_ == Tool::Select && !selection_.isEmpty() && distance(turnHandle(), p) <= kGrab + 1) setCursor(Qt::PointingHandCursor);
    else if (tool_ == Tool::Select && handleAt(p) >= 0) setCursor(handleAt(p) % 4 == 0 ? Qt::SizeFDiagCursor : handleAt(p) % 4 == 2 ? Qt::SizeBDiagCursor : handleAt(p) % 4 == 1 ? Qt::SizeVerCursor : Qt::SizeHorCursor);
    else if (shapeAt(p) >= 0) setCursor(Qt::SizeAllCursor);
    else setCursor(Qt::ArrowCursor);
    update();
}

void MaskCanvas::mouseReleaseEvent(QMouseEvent* e) {
    if (drag_ == Drag::Pan) setCursor(Qt::ArrowCursor);
    const bool menu = rightClick_ && e->button() == Qt::RightButton && distance(e->position(), pressWidget_) < 4;
    drag_ = Drag::None;
    rightClick_ = false;
    guideX_.clear();
    guideY_.clear();
    update();
    if (!menu) return;
    // The menu is about what lies under the mouse; what is already chosen stays chosen.
    if (const int hit = shapeAt(e->position()); hit < 0 || !selection_.contains(hit)) setSelection(together(hit));
    if (menuRequested) menuRequested(e->globalPosition().toPoint());
}

void MaskCanvas::mouseDoubleClickEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    const QPointF p = e->position();
    if (tool_ == Tool::Draw) {
        finishDrawing();
        return;
    }
    if (tool_ != Tool::Points) {
        // A double click on a shape edits its points, also inside a group.
        if (const int hit = shapeAt(p); hit >= 0 && core_->masks().shapes[hit].kind != mask::Shape::Kind::Image) {
            select(hit);
            setTool(Tool::Points);
        }
        return;
    }
    int ring, point;
    if (pointAt(p, &ring, &point)) {  // on a point: it goes
        removePoint(ring, point);
        return;
    }
    QPointF at;
    int after;
    if (edgeAt(p, &ring, &after, &at)) {  // on an edge: a new point there
        mask::Shape s = mask::toPolygon(core_->masks().shapes[single()]);
        s.rings[ring].insert(after + 1, at);
        core_->newMaskStep();
        change(s);
    }
}

void MaskCanvas::wheelEvent(QWheelEvent* e) {
    // The point under the mouse stays where it is.
    const QPointF p = e->position();
    bool ok = false;
    const QPointF before = outputToWidget().inverted(&ok).map(p);
    zoom_ = std::clamp(zoom_ * std::pow(1.15, e->angleDelta().y() / 120.0), 0.3, 12.0);
    const QSizeF o = output() * scale();
    if (ok) centre_ = before - QPointF((p.x() - width() / 2.0) / o.width(), (p.y() - height() / 2.0) / o.height());
    update();
    e->accept();
}

bool MaskCanvas::key(QKeyEvent* e) {
    const int k = e->key();
    if (tool_ == Tool::Draw && !drawing_.isEmpty()) {
        if (k == Qt::Key_Escape) drawing_.clear();
        else if (k == Qt::Key_Return || k == Qt::Key_Enter) finishDrawing();
        else if (k == Qt::Key_Backspace) drawing_.removeLast();
        else return false;
        update();
        return true;
    }
    if (k == Qt::Key_Escape && tool_ != Tool::Select) {
        setTool(Tool::Select);
        return true;
    }
    if (selection_.isEmpty()) return false;
    if (k == Qt::Key_Delete || k == Qt::Key_Backspace) {
        int ring, point;
        if (tool_ == Tool::Points && pointAt(hover_, &ring, &point)) {
            removePoint(ring, point);
            return true;
        }
        if (removeRequested) removeRequested();
        return true;
    }
    const int step = e->modifiers() & Qt::ShiftModifier ? 10 : 1;
    QPointF by;
    switch (k) {
    case Qt::Key_Left: by = {-1, 0}; break;
    case Qt::Key_Right: by = {1, 0}; break;
    case Qt::Key_Up: by = {0, -1}; break;
    case Qt::Key_Down: by = {0, 1}; break;
    default: return false;
    }
    // A pixel of the output, as near as the geometry lets it be said.
    const QSizeF o = output();
    const QPointF move(by.x() * step / o.width(), by.y() * step / o.height());
    if (!e->isAutoRepeat()) core_->newMaskStep();
    pressShapes_.clear();
    changeSelected([move](mask::Shape& s, const mask::Shape&) { s.moveBy(move); });
    return true;
}

void MaskCanvas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(0x12, 0x12, 0x12));
    const QTransform toWidget = maskToWidget(), out = outputToWidget();

    // How far masks can reach, and the output screen with what it shows.
    const double r = mask::kReach;
    p.setPen(QPen(QColor(0x55, 0x55, 0x55), 1, Qt::DashLine));
    p.setBrush(QColor(0x1a, 0x1a, 0x1a));
    p.drawPolygon(toWidget.map(QPolygonF(QRectF(-r, -r, 1 + 2 * r, 1 + 2 * r))));
    const QRectF screen = out.mapRect(QRectF(0, 0, 1, 1));
    if (background_.isNull())
        p.fillRect(screen, Qt::black);
    else
        p.drawImage(screen, background_);
    p.setPen(QPen(QColor(0x80, 0x80, 0x80), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(screen);
    // Where the screen of the masks lands when they follow the geometry.
    if (!maskToOutput().isIdentity()) {
        p.setPen(QPen(Theme::amber, 1, Qt::DashLine));
        p.drawPolygon(toWidget.map(QPolygonF(QRectF(0, 0, 1, 1))));
    }

    const auto& shapes = core_->masks().shapes;
    for (int i = 0; i < shapes.size(); ++i) {
        const mask::Shape& s = shapes[i];
        const bool chosen = selection_.contains(i);
        QColor c = s.additive ? revealColor : coverColor;
        if (s.hidden) c = QColor(0x80, 0x80, 0x80);
        const QPainterPath path = s.path();
        p.setPen(QPen(c, chosen ? 2.2 : 1.2, s.hidden ? Qt::DotLine : Qt::SolidLine));
        QColor fill = c;
        fill.setAlpha(chosen ? 50 : 22);
        p.setBrush(s.hidden ? QBrush(Qt::NoBrush) : QBrush(fill));
        p.drawPath(toWidget.map(path));
    }

    if (!selection_.isEmpty() && selection_.last() < shapes.size()) {
        const QRectF b = selectionBounds();
        p.setFont(Theme::font(11));
        p.setPen(Theme::t1);
        const mask::Shape& first = shapes[selection_.first()];
        const bool oneGroup = !first.group.isEmpty() && together(selection_.first()) == selection_;
        const QString label = selection_.size() == 1 ? first.name
                              : oneGroup            ? first.group
                                                    : T("%1 masks").arg(selection_.size());
        p.drawText(toWidget.map(b.topLeft()) + QPointF(0, -5), label);
        if (tool_ == Tool::Select) {
            p.setPen(QPen(Theme::t1, 1, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawPolygon(toWidget.map(QPolygonF(b)));
            const QPointF points[8] = {b.topLeft(), {b.center().x(), b.top()}, b.topRight(), {b.right(), b.center().y()},
                                       b.bottomRight(), {b.center().x(), b.bottom()}, b.bottomLeft(), {b.left(), b.center().y()}};
            p.setPen(QPen(Qt::black, 1));
            p.setBrush(Qt::white);
            for (const QPointF& h : points) p.drawRect(QRectF(toWidget.map(h) - QPointF(4, 4), QSizeF(8, 8)));
            // The handle that turns the choice, with the angle while it turns.
            const QPointF top = toWidget.map(QPointF(b.center().x(), b.top())), turn = turnHandle();
            p.setPen(QPen(Theme::t1, 1));
            p.drawLine(top, turn);
            p.setBrush(drag_ == Drag::Turn ? Theme::amber : Qt::white);
            p.setPen(QPen(Qt::black, 1));
            p.drawEllipse(turn, 5.5, 5.5);
            if (drag_ == Drag::Turn) {
                p.setPen(Theme::amber);
                p.drawText(hover_ + QPointF(14, -8), QStringLiteral("%1°").arg(turned_, 0, 'f', std::abs(turned_ - std::round(turned_)) < 0.05 ? 0 : 1));
            }
        } else if (tool_ == Tool::Points) {
            int ring = -1, point = -1;
            pointAt(hover_, &ring, &point);
            const QList<QPolygonF> rings = points();
            p.setPen(QPen(Qt::black, 1));
            for (int rr = 0; rr < rings.size(); ++rr)
                for (int i = 0; i < rings[rr].size(); ++i) {
                    const bool under = rr == ring && i == point;
                    p.setBrush(under ? Theme::amber : Qt::white);
                    p.drawEllipse(toWidget.map(rings[rr][i]), under ? 5.5 : 3.5, under ? 5.5 : 3.5);
                }
        }
    }

    // The lines that pulled what is dragged.
    p.setPen(QPen(Theme::amber, 1, Qt::DashLine));
    for (double x : guideX_) p.drawLine(toWidget.map(QPointF(x, -r)), toWidget.map(QPointF(x, 1 + r)));
    for (double y : guideY_) p.drawLine(toWidget.map(QPointF(-r, y)), toWidget.map(QPointF(1 + r, y)));

    if (tool_ == Tool::Draw && !drawing_.isEmpty()) {
        QPolygonF line = toWidget.map(drawing_);
        line << hover_;
        p.setPen(QPen(Theme::amber, 1.5));
        p.setBrush(Qt::NoBrush);
        p.drawPolyline(line);
        p.setBrush(Theme::amber);
        for (int i = 0; i + 1 < line.size(); ++i) p.drawEllipse(line[i], 3.5, 3.5);
        if (drawing_.size() >= 3 && distance(line.first(), hover_) <= kGrab * 1.5) {
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(line.first(), 8, 8);
        }
    }

    p.setPen(Theme::t3);
    p.setFont(Theme::font(11));
    p.drawText(rect().adjusted(8, 0, -8, -6), Qt::AlignLeft | Qt::AlignBottom,
               QStringLiteral("%1%").arg(std::lround(scale() * 100)));
}

// ---- the tab ---------------------------------------------------------------------------------

MaskEditor* MaskEditor::active() { return shownEditor; }

bool MaskEditor::key(QKeyEvent* e) { return canvas_->key(e); }

void MaskEditor::showEvent(QShowEvent* e) {
    QWidget::showEvent(e);
    shownEditor = this;
    if (shown_) return;
    shown_ = true;
    if (++shownEditors == 1) {
        core_->setMaskEditing(true);
        core_->renderer()->setPreview(true, 1);
    }
}

void MaskEditor::hideEvent(QHideEvent* e) {
    QWidget::hideEvent(e);
    if (shownEditor == this) shownEditor = nullptr;
    canvas_->setTool(MaskCanvas::Tool::Select);
    if (!shown_) return;  // hidden before it was ever shown
    shown_ = false;
    if (--shownEditors == 0) {
        core_->setMaskEditing(false);
        core_->renderer()->setPreview(false, 1);
    }
}

MaskEditor::~MaskEditor() {
    if (shownEditor == this) shownEditor = nullptr;
    if (shown_ && --shownEditors == 0) {
        core_->setMaskEditing(false);
        core_->renderer()->setPreview(false, 1);
    }
}

namespace {

// The members of a group stay next to each other, where the highest of them was.
void keepTogether(QList<mask::Shape>& shapes, QList<int>& selection) {
    QHash<QString, int> top;
    for (int i = 0; i < shapes.size(); ++i)
        if (!shapes[i].group.isEmpty()) top[shapes[i].group] = i;
    QList<int> order;  // old indices, lowest first
    for (int i = 0; i < shapes.size(); ++i) {
        const QString& g = shapes[i].group;
        if (g.isEmpty()) order << i;
        else if (top.value(g) == i)
            for (int j = 0; j < shapes.size(); ++j)
                if (shapes[j].group == g) order << j;
    }
    QList<mask::Shape> sorted;
    QList<int> chosen;
    for (int k = 0; k < order.size(); ++k) {
        sorted << shapes[order[k]];
        if (selection.contains(order[k])) chosen << k;
    }
    shapes = sorted;
    selection = chosen;
}

// Moves the chosen shapes, or the groups they belong to, one place up or down the layers.
bool reorder(const QList<mask::Shape>& shapes, const QList<int>& selection, int by, QList<mask::Shape>* out,
             QList<int>* outSelection) {
    if (selection.isEmpty()) return false;
    // Inside one group, when only some of its shapes are chosen.
    const QString g = shapes[selection.first()].group;
    bool inside = !g.isEmpty();
    for (int i : selection) inside = inside && shapes[i].group == g;
    if (inside) {
        int members = 0;
        for (const mask::Shape& s : shapes) members += s.group == g;
        inside = members > selection.size();
    }
    // Units: a shape, or a whole group.
    QList<QList<int>> units;
    for (int i = 0; i < shapes.size(); ++i) {
        const bool join = !inside && !shapes[i].group.isEmpty() && i > 0 && shapes[i - 1].group == shapes[i].group;
        if (join) units.last() << i;
        else units << QList<int>{i};
    }
    QList<bool> chosen;
    for (const QList<int>& u : units) {
        bool any = false;
        for (int i : u) any = any || selection.contains(i);
        chosen << any;
    }
    const auto may = [&](int a, int b) { return !inside || (shapes[units[a].first()].group == g && shapes[units[b].first()].group == g); };
    bool moved = false;
    if (by > 0) {
        for (int k = int(units.size()) - 2; k >= 0; --k)
            if (chosen[k] && !chosen[k + 1] && may(k, k + 1)) {
                units.swapItemsAt(k, k + 1);
                chosen.swapItemsAt(k, k + 1);
                moved = true;
            }
    } else {
        for (int k = 1; k < units.size(); ++k)
            if (chosen[k] && !chosen[k - 1] && may(k, k - 1)) {
                units.swapItemsAt(k, k - 1);
                chosen.swapItemsAt(k, k - 1);
                moved = true;
            }
    }
    if (!moved) return false;
    out->clear();
    outSelection->clear();
    for (const QList<int>& u : units)
        for (int i : u) {
            if (selection.contains(i)) *outSelection << int(out->size());
            *out << shapes[i];
        }
    return true;
}

QString freeName(const QString& base, const QStringList& taken, bool numbered) {
    if (!numbered && !taken.contains(base)) return base;
    QString stem = base;
    static const QRegularExpression number(QStringLiteral("\\s+\\d+$"));
    if (numbered) stem.remove(number);
    for (int i = numbered ? 1 : 2;; ++i)
        if (const QString name = QStringLiteral("%1 %2").arg(stem).arg(i); !taken.contains(name)) return name;
}

constexpr int kIndex = Qt::UserRole, kGroup = Qt::UserRole + 1;

}  // namespace

MaskEditor::MaskEditor(AppCore* core, QWidget* presets, QWidget* parent) : QWidget(parent), core_(core) {
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(14, 10, 14, 10);
    column->setSpacing(8);
    column->addWidget(presets);

    // How the masks are shown, at the top: the first thing to find.
    auto* showing = new QGroupBox(T("Masks on the output"));
    auto* row = new QHBoxLayout(showing);
    row->setContentsMargins(10, 4, 10, 6);
    row->setSpacing(4);
    display_ = new QButtonGroup(this);
    for (const auto& [text, tip, which] : std::initializer_list<std::tuple<const char*, const char*, mask::Display>>{
             {"Off", "The whole picture, no masks", mask::Display::Off},
             {"On", "For the show: black where the masks cover", mask::Display::On},
             {"Outlines", "For setting up: the whole picture with the outlines of the shapes", mask::Display::Outlines},
             {"See-through", "For setting up: the covered parts are only darker", mask::Display::Translucent}}) {
        auto* b = flatButton(T(text), T(tip));
        b->setCheckable(true);
        b->setMinimumWidth(90);
        display_->addButton(b, int(which));
        row->addWidget(b);
    }
    connect(display_, &QButtonGroup::idClicked, this, [this](int id) { core_->setMaskDisplay(mask::Display(id)); });
    opacityRow_ = new QWidget;
    auto* opacity = new QHBoxLayout(opacityRow_);
    opacity->setContentsMargins(8, 0, 0, 0);
    opacity_ = new Fader;
    opacity_->setRange(0, 100);
    opacity_->setFixedWidth(110);
    opacity_->setToolTip(T("How dark the covered parts are"));
    opacityValue_ = new QLabel;
    opacityValue_->setObjectName("dim");
    opacityValue_->setFixedWidth(36);
    opacity->addWidget(opacity_);
    opacity->addWidget(opacityValue_);
    row->addWidget(opacityRow_);
    connect(opacity_, &QSlider::valueChanged, this, [this](int v) {
        if (!refreshing_) core_->setMaskOpacity(v);
    });
    outlineRow_ = new QWidget;
    auto* outline = new QHBoxLayout(outlineRow_);
    outline->setContentsMargins(8, 0, 0, 0);
    outline->setSpacing(3);
    for (const QColor& c : {QColor(0x00, 0xe0, 0xff), QColor(0xff, 0xe0, 0x00), QColor(0xff, 0x3d, 0xf0),
                            QColor(0x3d, 0xff, 0x6a), QColor(0xff, 0xff, 0xff), QColor(0xff, 0x1f, 0x1a)}) {
        auto* b = flatButton({}, T("Colour of the outlines"));
        b->setObjectName("swatch");
        b->setFixedSize(20, 20);
        b->setStyleSheet(QStringLiteral("QPushButton { background: %1; border: 2px solid #1a1a1a; border-radius: 3px; }"
                                        "QPushButton:checked { border-color: #d6d6d6; }").arg(c.name()));
        b->setCheckable(true);
        b->setProperty("colour", c);
        connect(b, &QPushButton::clicked, this, [this, c] { core_->setMaskOutline(c, core_->settings().maskOutlineWidth); });
        swatches_ << b;
        outline->addWidget(b);
    }
    outline->addSpacing(6);
    widths_ = new QButtonGroup(this);
    for (int w : {2, 5, 10}) {
        auto* b = flatButton(QStringLiteral("%1 px").arg(w), T("Width of the outlines"));
        b->setCheckable(true);
        widths_->addButton(b, w);
        outline->addWidget(b);
    }
    connect(widths_, &QButtonGroup::idClicked, this, [this](int w) { core_->setMaskOutline(core_->settings().maskOutlineColor, w); });
    row->addWidget(outlineRow_);
    row->addStretch();
    follow_ = new QCheckBox(T("Follow the geometry"));
    follow_->setFocusPolicy(Qt::NoFocus);
    follow_->setToolTip(T("The masks move with the corners, scale, shift, rotation and mirroring; off: they stay on the output pixels"));
    connect(follow_, &QCheckBox::clicked, this, [this](bool on) {
        mask::Set set = core_->masks();
        set.followGeometry = on;
        core_->newMaskStep();
        core_->setMasks(set);
    });
    row->addWidget(follow_);
    column->addWidget(showing);

    // Tools and new shapes.
    auto* tools = new QHBoxLayout;
    tools->setSpacing(4);
    tools_ = new QButtonGroup(this);
    const auto tool = [this, tools](const char* text, const char* tip, MaskCanvas::Tool which) {
        auto* b = flatButton(T(text), T(tip));
        b->setCheckable(true);
        tools_->addButton(b, int(which));
        tools->addWidget(b);
    };
    tool("Select", "Move a shape, or drag its handles to change its size (Shift keeps the proportions); the round handle turns it (Shift: steps of 15°)", MaskCanvas::Tool::Select);
    tool("Points", "Drag the points; double click an edge to add one, double click a point or press Delete to remove it", MaskCanvas::Tool::Points);
    tool("Draw", "Click point after point; click the first one, double click or press Enter to close the shape", MaskCanvas::Tool::Draw);
    tools->addSpacing(12);
    const auto insert = [this, tools](const char* text, const char* tip, std::function<void()> f) {
        auto* b = flatButton("+ " + T(text), T(tip));
        connect(b, &QPushButton::clicked, this, f);
        tools->addWidget(b);
    };
    insert("Rectangle", "A new rectangle in the middle of the screen", [this] { add({mask::rectangle(numbered(T("Rectangle")))}); });
    insert("Ellipse", "A new ellipse in the middle of the screen", [this] { add({mask::ellipse(numbered(T("Ellipse")))}); });
    insert("Image…", "A PNG or JPG: white shows the picture, black hides it, grey lets part of it through", [this] { addImage(); });
    insert("SVG…", "The shapes of an SVG drawing; curves become points", [this] { addSvg(); });
    tools->addSpacing(12);
    snap_ = flatButton(T("Snap"), T("Edges, middles and points pull what is dragged; hold Alt to place it freely"));
    snap_->setCheckable(true);
    snap_->setChecked(core_->settings().maskSnap);
    connect(snap_, &QPushButton::toggled, this, [this](bool on) {
        core_->settings().maskSnap = on;
        core_->saveLater();
        canvas_->setSnap(on);
    });
    tools->addWidget(snap_);
    tools->addStretch();
    canvas_ = new MaskCanvas(core_);
    for (const auto& [text, tip, f] : std::initializer_list<std::tuple<const char*, const char*, std::function<void()>>>{
             {"−", "Zoom out", [this] { canvas_->zoomBy(1 / 1.25); }},
             {"Fit", "The whole screen with room around it", [this] { canvas_->fit(); }},
             {"+", "Zoom in", [this] { canvas_->zoomBy(1.25); }}}) {
        auto* b = flatButton(T(text), T(tip));
        if (QString(text).size() == 1) b->setFixedWidth(28);
        connect(b, &QPushButton::clicked, this, f);
        tools->addWidget(b);
    }
    column->addLayout(tools);
    connect(tools_, &QButtonGroup::idClicked, this, [this](int id) { canvas_->setTool(MaskCanvas::Tool(id)); });

    // The drawing, and beside it the shapes.
    auto* middle = new QHBoxLayout;
    middle->setSpacing(10);
    canvas_->setToolTip(T("Wheel: zoom. Right or middle button, or empty space: move the view. Ctrl: one more shape, also from a group. Shift: a whole group more."));
    middle->addWidget(canvas_, 1);
    auto* side = new QVBoxLayout;
    side->setSpacing(6);
    auto* title = new QLabel(T("Shapes, the top one wins"));
    title->setObjectName("dim");
    side->addWidget(title);
    layers_ = new QTreeWidget;
    layers_->setHeaderHidden(true);
    layers_->setColumnCount(1);
    layers_->setFocusPolicy(Qt::NoFocus);
    layers_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    layers_->setExpandsOnDoubleClick(false);
    layers_->setIndentation(14);
    layers_->setFixedWidth(250);
    layers_->setToolTip(T("Tick: shown. Double click: rename. Ctrl or Shift: choose more shapes."));
    side->addWidget(layers_, 1);
    const auto buttons = [side](std::initializer_list<QPushButton*> list) {
        auto* line = new QHBoxLayout;
        line->setSpacing(4);
        for (QPushButton* b : list) line->addWidget(b);
        side->addLayout(line);
    };
    up_ = flatButton(QStringLiteral("▲"), T("Up: over the others"));
    down_ = flatButton(QStringLiteral("▼"), T("Down: under the others"));
    up_->setFixedWidth(30);
    down_->setFixedWidth(30);
    group_ = flatButton(T("Group"));
    ungroup_ = flatButton(T("Ungroup"));
    buttons({up_, down_, group_, ungroup_});
    copy_ = flatButton(T("Duplicate"));
    rename_ = flatButton(T("Rename"));
    remove_ = flatButton(T("Delete"), T("Delete the selected masks"));
    buttons({copy_, rename_, remove_});

    shapeBox_ = new QWidget;
    auto* props = new QGridLayout(shapeBox_);
    props->setContentsMargins(0, 4, 0, 0);
    props->setHorizontalSpacing(6);
    modes_ = new QButtonGroup(this);
    cover_ = flatButton(T("Covers"), T("Black where the shape is"));
    reveal_ = flatButton(T("Shows"), T("Brings the picture back where the shape is, also inside the shapes under it"));
    for (QPushButton* b : {cover_, reveal_}) b->setCheckable(true);
    modes_->addButton(cover_, 0);
    modes_->addButton(reveal_, 1);
    props->addWidget(cover_, 0, 0, 1, 2);
    props->addWidget(reveal_, 0, 2, 1, 2);
    props->addWidget(new QLabel(T("Soft edge")), 1, 0);
    feather_ = new Fader;
    feather_->setRange(0, 200);
    feather_->setToolTip(T("Width of the soft edge in pixels of the output"));
    props->addWidget(feather_, 1, 1, 1, 2);
    featherValue_ = new QLabel;
    featherValue_->setObjectName("dim");
    featherValue_->setFixedWidth(44);
    props->addWidget(featherValue_, 1, 3);
    imageRow_ = new QWidget;
    auto* image = new QHBoxLayout(imageRow_);
    image->setContentsMargins(0, 0, 0, 0);
    channel_ = new QComboBox;
    channel_->setFocusPolicy(Qt::NoFocus);
    channel_->addItems({T("Transparency"), T("Red"), T("Green"), T("Blue")});
    channel_->setToolTip(T("Which part of the image says how much of the picture is seen"));
    invert_ = new QCheckBox(T("Invert"));
    invert_->setFocusPolicy(Qt::NoFocus);
    image->addWidget(channel_, 1);
    image->addWidget(invert_);
    props->addWidget(imageRow_, 2, 0, 1, 4);
    side->addWidget(shapeBox_);
    middle->addLayout(side);
    column->addLayout(middle, 1);

    // The list and the buttons under it.
    connect(layers_, &QTreeWidget::itemSelectionChanged, this, [this] {
        if (refreshing_) return;
        fromList_ = true;  // the list shows it already
        canvas_->setSelection(fromList());
        fromList_ = false;
    });
    // The list is built again after these, so the change waits until the list is done with the item.
    connect(layers_, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item) {
        if (refreshing_) return;
        const bool hidden = item->checkState(0) == Qt::Unchecked;
        const int index = item->data(0, kIndex).toInt();
        const QString g = item->data(0, kGroup).toString();
        QTimer::singleShot(0, this, [this, hidden, index, g] {
            mask::Set set = core_->masks();
            for (int i = 0; i < set.shapes.size(); ++i)
                if (index >= 0 ? i == index : set.shapes[i].group == g) set.shapes[i].hidden = hidden;
            core_->newMaskStep();
            core_->setMasks(set);
        });
    });
    connect(layers_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item) {
        const int index = item->data(0, kIndex).toInt();
        const QString g = item->data(0, kGroup).toString();
        QTimer::singleShot(0, this, [this, index, g] {
            if (index >= 0) renameShape(index);
            else renameGroup(g);
        });
    });
    connect(layers_, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem* item) { closed_ << item->data(0, kGroup).toString(); });
    connect(layers_, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem* item) { closed_.remove(item->data(0, kGroup).toString()); });
    connect(up_, &QPushButton::clicked, this, [this] { moveSelected(1); });
    connect(down_, &QPushButton::clicked, this, [this] { moveSelected(-1); });
    connect(copy_, &QPushButton::clicked, this, &MaskEditor::duplicate);
    connect(group_, &QPushButton::clicked, this, &MaskEditor::group);
    connect(ungroup_, &QPushButton::clicked, this, &MaskEditor::ungroup);
    connect(rename_, &QPushButton::clicked, this, qOverload<>(&MaskEditor::rename));
    connect(remove_, &QPushButton::clicked, this, &MaskEditor::remove);
    const auto keys = [this] {
        copy_->setToolTip(Shortcuts::withKey(T("Duplicate the selected mask"), Action::DuplicateMask));
        group_->setToolTip(Shortcuts::withKey(T("Group the selected masks"), Action::GroupMasks));
        ungroup_->setToolTip(Shortcuts::withKey(T("Ungroup the selected masks"), Action::UngroupMasks));
        rename_->setToolTip(Shortcuts::withKey(T("Rename the selected mask"), Action::RenameMask));
    };
    connect(core_, &AppCore::shortcutsChanged, this, keys);
    keys();
    connect(modes_, &QButtonGroup::idClicked, this, [this](int id) { edit([id](mask::Shape& s) { s.additive = id == 1; }); });
    connect(feather_, &QSlider::valueChanged, this, [this](int v) {
        if (!refreshing_) edit([v](mask::Shape& s) { s.feather = v; }, false);
    });
    connect(channel_, &QComboBox::activated, this, [this](int c) {
        edit([c](mask::Shape& s) {
            if (s.kind == mask::Shape::Kind::Image) s.channel = c;
        });
    });
    connect(invert_, &QCheckBox::clicked, this, [this](bool on) {
        edit([on](mask::Shape& s) {
            if (s.kind == mask::Shape::Kind::Image) s.invert = on;
        });
    });

    canvas_->selectionChanged = [this] { refresh(); };
    canvas_->toolChanged = [this] { refresh(); };
    canvas_->removeRequested = [this] { remove(); };
    canvas_->menuRequested = [this](QPoint at) { showMenu(at); };
    canvas_->setSnap(core_->settings().maskSnap);
    layers_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(layers_, &QWidget::customContextMenuRequested, this, [this](QPoint at) {
        if (QTreeWidgetItem* item = layers_->itemAt(at); item && !item->isSelected()) layers_->setCurrentItem(item);
        showMenu(layers_->viewport()->mapToGlobal(at));
    });
    canvas_->drawn = [this](mask::Shape s) {
        s.name = numbered(T("Polygon"));
        add({s});
        canvas_->setTool(MaskCanvas::Tool::Select);
    };
    connect(core_, &AppCore::masksChanged, this, [this] { refresh(); });
    connect(core_->renderer(), &RenderThread::preview, this, [this](const QImage& image) {
        if (isVisible()) canvas_->setBackground(image);
    });
    refresh();
}

void MaskEditor::rotateSelected(double degrees) {
    const QList<int> sel = canvas_->selection();
    if (sel.isEmpty() || degrees == 0) return;
    mask::Set set = core_->masks();
    QRectF all;
    for (int i : sel) all = all.isNull() ? set.shapes[i].bounds() : all.united(set.shapes[i].bounds());
    for (int i : sel) set.shapes[i].rotate(degrees, all.center(), canvas_->aspect());
    commit(set, sel);
}

void MaskEditor::showMenu(QPoint global) {
    const QList<int> sel = canvas_->selection();
    const auto& shapes = core_->masks().shapes;
    QMenu menu(this);
    constexpr int none = -1;  // no key of its own
    const auto item = [&menu](const QString& text, int key, bool on, std::function<void()> f) {
        QAction* a = menu.addAction(key == none ? text : text + '\t' + Shortcuts::label(Action(key)));
        a->setEnabled(on);
        QObject::connect(a, &QAction::triggered, &menu, f);
        return a;
    };
    if (sel.isEmpty()) {  // nothing chosen: new shapes
        item("+ " + T("Rectangle"), none, true, [this] { add({mask::rectangle(numbered(T("Rectangle")))}); });
        item("+ " + T("Ellipse"), none, true, [this] { add({mask::ellipse(numbered(T("Ellipse")))}); });
        item("+ " + T("Image…"), none, true, [this] { addImage(); });
        item("+ " + T("SVG…"), none, true, [this] { addSvg(); });
        menu.exec(global);
        return;
    }
    bool grouped = false, anyShown = false, allAdditive = true;
    for (int i : sel) {
        grouped = grouped || !shapes[i].group.isEmpty();
        anyShown = anyShown || !shapes[i].hidden;
        allAdditive = allAdditive && shapes[i].additive;
    }
    item(T("Duplicate"), int(Action::DuplicateMask), true, [this] { duplicate(); });
    item(T("Rename"), int(Action::RenameMask), true, [this] { rename(); });
    item(T("Group"), int(Action::GroupMasks), sel.size() > 1, [this] { group(); });
    item(T("Ungroup"), int(Action::UngroupMasks), grouped, [this] { ungroup(); });
    menu.addSeparator();
    item(T("Rotate 90° left"), none, true, [this] { rotateSelected(-90); });
    item(T("Rotate 90° right"), none, true, [this] { rotateSelected(90); });
    item(T("Rotate…"), none, true, [this] {
        QInputDialog ask(window());
        ask.setWindowFlag(Qt::WindowStaysOnTopHint);
        ask.setWindowTitle(T("Masks"));
        ask.setLabelText(T("Angle in degrees, clockwise:"));
        ask.setInputMode(QInputDialog::DoubleInput);
        ask.setDoubleRange(-360, 360);
        ask.setDoubleDecimals(1);
        ask.setOkButtonText(T("Rotate"));
        ask.setCancelButtonText(T("Cancel"));
        if (ask.exec() == QDialog::Accepted) rotateSelected(ask.doubleValue());
    });
    menu.addSeparator();
    QAction* cover = item(T("Covers"), none, true, [this] { edit([](mask::Shape& s) { s.additive = false; }); });
    cover->setCheckable(true);
    cover->setChecked(!allAdditive);
    QAction* reveal = item(T("Shows"), none, true, [this] { edit([](mask::Shape& s) { s.additive = true; }); });
    reveal->setCheckable(true);
    reveal->setChecked(allAdditive);
    item(anyShown ? T("Hide") : T("Show"), none, true, [this, anyShown] { edit([anyShown](mask::Shape& s) { s.hidden = anyShown; }); });
    QList<mask::Shape> moved;
    QList<int> movedSelection;
    item(T("Up: over the others"), none, reorder(shapes, sel, 1, &moved, &movedSelection), [this] { moveSelected(1); });
    item(T("Down: under the others"), none, reorder(shapes, sel, -1, &moved, &movedSelection), [this] { moveSelected(-1); });
    const int one = canvas_->single();
    item(T("Edit the points"), none, one >= 0 && shapes[one].kind != mask::Shape::Kind::Image,
         [this] { canvas_->setTool(MaskCanvas::Tool::Points); });
    menu.addSeparator();
    item(T("Delete"), none, true, [this] { remove(); });
    menu.exec(global);
}

void MaskEditor::commit(mask::Set set, const QList<int>& selection) {
    QList<int> chosen = selection;
    keepTogether(set.shapes, chosen);
    core_->newMaskStep();
    core_->setMasks(set);
    canvas_->setSelection(chosen);
    refresh();
}

QList<int> MaskEditor::fromList() const {
    QList<int> chosen;
    const auto& shapes = core_->masks().shapes;
    for (QTreeWidgetItem* item : layers_->selectedItems()) {
        const int index = item->data(0, kIndex).toInt();
        if (index >= 0) {
            chosen << index;
            continue;
        }
        const QString g = item->data(0, kGroup).toString();
        for (int i = 0; i < shapes.size(); ++i)
            if (shapes[i].group == g) chosen << i;
    }
    return chosen;
}

void MaskEditor::duplicate() {
    const QList<int> sel = canvas_->selection();
    if (sel.isEmpty()) return;
    mask::Set set = core_->masks();
    // A group copied whole becomes a new group; a part of a group stays in it.
    QHash<QString, QString> groups;
    for (int i : sel) {
        const QString& g = set.shapes[i].group;
        if (g.isEmpty() || groups.contains(g)) continue;
        int members = 0, picked = 0;
        for (int j = 0; j < set.shapes.size(); ++j) {
            members += set.shapes[j].group == g;
            picked += set.shapes[j].group == g && sel.contains(j);
        }
        QStringList taken;
        for (const mask::Shape& s : set.shapes) taken << s.group;
        taken << groups.values();
        groups[g] = members == picked ? freeName(g, taken, true) : g;
    }
    const QSizeF o(core_->outputPixels());
    QList<mask::Shape> copies;
    QStringList taken;
    for (const mask::Shape& s : set.shapes) taken << s.name;
    for (int i : sel) {
        mask::Shape s = set.shapes[i];
        s.name = freeName(s.name, taken, true);
        taken << s.name;
        if (!s.group.isEmpty()) s.group = groups.value(s.group);
        s.moveBy(QPointF(20 / o.width(), 20 / o.height()));
        copies << s;
    }
    // Just above the highest of the originals, past the end of its group.
    int at = sel.last() + 1;
    const QString g = set.shapes[sel.last()].group;
    if (!g.isEmpty() && copies.first().group != g)
        while (at < set.shapes.size() && set.shapes[at].group == g) ++at;
    QList<int> chosen;
    for (int k = 0; k < copies.size(); ++k) {
        set.shapes.insert(at + k, copies[k]);
        chosen << at + k;
    }
    commit(set, chosen);
}

void MaskEditor::group() {
    const QList<int> sel = canvas_->selection();
    if (sel.size() < 2) return;
    mask::Set set = core_->masks();
    QString base = T("group");  // the noun, not the button
    if (!base.isEmpty()) base[0] = base[0].toUpper();
    const QString name = uniqueGroup(base, true);
    for (int i : sel) set.shapes[i].group = name;
    closed_.remove(name);
    commit(set, sel);
}

void MaskEditor::ungroup() {
    const QList<int> sel = canvas_->selection();
    mask::Set set = core_->masks();
    bool any = false;
    for (int i : sel) {
        any = any || !set.shapes[i].group.isEmpty();
        set.shapes[i].group.clear();
    }
    if (any) commit(set, sel);
}

void MaskEditor::rename() {
    if (QTreeWidgetItem* item = layers_->currentItem(); item && item->isSelected()) {
        const int index = item->data(0, kIndex).toInt();
        if (index >= 0) renameShape(index);
        else renameGroup(item->data(0, kGroup).toString());
        return;
    }
    const QList<int> sel = canvas_->selection();
    if (sel.size() == 1) renameShape(sel.first());
    else if (!sel.isEmpty() && !core_->masks().shapes[sel.first()].group.isEmpty()) renameGroup(core_->masks().shapes[sel.first()].group);
}

void MaskEditor::remove() {
    const QList<int> sel = canvas_->selection();
    if (sel.isEmpty()) return;
    if (sel.size() > 1) {
        QMessageBox box(QMessageBox::Question, T("Masks"), T("Delete %1 masks? Undo brings them back.").arg(sel.size()),
                        QMessageBox::Yes | QMessageBox::Cancel, window());
        box.setWindowFlag(Qt::WindowStaysOnTopHint);
        box.button(QMessageBox::Yes)->setText(T("Delete"));
        box.button(QMessageBox::Cancel)->setText(T("Cancel"));
        box.setDefaultButton(QMessageBox::Cancel);
        if (box.exec() != QMessageBox::Yes) return;
    }
    mask::Set set = core_->masks();
    for (int k = int(sel.size()) - 1; k >= 0; --k) set.shapes.removeAt(sel[k]);
    commit(set, {});
}

QString MaskEditor::numbered(const QString& base) const {
    QStringList taken;
    for (const mask::Shape& s : core_->masks().shapes) taken << s.name;
    return freeName(base, taken, true);
}

QString MaskEditor::unique(const QString& base) const {
    QStringList taken;
    for (const mask::Shape& s : core_->masks().shapes) taken << s.name;
    return freeName(base, taken, false);
}

QString MaskEditor::uniqueGroup(const QString& base, bool numbered) const {
    QStringList taken;
    for (const mask::Shape& s : core_->masks().shapes) taken << s.group;
    return freeName(base, taken, numbered);
}

void MaskEditor::add(const QList<mask::Shape>& shapes) {
    mask::Set set = core_->masks();
    QList<int> chosen;
    for (const mask::Shape& s : shapes) {
        chosen << int(set.shapes.size());
        set.shapes << s;
    }
    commit(set, chosen);
}

void MaskEditor::edit(const std::function<void(mask::Shape&)>& f, bool newStep) {
    const QList<int> sel = canvas_->selection();
    if (sel.isEmpty()) return;
    mask::Set set = core_->masks();
    for (int i : sel) f(set.shapes[i]);
    if (newStep) core_->newMaskStep();
    core_->setMasks(set);
}

void MaskEditor::moveSelected(int by) {
    mask::Set set = core_->masks();
    QList<mask::Shape> shapes;
    QList<int> chosen;
    if (!reorder(set.shapes, canvas_->selection(), by, &shapes, &chosen)) return;
    set.shapes = shapes;
    commit(set, chosen);
}

namespace {
QString askName(QWidget* parent, const QString& now) {
    QInputDialog dialog(parent);
    dialog.setWindowFlag(Qt::WindowStaysOnTopHint);
    dialog.setWindowTitle(T("Masks"));
    dialog.setLabelText(T("Name:"));
    dialog.setOkButtonText(T("Save"));
    dialog.setCancelButtonText(T("Cancel"));
    dialog.setTextValue(now);
    if (dialog.exec() != QDialog::Accepted) return {};
    return dialog.textValue().simplified().left(80);
}
}  // namespace

void MaskEditor::renameShape(int index) {
    if (index < 0 || index >= core_->masks().shapes.size()) return;
    const QString name = askName(window(), core_->masks().shapes[index].name);
    if (name.isEmpty() || name == core_->masks().shapes[index].name) return;
    mask::Set set = core_->masks();
    set.shapes[index].name = name;
    commit(set, canvas_->selection());
}

void MaskEditor::renameGroup(const QString& group) {
    if (group.isEmpty()) return;
    QString name = askName(window(), group);
    if (name.isEmpty() || name == group) return;
    name = uniqueGroup(name, false);  // two groups with one name would become one
    mask::Set set = core_->masks();
    for (mask::Shape& s : set.shapes)
        if (s.group == group) s.group = name;
    if (closed_.remove(group)) closed_ << name;
    commit(set, canvas_->selection());
}

namespace {
const QStringList imageExtensions{"png", "jpg", "jpeg", "bmp", "tif", "tiff", "webp"};

// One kind of file, and all files as a way out.
QString withAll(const QString& filter) { return filter + ";;" + T("All files") + " (*)"; }
}  // namespace

void MaskEditor::addImage() {
    const QString file = QFileDialog::getOpenFileName(window(), {}, core_->fileFolder(), withAll(Dialogs::filter("Images", imageExtensions)));
    if (file.isEmpty()) return;
    const QImage image(file);
    if (image.isNull()) {
        QMessageBox box(QMessageBox::Warning, T("Masks"), T("This file cannot be read as an image."), QMessageBox::Ok, window());
        box.setWindowFlag(Qt::WindowStaysOnTopHint);
        box.exec();
        return;
    }
    // Which part of the image is the mask.
    const bool alpha = mask::hasAlpha(file);
    QStringList items{T("Transparency"), T("Red"), T("Green"), T("Blue")};
    QInputDialog ask(window());
    ask.setWindowFlag(Qt::WindowStaysOnTopHint);
    ask.setWindowTitle(T("Masks"));
    ask.setLabelText(T("Which part of the image says how much of the picture is seen?"));
    ask.setComboBoxItems(items);
    ask.setTextValue(items[alpha ? 0 : 1]);
    ask.setOkButtonText(T("Add"));
    ask.setCancelButtonText(T("Cancel"));
    if (ask.exec() != QDialog::Accepted) return;
    mask::Shape s;
    s.kind = mask::Shape::Kind::Image;
    s.name = unique(QFileInfo(file).completeBaseName());
    s.file = file;
    s.channel = std::max(0, int(items.indexOf(ask.textValue())));
    // As large as the screen allows, in its own proportions.
    const QSizeF o(core_->outputPixels());
    const double own = double(image.width()) / image.height(), screen = o.width() / o.height();
    const QSizeF size = own > screen ? QSizeF(1, screen / own) : QSizeF(own / screen, 1);
    s.box = QRectF(QPointF((1 - size.width()) / 2, (1 - size.height()) / 2), size);
    add({s});
}

void MaskEditor::addSvg() {
    const QString file = QFileDialog::getOpenFileName(window(), {}, core_->fileFolder(), withAll(Dialogs::filter("SVG drawings", {"svg"})));
    if (!file.isEmpty()) importSvg(file);
}

void MaskEditor::importSvg(const QString& file) {
    QString error;
    QList<mask::Shape> shapes = mask::readSvg(file, QSizeF(core_->outputPixels()), &error);
    if (shapes.isEmpty()) {
        QMessageBox box(QMessageBox::Warning, T("Masks"), T("No shapes could be read from this file.") + "\n" + error,
                        QMessageBox::Ok, window());
        box.setWindowFlag(Qt::WindowStaysOnTopHint);
        box.exec();
        return;
    }
    // Several shapes come as one group: "group-logo" with "logo-1", "logo-2"…
    const QString base = QFileInfo(file).completeBaseName();
    QStringList taken;
    for (const mask::Shape& s : core_->masks().shapes) taken << s.name;
    if (shapes.size() == 1) {
        shapes.first().name = freeName(base, taken, false);
    } else {
        const QString g = uniqueGroup(T("group") + "-" + base, false);
        for (int k = 0; k < shapes.size(); ++k) {
            shapes[k].name = freeName(QStringLiteral("%1-%2").arg(base).arg(k + 1), taken, false);
            taken << shapes[k].name;
            shapes[k].group = g;
        }
    }
    add(shapes);
}

void MaskEditor::refresh() {
    refreshing_ = true;
    const mask::Set& set = core_->masks();
    const int n = int(set.shapes.size());
    const QList<int>& sel = canvas_->selection();

    // The list, top layer first, a group as one entry with its shapes inside. It is built again only
    // when its entries change: building it while it is clicked would lose where a Shift click starts.
    QString signature;
    for (const mask::Shape& s : set.shapes)
        signature += s.group + '\x1f' + s.name + '\x1f' + QChar(s.additive ? '+' : '-') + QChar(s.hidden ? 'h' : 's') + '\x1e';
    if (signature != signature_) {
        signature_ = signature;
        const int scrolled = layers_->verticalScrollBar()->value();
        layers_->clear();
        QTreeWidgetItem* parent = nullptr;
        for (int i = n - 1; i >= 0; --i) {
            const mask::Shape& s = set.shapes[i];
            if (s.group.isEmpty()) {
                parent = nullptr;
            } else if (!parent || parent->data(0, kGroup).toString() != s.group) {
                parent = new QTreeWidgetItem(layers_);
                parent->setData(0, kIndex, -1);
                parent->setData(0, kGroup, s.group);
                parent->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
                parent->setText(0, s.group);
                parent->setForeground(0, Theme::t1);
                parent->setToolTip(0, T("A group: chosen and moved together. Double click: rename."));
                QFont bold = parent->font(0);
                bold.setBold(true);
                parent->setFont(0, bold);
                int shown = 0, all = 0;
                for (const mask::Shape& m : set.shapes)
                    if (m.group == s.group) {
                        ++all;
                        shown += !m.hidden;
                    }
                parent->setCheckState(0, shown == all ? Qt::Checked : shown == 0 ? Qt::Unchecked : Qt::PartiallyChecked);
            }
            auto* item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(layers_);
            item->setData(0, kIndex, i);
            item->setData(0, kGroup, s.group);
            item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            item->setText(0, (s.additive ? QStringLiteral("+  ") : QStringLiteral("−  ")) + s.name);
            item->setForeground(0, s.hidden ? Theme::t3 : s.additive ? revealColor : coverColor);
            item->setCheckState(0, s.hidden ? Qt::Unchecked : Qt::Checked);
            item->setToolTip(0, s.additive ? T("Shows the picture") : T("Covers the picture"));
        }
        for (int k = 0; k < layers_->topLevelItemCount(); ++k) {
            QTreeWidgetItem* top = layers_->topLevelItem(k);
            if (top->childCount() > 0) top->setExpanded(!closed_.contains(top->data(0, kGroup).toString()));
        }
        layers_->verticalScrollBar()->setValue(scrolled);
    }
    if (!fromList_) {  // what was chosen on the drawing
        QTreeWidgetItem* current = nullptr;
        for (QTreeWidgetItemIterator it(layers_); *it; ++it) {
            QTreeWidgetItem* item = *it;
            const int index = item->data(0, kIndex).toInt();
            bool on = index >= 0 && sel.contains(index);
            if (index < 0) {
                on = true;
                for (int j = 0; j < n; ++j)
                    if (set.shapes[j].group == item->data(0, kGroup).toString()) on = on && sel.contains(j);
            }
            item->setSelected(on);
            if (on && !current) current = item;
        }
        if (current) layers_->setCurrentItem(current, 0, QItemSelectionModel::NoUpdate);
        if (current) layers_->scrollToItem(current);
    }

    // The buttons and what the chosen shapes are like; the lowest chosen one speaks for all.
    const bool any = !sel.isEmpty() && sel.last() < n;
    QList<mask::Shape> moved;
    QList<int> movedSelection;
    up_->setEnabled(any && reorder(set.shapes, sel, 1, &moved, &movedSelection));
    down_->setEnabled(any && reorder(set.shapes, sel, -1, &moved, &movedSelection));
    bool grouped = false;
    for (int i : sel) grouped = grouped || (i < n && !set.shapes[i].group.isEmpty());
    group_->setEnabled(any && sel.size() > 1);
    ungroup_->setEnabled(grouped);
    for (QWidget* w : {static_cast<QWidget*>(copy_), static_cast<QWidget*>(remove_), static_cast<QWidget*>(rename_), shapeBox_})
        w->setEnabled(any);
    if (any) {
        const mask::Shape& s = set.shapes[sel.first()];
        (s.additive ? reveal_ : cover_)->setChecked(true);
        feather_->setValue(int(std::lround(s.feather)));
        featherValue_->setText(QStringLiteral("%1 px").arg(std::lround(s.feather)));
        bool images = true;
        const mask::Shape* firstImage = nullptr;
        for (int i : sel) {
            images = images && set.shapes[i].kind == mask::Shape::Kind::Image;
            if (!firstImage && set.shapes[i].kind == mask::Shape::Kind::Image) firstImage = &set.shapes[i];
        }
        imageRow_->setVisible(images);
        if (firstImage) {
            channel_->setCurrentIndex(firstImage->channel);
            invert_->setChecked(firstImage->invert);
        }
    } else {
        imageRow_->hide();
        featherValue_->clear();
    }
    tools_->button(int(canvas_->tool()))->setChecked(true);
    const int one = canvas_->single();
    tools_->button(int(MaskCanvas::Tool::Points))->setEnabled(one >= 0 && one < n && set.shapes[one].kind != mask::Shape::Kind::Image);
    const Settings& st = core_->settings();
    display_->button(int(st.maskDisplay))->setChecked(true);
    opacityRow_->setVisible(st.maskDisplay == mask::Display::Translucent);
    outlineRow_->setVisible(st.maskDisplay == mask::Display::Outlines);
    opacity_->setValue(st.maskOpacity);
    opacityValue_->setText(QStringLiteral("%1%").arg(st.maskOpacity));
    for (QPushButton* b : swatches_) b->setChecked(b->property("colour").value<QColor>() == st.maskOutlineColor);
    if (QAbstractButton* b = widths_->button(st.maskOutlineWidth)) b->setChecked(true);
    follow_->setChecked(set.followGeometry);
    refreshing_ = false;
}
