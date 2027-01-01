#pragma once
#include <QColor>
#include <QHash>
#include <QPoint>
#include <QString>
#include <QStringList>
#include <optional>

#include "core/Engine.h"
#include "core/FileTypes.h"
#include "core/Masks.h"
#include "core/Trim.h"
#include "render/Warp.h"

// What is remembered for one output screen.
struct Picture {
    geom::Geometry geometry;
    render::Color color;
    render::Filter filter = render::Filter::Bilinear;
    bool supersample = false;

    bool operator==(const Picture&) const = default;
};

// Colour or geometry kept under a name; the other half of the picture is not used.
struct Preset {
    QString name;
    Picture picture;
    // Geometry: which sliders move together. Absent in presets of older versions.
    struct Links {
        bool scale = true, cropSides = false, cropEnds = false;
        bool operator==(const Links&) const = default;
    };
    std::optional<Links> links;
};

// Everything is kept in files in the profile folder, not in the registry:
// settings.json and playlist.vwplaylist.
struct Settings {
    enum class SecondScreen { Ask, Always, Never };

    QString language = "en";
    QString lastFolder;     // where media came from the last time
    QString defaultFolder;  // for the file windows, empty = where the last one was
    QHash<QString, QStringList> shortcuts;  // keys that differ from the defaults, by name of the action
    bool seeThroughBar = true, seeThroughWindows = true;
    bool askOnClose = true;
    bool checkDefault = false;  // at start, ask to be the default player
    int pictureSeconds = 10;
    int endWarning = 10;  // seconds before the end of a file when its progress turns red; 0: never
    int crosshairWidth = 2;  // pixels
    QColor crosshairColor{0xff, 0xe0, 0x00};  // of the corner being moved
    QColor pictureColor{0xff, 0x1f, 0x1a};    // of the corners of the picture
    QStringList associate = FileTypes::usualTypes();  // types the program is offered for
    int volume = 100;
    bool muted = false;
    Engine::Loop loop = Engine::Loop::List;
    bool crosshair = true;
    // Pairs of sliders in the geometry panel that move together.
    bool linkScale = true;
    bool linkCropSides = false;  // left and right
    bool linkCropEnds = false;   // top and bottom
    QList<Preset> colourPresets, geometryPresets;
    SecondScreen secondScreen = SecondScreen::Ask;
    QString outputScreen;              // screen name, empty = primary
    QHash<QString, Picture> pictures;  // by screen name
    QHash<QString, mask::Set> masks;   // by screen name
    QList<mask::Preset> maskPresets;
    mask::Display maskDisplay = mask::Display::On;
    int maskOpacity = 50;      // percent of the covering shown while translucent
    int maskOutlineWidth = 2;  // pixels: 2, 5 or 10
    QColor maskOutlineColor{0x00, 0xe0, 0xff};
    bool maskSnap = true;  // edges, middles and points pull what is dragged in the masks editor
    QHash<QString, Trim> trims;        // In and Out points by file path
    QHash<QString, QPoint> windows;    // overlay windows dragged elsewhere, from the screen's corner

    static QString profileDir();  // WALLPLAYER_PROFILE or %APPDATA%\WallPlayer
    static QString ownPlaylist();      // where the current list is saved
    static QString currentPlaylist();  // where it is read from (older versions wrote playlist.m3u8)
    void load();
    void save() const;

    // In and Out points travel with the list as VLC's start-time and stop-time lines.
    static QStringList readPlaylist(const QString& file, QHash<QString, Trim>* trims = nullptr);
    static bool writePlaylist(const QString& file, const QStringList& files, const QHash<QString, Trim>& trims = {});
};
