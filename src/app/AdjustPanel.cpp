#include "app/AdjustPanel.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QCoreApplication>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <algorithm>
#include <cmath>
#include <memory>

#include "app/MaskEditor.h"
#include "app/Shortcuts.h"
#include "app/Widgets.h"
#include "core/Lang.h"

AdjustPanel::AdjustPanel(AppCore* core, QWidget* parent) : QTabWidget(parent), core_(core) {
    setFocusPolicy(Qt::NoFocus);
    addTab(scrolled(colourTab()), QString());
    addTab(scrolled(geometryTab()), QString());
    addTab(masksTab(), QString());  // no scrolling: the wheel zooms the drawing
    // Undo and redo, beside the tabs: they count for both.
    auto* steps = new QWidget;
    auto* row = new QHBoxLayout(steps);
    row->setContentsMargins(0, 3, 14, 3);
    row->setSpacing(4);
    for (const Action action : {Action::Undo, Action::Redo}) {
        const bool redo = action == Action::Redo;
        auto* b = new QPushButton;
        b->setObjectName("step");
        b->setFocusPolicy(Qt::NoFocus);
        b->setIcon(undoIcon(redo));
        b->setIconSize(QSize(16, 16));
        row->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, action] { core_->command(action); });
        refreshers_.append([this, b, redo] {
            // On the masks tab they take back the masks.
            const bool masks = currentIndex() == 2;
            b->setEnabled(redo ? (masks ? core_->canRedoMasks() : core_->canRedo()) : (masks ? core_->canUndoMasks() : core_->canUndo()));
        });
    }
    setCornerWidget(steps);
    const auto names = [this, steps] {
        setTabText(0, Shortcuts::withKey(T("Colour"), Action::Colour));
        setTabText(1, Shortcuts::withKey(T("Geometry"), Action::Geometry));
        setTabText(2, Shortcuts::withKey(T("Masks"), Action::Masks));
        const auto buttons = steps->findChildren<QPushButton*>();
        buttons[0]->setToolTip(Shortcuts::withKey(T("Undo"), Action::Undo));
        buttons[1]->setToolTip(Shortcuts::withKey(T("Redo"), Action::Redo));
    };
    connect(core_, &AppCore::shortcutsChanged, this, names);
    names();
    connect(this, &QTabWidget::currentChanged, this, [this] {
        refresh();
        if (heightChanged) heightChanged();
    });
    // The guides and corner editing belong to the geometry tab.
    connect(this, &QTabWidget::currentChanged, this, [this](int tab) {
        if (isVisible()) core_->setKeystone(tab == 1);
    });
    // A click on the tab that is already open: after Esc there is no other way back.
    connect(this, &QTabWidget::tabBarClicked, this, [this](int tab) {
        if (tab == 1 && currentIndex() == 1 && isVisible()) core_->setKeystone(true);
    });
    connect(core_, &AppCore::pictureChanged, this, [this] { refresh(); });
    connect(core_, &AppCore::masksChanged, this, [this] { refresh(); });
    refresh();
}

QWidget* AdjustPanel::masksTab() {
    PresetList list;
    list.names = [this] {
        QStringList names;
        for (const mask::Preset& p : core_->maskPresets()) names << p.name;
        return names;
    };
    list.apply = [this](int i) { core_->applyMaskPreset(i); };
    list.save = [this](const QString& name) { core_->saveMaskPreset(name); };
    list.rename = [this](int i, const QString& name) { core_->renameMaskPreset(i, name); };
    list.remove = [this](int i) { core_->removeMaskPreset(i); };
    list.used = [this](int i) { return core_->maskPresets()[i].set == core_->masks(); };
    list.contents = [this](int i) {
        QStringList names;
        for (const mask::Shape& s : core_->maskPresets()[i].set.shapes) names << (s.additive ? "+ " : "− ") + s.name;
        return names.isEmpty() ? T("No shapes") : names.join('\n');
    };
    list.saveHint = "Keeps all the shapes of this screen under a name";
    return new MaskEditor(core_, presetRow(list));
}

