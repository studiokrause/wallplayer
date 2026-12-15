#include "app/SettingsPanel.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QTabWidget>
#include <QVBoxLayout>
#include <memory>

#include "app/ShortcutsPage.h"
#include "app/Theme.h"
#include "core/FileTypes.h"
#include "core/Lang.h"

namespace {
QPushButton* button(const QString& text) {
    auto* b = new QPushButton(text);
    b->setFocusPolicy(Qt::NoFocus);
    return b;
}
}  // namespace

SettingsPanel::SettingsPanel(AppCore* core, QWidget* parent) : QWidget(parent), core_(core) {
    setObjectName("bar");
    setAttribute(Qt::WA_StyledBackground);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(8);
    // Tabs and framed groups, as in the colour and geometry window.
    auto* tabs = new QTabWidget;
    tabs->setFocusPolicy(Qt::NoFocus);
    column->addWidget(tabs, 1);
    const auto page = [tabs](const char* name) {
        auto* content = new QWidget;
        auto* list = new QVBoxLayout(content);
        list->setContentsMargins(14, 8, 14, 8);
        list->setSpacing(8);
        tabs->addTab(content, T(name));
        return list;
    };
    const auto group = [](QVBoxLayout* list, const char* name) {
        auto* box = new QGroupBox(T(name));
        auto* rows = new QGridLayout(box);
        rows->setContentsMargins(10, 6, 10, 10);
        rows->setHorizontalSpacing(10);
        rows->setVerticalSpacing(8);
        rows->setColumnMinimumWidth(0, 250);
        rows->setColumnStretch(1, 1);
        list->addWidget(box);
        return rows;
    };
    auto* general = page("General");
    auto* grid = group(general, "Program");
    const auto option = [this](QGridLayout* rows, const char* text, bool Settings::* value, bool look) {
        auto* box = new QCheckBox(T(text));
        box->setFocusPolicy(Qt::NoFocus);
        box->setChecked(core_->settings().*value);
        rows->addWidget(box, rows->rowCount(), 0, 1, 2);
        connect(box, &QCheckBox::clicked, this, [this, value, look](bool on) {
            core_->settings().*value = on;
            core_->saveLater();
            if (look && lookChanged) lookChanged();
        });
    };

    auto* language = new QComboBox;
    for (const Lang::Info& info : Lang::available()) language->addItem(QString::fromUtf8(info.name), info.code);
    language->setCurrentIndex(language->findData(Lang::current()));
    language->setFocusPolicy(Qt::NoFocus);
    grid->addWidget(new QLabel(T("Language")), 0, 0);
    grid->addWidget(language, 0, 1);
    connect(language, &QComboBox::activated, this, [this, language](int i) {
        const QString code = language->itemData(i).toString();
        if (code == Lang::current()) return;
        core_->setLanguage(code);
        if (languageChanged) languageChanged();
    });

    option(grid, "Ask before closing", &Settings::askOnClose, false);
    auto* looks = group(general, "Look");
    option(looks, "See-through control bar", &Settings::seeThroughBar, true);
    option(looks, "See-through windows", &Settings::seeThroughWindows, true);
    general->addStretch();

    auto* playback = page("Playback");
    auto* monitors = page("Screens and guides");
    grid = group(monitors, "Screens");
    auto* second = new QComboBox;
    second->addItems({T("Ask"), T("Move the picture there"), T("Stay on this screen")});
    second->setCurrentIndex(static_cast<int>(core_->settings().secondScreen));
    second->setFocusPolicy(Qt::NoFocus);
    grid->addWidget(new QLabel(T("When a second screen is found")), 0, 0);
    grid->addWidget(second, 0, 1);
    connect(second, &QComboBox::activated, this, [this](int i) {
        core_->settings().secondScreen = static_cast<Settings::SecondScreen>(i);
        core_->saveLater();
    });

    grid = group(playback, "While playing");
    auto* seconds = new QSpinBox;
    seconds->setRange(1, 3600);
    seconds->setSuffix(QStringLiteral(" s"));
    seconds->setValue(core_->settings().pictureSeconds);
    seconds->setFocusPolicy(Qt::ClickFocus);
    seconds->setKeyboardTracking(false);
    seconds->setButtonSymbols(QAbstractSpinBox::NoButtons);
    grid->addWidget(new QLabel(T("A picture stays on screen for")), 0, 0);
    grid->addWidget(seconds, 0, 1);
    connect(seconds, &QSpinBox::valueChanged, this, [this](int v) { core_->setPictureSeconds(v); });

    auto* warning = new QSpinBox;
    warning->setRange(0, 600);
    warning->setSuffix(QStringLiteral(" s"));
    warning->setSpecialValueText(T("never"));
    warning->setValue(core_->settings().endWarning);
    warning->setFocusPolicy(Qt::ClickFocus);
    warning->setKeyboardTracking(false);
    warning->setButtonSymbols(QAbstractSpinBox::NoButtons);
    warning->setToolTip(T("In the playlist and on the position bar. The Out point counts as the end."));
    grid->addWidget(new QLabel(T("The progress bar turns red before the end by")), 1, 0);
    grid->addWidget(warning, 1, 1);
    connect(warning, &QSpinBox::valueChanged, this, [this](int v) {
        core_->settings().endWarning = v;
        core_->saveLater();
    });

    grid = group(monitors, "Guides");
    auto* line = new QSpinBox;
    line->setRange(1, 10);
    line->setSuffix(QStringLiteral(" px"));
    line->setValue(core_->settings().crosshairWidth);
    line->setFocusPolicy(Qt::ClickFocus);
    line->setButtonSymbols(QAbstractSpinBox::NoButtons);
    grid->addWidget(new QLabel(T("Guide line width")), 1, 0);
    grid->addWidget(line, 1, 1);
    connect(line, &QSpinBox::valueChanged, this, [this](int v) { core_->setCrosshairWidth(v); });

    auto* guides = new QCheckBox(T("Show guides"));
    guides->setFocusPolicy(Qt::NoFocus);
    guides->setChecked(core_->settings().crosshair);
    grid->addWidget(guides, 0, 0, 1, 2);
    connect(guides, &QCheckBox::clicked, this, [this](bool on) { core_->setCrosshair(on); });
    connect(core_, &AppCore::pictureChanged, guides, [this, guides] { guides->setChecked(core_->settings().crosshair); });

    // Ready colours, one click each, and any other one behind the last button.
    const auto colours = [this, grid](const char* name, bool picture, int row) {
        auto* line = new QHBoxLayout;
        line->setSpacing(4);
        auto swatches = std::make_shared<QList<QPushButton*>>();
        const auto chosen = [this, picture] {
            return picture ? core_->settings().pictureColor : core_->settings().crosshairColor;
        };
        const auto paint = [chosen, swatches] {
            bool found = false;
            for (int i = 0; i < swatches->size(); ++i) {
                QPushButton* b = swatches->at(i);
                const bool last = i == swatches->size() - 1;
                const QColor colour = last ? chosen() : QColor(b->property("colour").toString());
                const bool on = last ? !found : colour == chosen();
                found = found || on;
                b->setStyleSheet(QStringLiteral("min-width:18px; max-width:18px; min-height:18px; max-height:18px;"
                                                "padding:0; border:2px solid %1; %2")
                                     .arg(on ? "#ffffff" : "#505050",
                                          last && !on ? QString() : "background:" + colour.name() + ';'));
            }
        };
        for (const char* preset : {"#ffe000", "#ff1f1a", "#00e040", "#00d8ff", "#2060ff", "#ff30d0", "#ffffff"}) {
            auto* b = button(QString());
            b->setProperty("colour", QString::fromLatin1(preset));
            swatches->append(b);
            line->addWidget(b);
            connect(b, &QPushButton::clicked, this, [this, picture, paint, preset] {
                core_->setCrosshairColor(picture, QColor(QString::fromLatin1(preset)));
                paint();
            });
        }
        auto* other = button(QStringLiteral("…"));
        other->setToolTip(T("Another colour"));
        swatches->append(other);
        line->addWidget(other);
        line->addStretch();
        connect(other, &QPushButton::clicked, this, [this, picture, paint, chosen] {
            const QColor colour = QColorDialog::getColor(chosen(), this);
            if (!colour.isValid()) return;
            core_->setCrosshairColor(picture, colour);
            paint();
        });
        paint();
        grid->addWidget(new QLabel(T(name)), row, 0);
        grid->addLayout(line, row, 1);
    };
    colours("Colour of the dragged corner", false, 2);
    colours("Colour of the picture corners", true, 3);
    monitors->addStretch();


    grid = group(playback, "Files");
    playback->addStretch();
    auto* folder = new QLabel;
    folder->setObjectName("dim");
    folder->setMinimumWidth(10);
    const auto showFolder = [this, folder] {
        const QString chosen = QDir::toNativeSeparators(core_->settings().defaultFolder);
        const QString last = QDir::toNativeSeparators(core_->settings().lastFolder);
        QString text = chosen;
        if (chosen.isEmpty())
            text = T("The one used last") + (last.isEmpty() ? QString() : " (" + last + ")");
        folder->setText(folder->fontMetrics().elidedText(text, Qt::ElideMiddle, 300));
        folder->setToolTip(chosen.isEmpty() ? last : chosen);
    };
    connect(core_, &AppCore::playlistChanged, folder, showFolder);
    showFolder();
    auto* browse = button(T("Browse…"));
    auto* clear = button(T("Clear"));
    auto* pick = new QHBoxLayout;
    folder->setMinimumWidth(300);
    pick->addWidget(folder, 1);
    pick->addWidget(browse);
    pick->addWidget(clear);
    grid->addWidget(new QLabel(T("Default folder for media files")), 0, 0);
    grid->addLayout(pick, 1, 0, 1, 2);
    connect(browse, &QPushButton::clicked, this, [this, showFolder] {
        const QString dir = QFileDialog::getExistingDirectory(this, {}, core_->fileFolder());
        if (dir.isEmpty()) return;
        core_->settings().defaultFolder = dir;
        core_->saveLater();
        showFolder();
    });
    connect(clear, &QPushButton::clicked, this, [this, showFolder] {
        core_->settings().defaultFolder.clear();
        core_->saveLater();
        showFolder();
    });

    // The types WallPlayer is offered for.
    auto* formats = page("File types");
    auto* types = new QGroupBox(T("Open with WallPlayer"));
    types->setToolTip(T("Tick the types WallPlayer should be offered for"));
    auto* inside = new QVBoxLayout(types);
    inside->setContentsMargins(10, 4, 10, 8);
    const auto family = [this, inside](const char* name, const QStringList& extensions) {
        auto* caption = new QLabel(T(name));
        caption->setObjectName("dim");
        inside->addWidget(caption);
        auto* boxes = new QGridLayout;
        boxes->setHorizontalSpacing(8);
        boxes->setVerticalSpacing(2);
        inside->addLayout(boxes);
        for (int i = 0; i < extensions.size(); ++i) {
            const QString e = extensions[i];
            auto* box = new QCheckBox(e);
            box->setFocusPolicy(Qt::NoFocus);
            box->setChecked(core_->settings().associate.contains(e));
            boxes->addWidget(box, i / 6, i % 6);
            connect(box, &QCheckBox::clicked, this, [this, e](bool on) {
                QStringList& list = core_->settings().associate;
                list.removeAll(e);
                if (on) list << e;
                core_->saveLater();
                showDefault();
            });
        }
        boxes->setColumnStretch(6, 1);
    };
    family("Videos", FileTypes::videoExtensions());
    family("Pictures", FileTypes::pictureExtensions());
    family("Playlists", {FileTypes::playlistExtensions().first()});
    formats->addWidget(types);

    auto* standard = group(formats, "Default player");
    formats->addStretch();
    status_ = new QLabel;
    status_->setWordWrap(true);
    status_->setMinimumHeight(34);
    standard->addWidget(status_, 0, 0, 1, 2);
    auto* choose = button(T("Set as default player"));
    choose->setToolTip(T("Registers WallPlayer and opens Windows settings, where you choose it"));
    standard->addWidget(choose, 1, 0, 1, 2);
    option(standard, "At start, check whether WallPlayer is the default app for playing video files", &Settings::checkDefault, false);
    connect(choose, &QPushButton::clicked, this, [this] {
        if (chooseDefault) chooseDefault();
    });

    keys_ = new ShortcutsPage(core_);
    tabs->addTab(keys_, T("Shortcuts"));

    auto* foot = new QHBoxLayout;
    foot->setContentsMargins(14, 0, 14, 12);
    column->addLayout(foot);
    auto* version = new QLabel(QStringLiteral("WallPlayer " APP_VERSION " by studio.krause"));
    version->setObjectName("dim");
    foot->addWidget(version);
    foot->addStretch();
    auto* close = button(T("Close"));
    foot->addWidget(close);
    connect(close, &QPushButton::clicked, this, [this] {
        if (closed) closed();
    });

    // The choice is made in Windows, so look again while the window is open.
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] {
        if (isVisible()) showDefault();
    });
    timer->start(1500);
    showDefault();
}

bool SettingsPanel::capture(const QKeyEvent& e) { return keys_->capture(e); }

void SettingsPanel::showDefault() {
    QStringList ours;
    for (const QString& e : FileTypes::allTypes())
        if (FileTypes::isDefault(e)) ours << e;
    const QString text = ours.isEmpty() ? T("WallPlayer is not the default player now.")
                                        : T("WallPlayer is now the default for:") + ' ' + ours.join(", ");
    if (status_->text() != text) status_->setText(text);
}
