#pragma once
#include <QListWidget>
#include <QWidget>

#include "core/AppCore.h"
#include "core/Thumbnailer.h"

// The list with thumbnails and its buttons. Files and folders can be dropped on it.
class PlaylistView : public QWidget {
public:
    PlaylistView(AppCore* core, Thumbnailer* thumbs, QWidget* parent = nullptr);
    void hideTitle();  // in a window that has its own header

protected:
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dropEvent(QDropEvent* e) override;

private:
    void rebuild();
    void removeSelected();
    void storeOrder();
    void updateAll();

    class QCheckBox* all_;
    class QLabel* title_;

    AppCore* core_;
    Thumbnailer* thumbs_;
    QListWidget* list_;
    int shown_ = -1;  // row of the file on screen
};
