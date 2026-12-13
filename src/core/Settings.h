#pragma once
#include <QColor>
#include <QHash>
#include <QPoint>
#include <QString>
#include <QStringList>

#include "core/Engine.h"
#include "core/FileTypes.h"
#include "core/Trim.h"
#include "render/Warp.h"

// What is remembered for one output screen.
struct Picture {
    geom::Geometry geometry;
    render::Color color;
    render::Filter filter = render::Filter::Bilinear;
    bool supersample = false;
};

// Everything is kept in files in the profile folder, not in the registry:
// settings.json and playlist.vwplaylist.
struct Settings {
    enum class SecondScreen { Ask, Always, Never };

    QString language = "en";
    QString lastFolder;     // where media came from the last time
    int controlsHeight = 432;  // colour and geometry controls on the two-screen panel
    QString defaultFolder;  // for the file windows, empty = where the last one was
    bool seeThroughBar = true, seeThroughWindows = true;
    bool askOnClose = false;
    bool checkDefault = false;  // at start, ask to be the default player
    int pictureSeconds = 10;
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
    SecondScreen secondScreen = SecondScreen::Ask;
    QString outputScreen;              // screen name, empty = primary
    QHash<QString, Picture> pictures;  // by screen name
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
