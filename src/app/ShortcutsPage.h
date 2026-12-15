#pragma once
#include <QList>
#include <QWidget>

#include "core/AppCore.h"

// The list of keys in the settings. A click on a key waits for another one.
class ShortcutsPage : public QWidget {
public:
    explicit ShortcutsPage(AppCore* core, QWidget* parent = nullptr);
    // While a key is awaited every key press ends here; false: none is awaited.
    bool capture(const class QKeyEvent& e);

protected:
    void hideEvent(class QHideEvent* e) override;

private:
    struct Cell {
        Action action;
        int index;
        class QPushButton* button;
    };
    void wait(int cell);  // -1: stop waiting
    void store();
    void refresh();

    AppCore* core_;
    QList<Cell> cells_;
    class QLabel* message_;
    int waiting_ = -1;
    QKeySequence asked_;  // taken by another action; the second press confirms
};
