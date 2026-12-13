#pragma once
#include <QCloseEvent>
#include <QImage>
#include <QLabel>
#include <QWidget>

#include "core/AppCore.h"
#include "core/Thumbnailer.h"

class QScreen;

// A small live copy of the output. Corners can be dragged on it.
class PreviewView : public QWidget {
public:
    explicit PreviewView(AppCore* core, QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent*) override { core_->pointerReleased(); }

private:
    QRectF picture() const;
    QPointF fraction(QPointF pos) const;

    AppCore* core_;
    QImage image_;
};

// The permanent control panel on the primary screen while the video is on another one.
class PanelWindow : public QWidget {
public:
    PanelWindow(AppCore* core, Thumbnailer* thumbs, QWidget* parent = nullptr);
    void setOutput(QScreen* screen);
    void showAdjust(bool geometry);
    bool geometryShown() const;  // the geometry tab is open

protected:
    void closeEvent(QCloseEvent* e) override;
    void showEvent(QShowEvent* e) override;

private:
    QLabel* cell(class QHBoxLayout* row, const char* caption, const char* style);
    void refresh();

    AppCore* core_;
    class AdjustPanel* adjust_;
    class QSplitter* split_;
    QLabel *position_, *remaining_, *name_, *screen_;
};