int AdjustPanel::wantedHeight() const {
    const auto* area = qobject_cast<const QScrollArea*>(currentWidget());
    return area ? area->widget()->sizeHint().height() + tabBar()->sizeHint().height() + 2 : sizeHint().height();
}

// A button for every preset, and one that keeps the present state.
QWidget* AdjustPanel::presetRow(bool geometry) {
    PresetList list;
    list.names = [this, geometry] {
        QStringList names;
        for (const Preset& p : core_->presets(geometry)) names << p.name;
        return names;
    };
    list.apply = [this, geometry](int i) { core_->applyPreset(geometry, i); };
    list.save = [this, geometry](const QString& name) { core_->savePreset(geometry, name); };
    list.rename = [this, geometry](int i, const QString& name) { core_->renamePreset(geometry, i, name); };
    list.remove = [this, geometry](int i) { core_->removePreset(geometry, i); };
    list.used = [this, geometry](int i) { return core_->usesPreset(geometry, core_->presets(geometry)[i]); };
    list.contents = [this, geometry](int i) { return contents(geometry, core_->presets(geometry)[i].picture); };
    list.saveHint = geometry ? "Keeps all of the geometry under a name: cropping, scale, shift, corners, rotation, mirroring, fit, smoothing and the linked sliders" : "Keeps the present colour settings under a name";
    return presetRow(list);
}

QWidget* AdjustPanel::presetRow(const PresetList& source) {
    auto list = std::make_shared<PresetList>(source);
    auto* box = new QGroupBox(T("Presets"));
    auto* grid = new QGridLayout(box);
    grid->setContentsMargins(10, 4, 10, 6);
    grid->setSpacing(4);
    constexpr int columns = 4;
    for (int i = 0; i < columns; ++i) grid->setColumnStretch(i, 1);
    auto* save = new QPushButton("+  " + T("Save…"));
    save->setFocusPolicy(Qt::NoFocus);
    save->setToolTip(T(list->saveHint));
    connect(save, &QPushButton::clicked, this, [this, list] { askName(*list, -1); });
    grid->addWidget(save, 0, 0);
    auto shown = std::make_shared<QStringList>();
    auto buttons = std::make_shared<QList<QPushButton*>>();
    auto cells = std::make_shared<QList<QWidget*>>();
    refreshers_.append([this, grid, save, list, shown, buttons, cells] {
        const QStringList names = list->names();
        if (names != *shown) {
            *shown = names;
            for (QWidget* cell : std::as_const(*cells)) {
                cell->hide();
                cell->deleteLater();  // the click that removed it may still be running
            }
            cells->clear();
            buttons->clear();
            for (int i = 0; i < names.size(); ++i) {
                QString text = fontMetrics().elidedText(names[i], Qt::ElideRight, 80);
                auto* b = new QPushButton(text.replace('&', "&&"));
                b->setFocusPolicy(Qt::NoFocus);
                b->setCheckable(true);
                b->setMinimumWidth(60);
                b->setContextMenuPolicy(Qt::CustomContextMenu);
                connect(b, &QPushButton::clicked, this, [this, list, i] {
                    list->apply(i);
                    refresh();  // the click has toggled the button
                });
                connect(b, &QWidget::customContextMenuRequested, this, [this, b, list, i, name = names[i]](QPoint at) {
                    QMenu menu;
                    menu.setWindowFlag(Qt::WindowStaysOnTopHint);
                    const QAction* update = menu.addAction(T("Update with the present settings"));
                    const QAction* rename = menu.addAction(T("Rename…"));
                    const QAction* remove = menu.addAction(T("Delete"));
                    const QAction* chosen = menu.exec(b->mapToGlobal(at));
                    if (!chosen) return;
                    if (chosen == update) list->save(name);
                    if (chosen == rename) askName(*list, i);
                    if (chosen == remove) askRemove(*list, i);
                });
                auto* remove = new QPushButton(QStringLiteral("✕"));
                remove->setObjectName("remove");
                remove->setFocusPolicy(Qt::NoFocus);
                remove->setFixedWidth(24);
                remove->setToolTip(T("Delete"));
                connect(remove, &QPushButton::clicked, this, [this, list, i] { askRemove(*list, i); });
                auto* cell = new QWidget;
                cell->setAttribute(Qt::WA_TranslucentBackground);
                auto* pair = new QHBoxLayout(cell);
                pair->setContentsMargins(0, 0, 0, 0);
                pair->setSpacing(0);
                pair->addWidget(b, 1);
                pair->addWidget(remove);
                grid->addWidget(cell, i / columns, i % columns);
                buttons->append(b);
                cells->append(cell);
            }
            grid->addWidget(save, int(names.size()) / columns, int(names.size()) % columns);
            QMetaObject::invokeMethod(this, [this] { if (heightChanged) heightChanged(); }, Qt::QueuedConnection);
        }
        for (int i = 0; i < buttons->size(); ++i) {
            buttons->at(i)->setChecked(list->used(i));
            buttons->at(i)->setToolTip(names[i] + '\n' + list->contents(i) + '\n' +
                                       T("Click: use it. Right click: update, rename or delete."));
        }
    });
    return box;
}

