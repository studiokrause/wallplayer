#include "app/AdjustPanel.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <cmath>

#include "app/Widgets.h"
#include "core/Lang.h"

AdjustPanel::AdjustPanel(AppCore* core, QWidget* parent) : QTabWidget(parent), core_(core) {
    setFocusPolicy(Qt::NoFocus);
    addTab(colourTab(), T("Colour") + "  (C)");
    addTab(geometryTab(), T("Geometry") + "  (G)");
    // The crosshair and corner editing belong to the geometry tab.
    connect(this, &QTabWidget::currentChanged, this, [this](int tab) {
        if (isVisible()) core_->setKeystone(tab == 1);
    });
    connect(core_, &AppCore::pictureChanged, this, [this] { refresh(); });
    refresh();
}

void AdjustPanel::slider(QGridLayout* grid, int row, int column, const char* name, double low, double high,
                         std::function<double(const Picture&)> get, std::function<void(Picture&, double)> set) {
    auto* label = new QLabel(T(name));
    auto* s = new Fader;
    s->setRange(static_cast<int>(std::lround(low * 100)), static_cast<int>(std::lround(high * 100)));
    s->setOrigin(static_cast<int>(std::lround(get(Picture{}) * 100)));  // the fill shows the change from neutral
    auto* value = new QLabel;
    value->setObjectName("dim");
    value->setFixedWidth(34);
    grid->addWidget(label, row, column);
    grid->addWidget(s, row, column + 1);
    grid->addWidget(value, row, column + 2);
    auto* back = new QPushButton(T("Reset"));
    back->setObjectName("reset");
    back->setFocusPolicy(Qt::NoFocus);
    grid->addWidget(back, row, column + 3);
    const double neutral = get(Picture{});
    connect(back, &QPushButton::clicked, this, [this, set, neutral] {
        Picture p = core_->picture();
        set(p, neutral);
        core_->setPicture(p);
    });
    connect(s, &QSlider::valueChanged, this, [this, set](int v) {
        Picture p = core_->picture();
        set(p, v / 100.0);
        core_->setPicture(p);
    });
    refreshers_.append([this, s, value, back, get, neutral] {
        const QSignalBlocker block(s);
        const double v = get(core_->picture());
        s->setValue(static_cast<int>(std::lround(v * 100)));
        value->setText(QString::number(v, 'f', 2));
        back->setEnabled(std::abs(v - neutral) > 0.004);
    });
}

QWidget* AdjustPanel::colourTab() {
    auto* page = new QWidget;
    auto* grid = new QGridLayout(page);
    grid->setContentsMargins(14, 10, 14, 10);
    slider(grid, 0, 0, "Black point", 0, 0.5, [](const Picture& p) { return p.color.black; },
           [](Picture& p, double v) { p.color.black = float(v); });
    slider(grid, 1, 0, "White point", 0.5, 1, [](const Picture& p) { return p.color.white; },
           [](Picture& p, double v) { p.color.white = float(v); });
    slider(grid, 2, 0, "Gamma", 0.3, 3, [](const Picture& p) { return p.color.gamma; },
           [](Picture& p, double v) { p.color.gamma = float(v); });
    slider(grid, 3, 0, "Contrast", 0, 2, [](const Picture& p) { return p.color.contrast; },
           [](Picture& p, double v) { p.color.contrast = float(v); });
    slider(grid, 4, 0, "Saturation", 0, 2, [](const Picture& p) { return p.color.saturation; },
           [](Picture& p, double v) { p.color.saturation = float(v); });
    auto* reset = new QPushButton(T("Reset colour"));
    reset->setFocusPolicy(Qt::NoFocus);
    grid->addWidget(reset, 5, 1);
    connect(reset, &QPushButton::clicked, this, [this] {
        Picture p = core_->picture();
        p.color = {};
        core_->setPicture(p);
    });
    grid->setRowStretch(6, 1);
    return page;
}

