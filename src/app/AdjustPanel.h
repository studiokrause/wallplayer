#pragma once
#include <QList>
#include <QTabWidget>
#include <functional>

#include "core/AppCore.h"

class QGridLayout;

// Colour and geometry controls of the current output screen.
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
    QWidget* scrolled(QWidget* page);
    QWidget* colourTab();
    QWidget* cornerFields();
    QWidget* geometryTab();
    void refresh();
    QString contents(bool geometry, const Picture& picture) const;
    void askRemove(bool geometry, int index);
    void askName(bool geometry, int index);  // index -1: save under a new name

    AppCore* core_;
    QList<std::function<void()>> refreshers_;
};