// What a preset holds, for its tooltip.
QString AdjustPanel::contents(bool geometry, const Picture& p) const {
    const auto number = [](double v) { return QString::number(v, 'f', 2); };
    if (!geometry)
        return QStringList{T("Black point") + ' ' + number(p.color.black), T("White point") + ' ' + number(p.color.white),
                           T("Gamma") + ' ' + number(p.color.gamma), T("Contrast") + ' ' + number(p.color.contrast),
                           T("Saturation") + ' ' + number(p.color.saturation)}
            .join('\n');
    const geom::Geometry& g = p.geometry;
    const QSize size = core_->outputPixels();
    QStringList corners;
    for (const QPointF& c : g.corners)
        corners << QStringLiteral("%1, %2").arg(std::lround(c.x() * size.width())).arg(std::lround(c.y() * size.height()));
    QStringList lines{T("Cropping") + QStringLiteral(":  ↑ %1  ↓ %2  ← %3  → %4").arg(number(g.cropTop), number(g.cropBottom), number(g.cropLeft), number(g.cropRight)),
                      T("Scale") + QStringLiteral(":  %1 × %2").arg(number(g.scaleX), number(g.scaleY)),
                      T("Shift") + QStringLiteral(":  %1%, %2%").arg(g.shiftX * 100, 0, 'f', 1).arg(g.shiftY * 100, 0, 'f', 1),
                      T("Corner pin") + ":  " + corners.join("  |  ")};
    if (g.rotation) lines << T("Rotation") + QStringLiteral(":  %1°").arg(g.rotation);
    if (g.flipH) lines << T("Flip horizontal");
    if (g.flipV) lines << T("Flip vertical");
    return lines.join('\n');
}

void AdjustPanel::askRemove(const PresetList& list, int index) {
    const QString name = list.names().value(index);
    if (name.isEmpty()) return;
    QMessageBox box(QMessageBox::Question, T("Presets"), T("Delete the preset \"%1\"?").arg(name), {}, window());
    box.setTextFormat(Qt::PlainText);
    auto* yes = box.addButton(T("Yes"), QMessageBox::YesRole);
    auto* no = box.addButton(T("No"), QMessageBox::NoRole);
    box.setEscapeButton(no);
    box.setDefaultButton(no);
    box.setWindowFlag(Qt::WindowStaysOnTopHint);
    box.exec();
    if (box.clickedButton() == yes) list.remove(index);
}

void AdjustPanel::askName(const PresetList& list, int index) {
    QInputDialog dialog(window());
    dialog.setWindowFlag(Qt::WindowStaysOnTopHint);
    dialog.setWindowTitle(T("Presets"));
    dialog.setLabelText(T("Name:"));
    dialog.setOkButtonText(T("Save"));
    dialog.setCancelButtonText(T("Cancel"));
    if (index >= 0) dialog.setTextValue(list.names().value(index));
    if (dialog.exec() != QDialog::Accepted) return;
    const QString name = dialog.textValue().simplified().left(60);
    if (index >= 0)
        list.rename(index, name);
    else
        list.save(name);
}

