#pragma once
#include <QHash>
#include <QPoint>
#include <QString>
#include <QStringList>

#include "core/Engine.h"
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
    int volume = 100;
    bool muted = false;
    Engine::Loop loop = Engine::Loop::List;
    bool crosshair = true;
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
