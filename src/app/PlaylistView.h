#pragma once
#include <QListWidget>
#include <QWidget>

#include "core/AppCore.h"
#include "core/Thumbnailer.h"

// The list with thumbnails and its buttons. Files and folders can be dropped on it.
class PlaylistView : public QWidget {
public:
    PlaylistView(AppCore* core, Thumbnailer* thumbs, QWidget* parent = nullptr);
    static constexpr int usualWidth = 460;
    void addFiles();   // Ins while the list is open
    void addFolder();  // Shift+Ins
    int highlighted() const;  // the row to play with Enter, -1 for none

protected:
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dropEvent(QDropEvent* e) override;

private:
    void rebuild();
    void removeSelected();
    void storeOrder();
    void updateAll();

    class QCheckBox* all_;
    class QLabel* total_;   // number of files and their length
    class QPushButton* remove_;

    AppCore* core_;
    Thumbnailer* thumbs_;
    QListWidget* list_;
    int shown_ = -1;  // row of the file on screen
};