QWidget* AdjustPanel::scrolled(QWidget* page) {
    auto* area = new QScrollArea;
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setWidgetResizable(true);
    area->setWidget(page);
    area->setMinimumWidth(page->minimumSizeHint().width() + 12);
    // While the page can be scrolled, the wheel scrolls it and does not turn the value under the mouse.
    for (QWidget* w : page->findChildren<QWidget*>())
        if (qobject_cast<QAbstractSlider*>(w) || qobject_cast<QAbstractSpinBox*>(w) || qobject_cast<QComboBox*>(w))
            w->installEventFilter(this);
    return area;
}

bool AdjustPanel::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::Wheel)
        for (QObject* o = watched->parent(); o; o = o->parent())
            if (auto* area = qobject_cast<QScrollArea*>(o); area && area->verticalScrollBar()->isVisible()) {
                QCoreApplication::sendEvent(area->verticalScrollBar(), event);
                return true;
            }
    return QTabWidget::eventFilter(watched, event);
}

void AdjustPanel::slider(QGridLayout* grid, int row, int column, const char* name, double low, double high,
                         std::function<double(const Picture&)> get, std::function<void(Picture&, double)> set,
                         const char* hint, bool percent) {
    auto* label = new QLabel(T(name));
    auto* s = new Fader;
    const QString fine = T("Drag with the right button: ten times finer");
    if (hint) label->setToolTip(T(hint));
    s->setToolTip(hint ? T(hint) + '\n' + fine : fine);
    const double steps = percent ? 1000 : 100;  // slider positions in one unit
    s->setRange(static_cast<int>(std::lround(low * steps)), static_cast<int>(std::lround(high * steps)));
    s->setOrigin(static_cast<int>(std::lround(get(Picture{}) * steps)));  // the fill shows the change from neutral
    auto* value = new QLabel;
    value->setObjectName("dim");
    value->setFixedWidth(percent ? 48 : 34);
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
    connect(s, &QSlider::valueChanged, this, [this, set, steps](int v) {
        Picture p = core_->picture();
        set(p, v / steps);
        core_->setPicture(p);
    });
    refreshers_.append([this, s, value, back, get, neutral, steps, percent] {
        const QSignalBlocker block(s);
        const double v = get(core_->picture());
        s->setValue(static_cast<int>(std::lround(v * steps)));
        value->setText(percent ? QString::number(v * 100, 'f', 1) + '%' : QString::number(v, 'f', 2));
        back->setEnabled(std::abs(v - neutral) > 0.4 / steps);
    });
}

void AdjustPanel::link(QGridLayout* grid, int row, bool Settings::* pair, const char* hint) {
    auto* b = new QPushButton;
    b->setObjectName("link");
    b->setFocusPolicy(Qt::NoFocus);
    b->setCheckable(true);
    b->setIcon(linkIcon());
    b->setIconSize(QSize(16, 16));
    b->setToolTip(T(hint));
    grid->addWidget(b, row, 4);
    connect(b, &QPushButton::clicked, this, [this, pair](bool on) { core_->setLinked(pair, on); });
    refreshers_.append([this, b, pair] { b->setChecked(core_->settings().*pair); });
}

void AdjustPanel::setPaired(bool Settings::* pair, double& moved, double& other, double value) const {
    moved = value;
    if (core_->settings().*pair) other = value;
}

