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
    QWidget* scrolled(QWidget* page);
    QWidget* colourTab();
    QWidget* cornerFields();
    QWidget* geometryTab();
    void refresh();

    AppCore* core_;
    QList<std::function<void()>> refreshers_;
};