QWidget* AdjustPanel::geometryTab() {
    auto* page = new QWidget;
    auto* grid = new QGridLayout(page);
    grid->setContentsMargins(14, 10, 14, 10);
    const auto button = [this, grid](const char* text, int row, int column, std::function<void(Picture&)> change,
                                     std::function<bool(const Picture&)> checked = {}) {
        auto* b = new QPushButton(T(text));
        b->setFocusPolicy(Qt::NoFocus);
        grid->addWidget(b, row, column, 1, 3);
        connect(b, &QPushButton::clicked, this, [this, change] {
            Picture p = core_->picture();
            change(p);
            core_->setPicture(p);
        });
        if (checked) {
            b->setCheckable(true);
            refreshers_.append([this, b, checked] { b->setChecked(checked(core_->picture())); });
        }
    };
    button("Rotate 90°", 0, 0, [](Picture& p) { p.geometry.rotation = (p.geometry.rotation + 90) % 360; });
    button("Flip horizontal", 0, 3, [](Picture& p) { p.geometry.flipH = !p.geometry.flipH; },
           [](const Picture& p) { return p.geometry.flipH; });
    button("Flip vertical", 0, 6, [](Picture& p) { p.geometry.flipV = !p.geometry.flipV; },
           [](const Picture& p) { return p.geometry.flipV; });

    auto* cropping = new QGroupBox(T("Cropping"));
    auto* crop = new QGridLayout(cropping);
    crop->setContentsMargins(10, 4, 10, 6);
    slider(crop, 0, 0, "From left", 0, 0.45, [](const Picture& p) { return p.geometry.cropLeft; },
           [](Picture& p, double v) { p.geometry.cropLeft = v; });
    slider(crop, 1, 0, "From right", 0, 0.45, [](const Picture& p) { return p.geometry.cropRight; },
           [](Picture& p, double v) { p.geometry.cropRight = v; });
    slider(crop, 0, 4, "From top", 0, 0.45, [](const Picture& p) { return p.geometry.cropTop; },
           [](Picture& p, double v) { p.geometry.cropTop = v; });
    slider(crop, 1, 4, "From bottom", 0, 0.45, [](const Picture& p) { return p.geometry.cropBottom; },
           [](Picture& p, double v) { p.geometry.cropBottom = v; });
    crop->setColumnStretch(1, 1);
    crop->setColumnStretch(5, 1);
    grid->addWidget(cropping, 1, 0, 2, 9);

    auto* fit = new QComboBox;
    fit->addItems({T("Fit: inside"), T("Fit: fill"), T("Fit: stretch")});
    auto* filter = new QComboBox;
    filter->addItems({T("Nearest"), T("Bilinear"), "Bicubic (Catmull-Rom)", "Mitchell", "Lanczos3"});
    fit->setFocusPolicy(Qt::NoFocus);
    filter->setFocusPolicy(Qt::NoFocus);
    grid->addWidget(fit, 3, 0, 1, 3);
    grid->addWidget(new QLabel(T("Smoothing")), 3, 3);
    grid->addWidget(filter, 3, 4, 1, 2);
    auto* super = new QCheckBox(T("Supersampling 2×"));
    super->setFocusPolicy(Qt::NoFocus);
    grid->addWidget(super, 3, 6, 1, 3);
    connect(fit, &QComboBox::activated, this, [this](int i) {
        Picture p = core_->picture();
        p.geometry.fit = static_cast<geom::Geometry::Fit>(i);
        core_->setPicture(p);
    });
    connect(filter, &QComboBox::activated, this, [this](int i) {
        Picture p = core_->picture();
        p.filter = static_cast<render::Filter>(i);
        core_->setPicture(p);
    });
    connect(super, &QCheckBox::clicked, this, [this](bool on) {
        Picture p = core_->picture();
        p.supersample = on;
        core_->setPicture(p);
    });

    auto* cross = new QCheckBox(T("Crosshair"));
    cross->setFocusPolicy(Qt::NoFocus);
    grid->addWidget(cross, 4, 0, 1, 3);
    connect(cross, &QCheckBox::clicked, this, [this](bool on) {
        core_->settings().crosshair = on;
        core_->saveLater();
        core_->setKeystone(core_->keystone());
    });
    button("Reset corners", 4, 3, [](Picture& p) { p.geometry.corners = geom::Geometry().corners; });
    auto* note = new QLabel(T("Drag anywhere: the nearest corner moves. Arrows: 1 px, with Shift 10 px."));
    note->setObjectName("dim");
    note->setWordWrap(true);
    grid->addWidget(note, 5, 0, 1, 9);
    grid->setRowStretch(6, 1);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(4, 1);
    grid->setColumnStretch(7, 1);
    refreshers_.append([this, fit, filter, super, cross] {
        fit->setCurrentIndex(static_cast<int>(core_->picture().geometry.fit));
        filter->setCurrentIndex(static_cast<int>(core_->picture().filter));
        super->setChecked(core_->picture().supersample);
        cross->setChecked(core_->settings().crosshair);
    });
    return page;
}

void AdjustPanel::refresh() {
    for (const auto& f : refreshers_) f();
}
