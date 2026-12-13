#pragma once
#include <QWidget>
#include <functional>

#include "core/AppCore.h"

// The list above the "Screens" button, like the one of Win+P: where the picture goes, and the way
// out of a duplicated desktop.
class ScreensPopup : public QWidget {
public:
    // duplicated: groups of monitors that show the same picture, as Displays::duplicated() gives them.
    ScreensPopup(AppCore* core, const QList<QStringList>& duplicated, QWidget* parent);
    // Opens above the button, on its monitor.
    void openAbove(const QWidget* button);
    std::function<void()> closed;

protected:
    void hideEvent(class QHideEvent* e) override;
};