QWidget* AdjustPanel::colourTab() {
    auto* page = new QWidget;
    auto* grid = new QGridLayout(page);
    grid->setContentsMargins(14, 10, 14, 10);
    grid->addWidget(presetRow(false), 0, 0, 1, 4);
    slider(grid, 1, 0, "Black point", 0, 0.5, [](const Picture& p) { return p.color.black; },
           [](Picture& p, double v) { p.color.black = float(v); }, "Darker tones than this turn black");
    slider(grid, 2, 0, "White point", 0.5, 1, [](const Picture& p) { return p.color.white; },
           [](Picture& p, double v) { p.color.white = float(v); }, "Lighter tones than this turn white");
    slider(grid, 3, 0, "Gamma", 0.3, 3, [](const Picture& p) { return p.color.gamma; },
           [](Picture& p, double v) { p.color.gamma = float(v); }, "Brightness of the mid tones");
    slider(grid, 4, 0, "Contrast", 0, 2, [](const Picture& p) { return p.color.contrast; },
           [](Picture& p, double v) { p.color.contrast = float(v); });
    slider(grid, 5, 0, "Saturation", 0, 2, [](const Picture& p) { return p.color.saturation; },
           [](Picture& p, double v) { p.color.saturation = float(v); });
    auto* reset = new QPushButton(T("Reset colour"));
    reset->setObjectName("resetAll");  // orange while there is something to take back
    reset->setFocusPolicy(Qt::NoFocus);
    refreshers_.append([this, reset] { reset->setEnabled(!(core_->picture().color == Picture{}.color)); });
    grid->addWidget(reset, 6, 1);
    connect(reset, &QPushButton::clicked, this, [this] {
        Picture p = core_->picture();
        p.color = {};
        core_->setPicture(p);
    });
    grid->setRowStretch(7, 1);
    return page;
}

