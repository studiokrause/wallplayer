#pragma once
#include <QImage>
#include <QSet>
#include <QWidget>
#include <functional>

#include "core/AppCore.h"

class Fader;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QKeyEvent;
class QLabel;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

// The drawing of the masks: the output as the projector shows it, with room around it, because
// masks may reach beyond the screen.
class MaskCanvas : public QWidget {
public:
    enum class Tool { Select, Points, Draw };
    explicit MaskCanvas(AppCore* core, QWidget* parent = nullptr);

    void setTool(Tool tool);
    Tool tool() const { return tool_; }
    const QList<int>& selection() const { return selection_; }  // indices, lowest first
    int single() const { return selection_.size() == 1 ? selection_.first() : -1; }
    void setSelection(QList<int> indices);
    void select(int index) { setSelection(index < 0 ? QList<int>{} : QList<int>{index}); }
    std::function<void()> selectionChanged, toolChanged, removeRequested;
    std::function<void(const mask::Shape&)> drawn;  // a polygon was finished
    std::function<void(QPoint global)> menuRequested;  // a right click that did not move the view
    void setSnap(bool on) { snap_ = on; }  // edges, middles and points pull what is dragged; Alt: not now
    double aspect() const;  // of the output screen
    void zoomBy(double factor);  // about the middle
    void fit();                  // the screen with a margin
    void setBackground(const QImage& image);
    bool key(QKeyEvent* e);  // false: not a key of the drawing
    QSize sizeHint() const override { return {560, 340}; }
    QSize minimumSizeHint() const override { return {300, 180}; }

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

private:
    QSizeF output() const;             // pixels of the output screen
    double scale() const;              // widget pixels per output pixel
    QTransform maskToOutput() const;   // fractions
    QTransform outputToWidget() const;
    QTransform maskToWidget() const { return maskToOutput() * outputToWidget(); }
    QPointF toMask(QPointF widget) const;
    int shapeAt(QPointF widget) const;
    QList<int> together(int index) const;  // the shape and the others of its group
    QRectF selectionBounds() const;
    int handleAt(QPointF widget) const;  // of the selection's box: 0..7, clockwise from top left
    QPointF turnHandle() const;          // above the box, in the widget
    bool snapping(const QMouseEvent* e) const;
    void targets(QList<double>* xs, QList<double>* ys, bool points) const;  // what may pull, mask fractions
    // Whether one of "mine" lies near a target: then how far it moves onto it, and which line pulled.
    bool pull(const QList<double>& mine, const QList<double>& targets, double tolerance, double* shift, double* line) const;
    bool pointAt(QPointF widget, int* ring, int* point) const;
    bool edgeAt(QPointF widget, int* ring, int* after, QPointF* at) const;
    QList<QPolygonF> points() const;  // of the one selected shape, as they can be edited
    void change(const mask::Shape& shape);  // the one selected shape becomes this
    void changeSelected(const std::function<void(mask::Shape&, const mask::Shape& before)>& f);
    void removePoint(int ring, int point);
    void finishDrawing();

    AppCore* core_;
    QImage background_;
    Tool tool_ = Tool::Select;
    QList<int> selection_;
    double zoom_ = 1;                // 1 = the screen fits with a margin
    QPointF centre_{0.5, 0.5};       // the output point in the middle, fractions
    enum class Drag { None, Move, Handle, Point, Pan, Turn } drag_ = Drag::None;
    bool snap_ = true, rightClick_ = false;
    QList<double> guideX_, guideY_;  // the lines that pulled, while dragging
    double pressAngle_ = 0, turned_ = 0;
    QPointF pivot_;
    int handle_ = -1, ring_ = -1, point_ = -1;
    QPointF pressMask_, pressWidget_, pressCentre_;
    mask::Shape pressShape_;
    QList<mask::Shape> pressShapes_;  // the selection when the mouse went down
    QRectF pressBounds_;
    QPolygonF drawing_;  // the polygon being drawn, mask fractions
    QPointF hover_;
};

// The masks tab: how the masks are shown, tools, the drawing and the list of shapes and groups.
class MaskEditor : public QWidget {
public:
    MaskEditor(AppCore* core, QWidget* presets, QWidget* parent = nullptr);
    ~MaskEditor() override;
    static MaskEditor* active();  // on the screen: its keys go first
    bool key(QKeyEvent* e);
    void duplicate();  // the selected shapes, a little aside
    void group();
    void ungroup();
    void rename();  // the highlighted shape or group
    void importSvg(const QString& file);
    void showMenu(QPoint global);  // what can be done with the chosen shapes
    void rotateSelected(double degrees);  // clockwise, about the middle of the choice

protected:
    void showEvent(QShowEvent* e) override;
    void hideEvent(QHideEvent* e) override;

private:
    void refresh();
    void commit(mask::Set set, const QList<int>& selection);  // one step for Undo
    void add(const QList<mask::Shape>& shapes);               // on top, and chosen
    void addImage();
    void addSvg();
    void remove();
    void edit(const std::function<void(mask::Shape&)>& f, bool newStep = true);
    void moveSelected(int by);  // up the list is up the layers
    QString numbered(const QString& base) const;  // "Rectangle 3"
    QString unique(const QString& base) const;    // the base itself while it is free
    QString uniqueGroup(const QString& base, bool numbered) const;  // numbered: "Group 2" even when "Group" is free
    void renameShape(int index);
    void renameGroup(const QString& name);
    QList<int> fromList() const;  // what is chosen in the list

    AppCore* core_;
    MaskCanvas* canvas_;
    QTreeWidget* layers_;
    QButtonGroup *tools_, *modes_, *display_, *widths_;
    QPushButton *snap_, *up_, *down_, *copy_, *remove_, *group_, *ungroup_, *rename_, *cover_, *reveal_;
    QWidget *shapeBox_, *imageRow_, *opacityRow_, *outlineRow_;
    Fader *feather_, *opacity_;
    QLabel *featherValue_, *opacityValue_;
    QComboBox* channel_;
    QCheckBox *invert_, *follow_;
    QList<QPushButton*> swatches_;
    QSet<QString> closed_;  // groups folded in the list
    QString signature_;  // of the list as it is built
    bool refreshing_ = false, shown_ = false, fromList_ = false;
};
