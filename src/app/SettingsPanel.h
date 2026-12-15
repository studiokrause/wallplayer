#pragma once
#include <QList>
#include <QWidget>
#include <functional>

#include "core/AppCore.h"

class QLabel;

// Everything that is set once: language, behaviour, looks and the file types.
class SettingsPanel : public QWidget {
public:
    explicit SettingsPanel(AppCore* core, QWidget* parent = nullptr);

    std::function<void()> languageChanged;  // every window has to be made again
    std::function<void()> lookChanged;      // see-through or solid
    std::function<void()> chooseDefault;    // register the ticked types and open Windows
    std::function<void()> closed;

    // A key pressed while the shortcuts tab waits for one belongs to it.
    bool capture(const class QKeyEvent& e);

private:
    void showDefault();  // whether Windows opens the ticked types with this program

    AppCore* core_;
    QLabel* status_;
    class ShortcutsPage* keys_;
};
