#pragma once
#include <QList>
#include <QTabWidget>
#include <functional>

#include "core/AppCore.h"

class QGridLayout;

// Colour and geometry controls of the current output screen.
// Presets of one kind, for the row of buttons that shows them.
struct PresetList {
    std::function<QStringList()> names;
    std::function<void(int)> apply;
    std::function<void(const QString&)> save;  // a known name is replaced
    std::function<void(int, const QString&)> rename;
    std::function<void(int)> remove;
    std::function<bool(int)> used;         // the present state looks like it
    std::function<QString(int)> contents;  // for the tooltip
    const char* saveHint = "";
};

class AdjustPanel : public QTabWidget {
public:
    explicit AdjustPanel(AppCore* core, QWidget* parent = nullptr);
    int wantedHeight() const;  // of the open tab without scrolling
    std::function<void()> heightChanged;
    void showColour() { setCurrentIndex(0); }
    void showGeometry() { setCurrentIndex(1); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void slider(QGridLayout* grid, int row, int column, const char* name, double low, double high,
                std::function<double(const Picture&)> get, std::function<void(Picture&, double)> set,
                const char* hint = nullptr, bool percent = false);  // percent: finer steps, shown as %
    // A button between two sliders; while it is on, they move together.
    void link(QGridLayout* grid, int row, bool Settings::* pair, const char* hint);
    // Sets one side of a pair and, when linked, gives the other the same value.
    void setPaired(bool Settings::* pair, double& moved, double& other, double value) const;
    QWidget* presetRow(bool geometry);
    QWidget* presetRow(const PresetList& list);
    QWidget* scrolled(QWidget* page);
    QWidget* colourTab();
    QWidget* cornerFields();
    QWidget* geometryTab();
    QWidget* masksTab();
    void refresh();
    QString contents(bool geometry, const Picture& picture) const;
    void askRemove(const PresetList& list, int index);
    void askName(const PresetList& list, int index);  // index -1: save under a new name

    AppCore* core_;
    QList<std::function<void()>> refreshers_;
};