QWidget* AdjustPanel::geometryTab() {
    auto* page = new QWidget;
    auto* grid = new QGridLayout(page);
    grid->setContentsMargins(14, 10, 14, 10);
    const auto button = [this, grid](const char* text, int row, int column, std::function<void(Picture&)> change,
                                     std::function<bool(const Picture&)> checked = {}) -> QPushButton* {
        auto* b = new QPushButton(T(text));
        b->setFocusPolicy(Qt::NoFocus);
        grid->addWidget(b, row + 1, column, 1, 3);
        connect(b, &QPushButton::clicked, this, [this, change] {
            Picture p = core_->picture();
            change(p);
            core_->setPicture(p);
        });
        if (checked) {
            b->setCheckable(true);
            refreshers_.append([this, b, checked] { b->setChecked(checked(core_->picture())); });
        }
        return b;
    };
    grid->addWidget(presetRow(true), 0, 0, 1, 9);
    button("Rotate 90°", 0, 0, [](Picture& p) { p.geometry.rotation = (p.geometry.rotation + 90) % 360; });
    button("Flip horizontal", 0, 3, [](Picture& p) { p.geometry.flipH = !p.geometry.flipH; },
           [](const Picture& p) { return p.geometry.flipH; });
    button("Flip vertical", 0, 6, [](Picture& p) { p.geometry.flipV = !p.geometry.flipV; },
           [](const Picture& p) { return p.geometry.flipV; });

    auto* cropping = new QGroupBox(T("Cropping"));
    auto* crop = new QGridLayout(cropping);
    crop->setContentsMargins(10, 4, 10, 6);
    // Top and bottom in the upper row, left and right in the lower one; the link button between them.
    const auto sides = [this](Picture& p, bool left, double v) {
        auto& g = p.geometry;
        setPaired(&Settings::linkCropSides, left ? g.cropLeft : g.cropRight, left ? g.cropRight : g.cropLeft, v);
    };
    const auto ends = [this](Picture& p, bool top, double v) {
        auto& g = p.geometry;
        setPaired(&Settings::linkCropEnds, top ? g.cropTop : g.cropBottom, top ? g.cropBottom : g.cropTop, v);
    };
    slider(crop, 1, 0, "From left", 0, 0.45, [](const Picture& p) { return p.geometry.cropLeft; },
           [sides](Picture& p, double v) { sides(p, true, v); });
    slider(crop, 1, 5, "From right", 0, 0.45, [](const Picture& p) { return p.geometry.cropRight; },
           [sides](Picture& p, double v) { sides(p, false, v); });
    slider(crop, 0, 0, "From top", 0, 0.45, [](const Picture& p) { return p.geometry.cropTop; },
           [ends](Picture& p, double v) { ends(p, true, v); });
    slider(crop, 0, 5, "From bottom", 0, 0.45, [](const Picture& p) { return p.geometry.cropBottom; },
           [ends](Picture& p, double v) { ends(p, false, v); });
    link(crop, 0, &Settings::linkCropEnds, "Top and bottom move together");
    link(crop, 1, &Settings::linkCropSides, "Left and right move together");
    crop->setColumnStretch(1, 1);
    crop->setColumnStretch(6, 1);
    grid->addWidget(cropping, 2, 0, 1, 9);
    auto* scaling = new QGroupBox(T("Scale"));
    auto* scale = new QGridLayout(scaling);
    scale->setContentsMargins(10, 4, 10, 6);
    // Linked, the two keep their proportion, and stop where either would leave its range.
    const auto resize = [this](Picture& p, bool horizontal, double v) {
        double& moved = horizontal ? p.geometry.scaleX : p.geometry.scaleY;
        double& other = horizontal ? p.geometry.scaleY : p.geometry.scaleX;
        if (core_->settings().linkScale && moved > 0 && other > 0) {
            const double ratio = other / moved;
            const double low = std::max(0.5, 0.5 / ratio), high = std::min(1.5, 1.5 / ratio);
            moved = low <= high ? std::clamp(v, low, high) : v;
            other = std::clamp(moved * ratio, 0.5, 1.5);
        } else {
            moved = v;
        }
    };
    slider(scale, 0, 0, "Horizontal", 0.5, 1.5, [](const Picture& p) { return p.geometry.scaleX; },
           [resize](Picture& p, double v) { resize(p, true, v); }, "Makes the picture wider or narrower around its centre");
    slider(scale, 0, 5, "Vertical", 0.5, 1.5, [](const Picture& p) { return p.geometry.scaleY; },
           [resize](Picture& p, double v) { resize(p, false, v); }, "Makes the picture taller or shorter around its centre");
    link(scale, 0, &Settings::linkScale, "Width and height scale together");
    scale->setColumnStretch(1, 1);
    scale->setColumnStretch(6, 1);
    grid->addWidget(scaling, 3, 0, 1, 9);
    auto* shifting = new QGroupBox(T("Shift"));
    auto* shift = new QGridLayout(shifting);
    shift->setContentsMargins(10, 4, 10, 6);
    slider(shift, 0, 0, "Horizontal", -1, 1, [](const Picture& p) { return p.geometry.shiftX; },
           [](Picture& p, double v) { p.geometry.shiftX = v; }, "Moves the picture left or right, in widths of the screen", true);
    slider(shift, 0, 5, "Vertical", -1, 1, [](const Picture& p) { return p.geometry.shiftY; },
           [](Picture& p, double v) { p.geometry.shiftY = v; }, "Moves the picture up (below zero) or down, in heights of the screen", true);
    shift->setColumnStretch(1, 1);
    shift->setColumnStretch(6, 1);
    grid->addWidget(shifting, 4, 0, 1, 9);
    grid->addWidget(cornerFields(), 5, 0, 1, 9);

    auto* fit = new QComboBox;
    fit->addItems({T("Fit: inside"), T("Fit: fill"), T("Fit: stretch")});
    auto* filter = new QComboBox;
    filter->addItems({T("Nearest"), T("Bilinear"), "Bicubic (Catmull-Rom)", "Mitchell", "Lanczos3"});
    fit->setFocusPolicy(Qt::NoFocus);
    filter->setFocusPolicy(Qt::NoFocus);
    grid->addWidget(fit, 6, 0, 1, 3);
    grid->addWidget(new QLabel(T("Smoothing")), 6, 3);
    grid->addWidget(filter, 6, 4, 1, 2);
    auto* super = new QCheckBox(T("Supersampling 2×"));
    super->setFocusPolicy(Qt::NoFocus);
    grid->addWidget(super, 6, 6, 1, 3);
    fit->setToolTip(T("Inside: the whole picture, with black bars.\nFill: no bars, the edges are cut.\nStretch: proportions are ignored."));
    filter->setToolTip(T("How pixels are calculated when the picture is scaled or distorted"));
    super->setToolTip(T("Smoother slanted edges; more work for the graphics card"));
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

    auto* cross = new QCheckBox(T("Guides"));
    cross->setFocusPolicy(Qt::NoFocus);
    cross->setToolTip(T("Guides on the output through the corner being moved and the corners of the picture"));
    grid->addWidget(cross, 7, 0, 1, 3);
    connect(cross, &QCheckBox::clicked, this, [this](bool on) { core_->setCrosshair(on); });
    auto* straight = button("Reset corners", 6, 3, [](Picture& p) { p.geometry.corners = geom::Geometry().corners; });
    straight->setObjectName("resetAll");
    refreshers_.append([this, straight] {
        straight->setEnabled(core_->picture().geometry.corners != geom::Geometry().corners);
    });
    auto* note = new QLabel(T("Drag anywhere: the nearest corner moves. Arrows: 1 px, with Shift 10 px."));
    note->setObjectName("dim");
    note->setWordWrap(true);
    grid->addWidget(note, 8, 0, 1, 9);
    grid->setRowStretch(9, 1);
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

// Where each corner of the picture stands, in pixels of the output; placed as on the screen.
QWidget* AdjustPanel::cornerFields() {
    auto* box = new QGroupBox(T("Corner pin"));
    const QString grab = T("The guides take the corner nearest to the mouse.\nDrag anywhere to move it; the arrow keys move it by 1 px.");
    box->setToolTip(grab);
    auto* grid = new QGridLayout(box);
    grid->setContentsMargins(10, 4, 10, 6);
    grid->setHorizontalSpacing(4);
    const char* names[4] = {"1 ↖", "2 ↗", "3 ↘", "4 ↙"};
    const int place[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};  // row, side
    for (int corner = 0; corner < 4; ++corner) {
        const int row = place[corner][0], first = place[corner][1] * 8;
        grid->addWidget(new QLabel(QString::fromUtf8(names[corner])), row, first);
        for (int axis = 0; axis < 2; ++axis) {
            auto* field = new QSpinBox;
            field->setButtonSymbols(QAbstractSpinBox::NoButtons);
            field->setKeyboardTracking(false);  // applies on Enter or when the field is left
            field->setFocusPolicy(Qt::ClickFocus);
            field->setFixedWidth(54);
            field->setAlignment(Qt::AlignRight);
            field->setToolTip(T("Position of this corner in output pixels; Enter applies.") + '\n' + grab);
            auto* back = new QPushButton(T("Reset"));
            back->setObjectName("reset");
            back->setFocusPolicy(Qt::NoFocus);
            const int column = first + 1 + axis * 3;
            grid->addWidget(new QLabel(axis ? "Y" : "X"), row, column);
            grid->addWidget(field, row, column + 1);
            grid->addWidget(back, row, column + 2);

            const auto move = [this, corner, axis](int pixels) {
                const QSize size = core_->outputPixels();
                QPointF at = core_->picture().geometry.corners[corner];
                if (axis)
                    at.setY(double(pixels) / size.height());
                else
                    at.setX(double(pixels) / size.width());
                core_->setCorner(corner, at);
            };
            const auto neutral = [this, corner, axis] {
                const QPointF at = geom::Geometry().corners[corner];
                const QSize size = core_->outputPixels();
                return static_cast<int>(std::lround(axis ? at.y() * size.height() : at.x() * size.width()));
            };
            connect(field, &QSpinBox::valueChanged, this, move);
            connect(back, &QPushButton::clicked, this, [move, neutral] { move(neutral()); });
            refreshers_.append([this, field, back, corner, axis, neutral] {
                const QSize size = core_->outputPixels();
                const int length = axis ? size.height() : size.width();
                const QPointF at = core_->picture().geometry.corners[corner];
                const int pixels = static_cast<int>(std::lround((axis ? at.y() : at.x()) * length));
                const QSignalBlocker block(field);
                field->setRange(-length, 2 * length);
                // Setting the same value again would wipe what is being typed.
                if (field->value() != pixels) field->setValue(pixels);
                back->setEnabled(pixels != neutral());
            });
        }
    }
    grid->setColumnStretch(7, 1);  // between the left and the right corners
    return box;
}

void AdjustPanel::refresh() {
    for (const auto& f : refreshers_) f();
}
