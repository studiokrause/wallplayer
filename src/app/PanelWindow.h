#pragma once
#include <QCloseEvent>
#include <QImage>
#include <QLabel>
#include <QPointer>
#include <QScreen>
#include <QWidget>
#include <functional>

#include "core/AppCore.h"
#include "core/Thumbnailer.h"

// A small live copy of the output. Corners can be dragged on it.
class PreviewView : public QWidget {
public:
    explicit PreviewView(AppCore* core, QWidget* parent = nullptr);
    void setAtRight(bool on) { atRight_ = on; }  // leaves the room in one piece, for the floating window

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
    bool atRight_ = false;
};

// The permanent control panel on the primary screen while the video is on another one.
class PanelWindow : public QWidget {
public:
    PanelWindow(AppCore* core, Thumbnailer* thumbs, QWidget* parent = nullptr);
    void setOutput(QScreen* screen, QSize simulated = {});
    class PlaylistView* playlist() const { return playlist_; }
    QRect room() const;  // on the screen, where the window with colour, geometry and masks may lie
    std::function<void()> layoutChanged;

protected:
    void closeEvent(QCloseEvent* e) override;
    void showEvent(QShowEvent* e) override;

private:
    QLabel* cell(class QHBoxLayout* row, const char* caption, const char* style);
    void refresh();
    // Landscape output: the list and the view, the bar across the window.
    // Portrait output: the list, the view as high as the window, and the buttons in a column.
    // Colour, geometry and masks are always in their own window over the view.
    void arrange();
    void fit();  // sizes of the parts that the person can drag

    AppCore* core_;
    QPointer<QScreen> output_;
    QSize simulated_, outputSize_;
    bool column_ = false;  // the arrangement for a portrait output
    QWidget *root_ = nullptr, *header_, *side_, *outputCell_, *nameCell_;
    PreviewView* view_;
    class ControlBar* bar_;
    class PlaylistView* playlist_;
    QLabel *position_, *remaining_, *name_, *screen_;
};
