#pragma once
#include <QObject>
#include <QElapsedTimer>
#include <QTimer>

#include "core/Settings.h"

class RenderThread;

// Every button, shortcut and (later) remote command goes through AppCore::command().
enum class Action {
    PlayStop, PlayPause, Stop, PlaySelected, Pause, Back, Forward, Previous, Next, Loop, VolumeUp, VolumeDown, Mute,
    Playlist, Colour, Geometry, FullScreen, ToggleUi, Quit, MarkIn, MarkOut, ClearMarks, 
    Monitor1, Monitor2, Monitor3, Monitor4,  // keep together: the number is counted from Monitor1
    OpenFiles, AddFolder, AppSettings, TestCard, Blackout, Undo, Redo,
    Screens  // the list of monitors above its button; the bar handles it itself
};

// The state of the program, without any window.
class AppCore : public QObject {
    Q_OBJECT
public:
    AppCore(Engine* engine, RenderThread* renderer, QObject* parent = nullptr);

    Engine* engine() const { return engine_; }
    RenderThread* renderer() const { return renderer_; }
    Settings& settings() { return settings_; }

    void command(Action action);

    // Playlist
    const QStringList& files() const { return files_; }
    void setFiles(const QStringList& files, bool save = true);
    void addPaths(const QStringList& paths);  // files and folders (with subfolders)
    void playIndex(int index);
    void start();  // plays the list from the beginning, if there is one
    void open(const QStringList& paths);  // what the program was started with
    void openFile(const QString& file);   // one file: it becomes the playlist
    void openChosen(const QStringList& files);  // picked with the Open button: added and played
    static bool isMedia(const QString& path);
    static bool isPicture(const QString& path);  // a still image
    static bool isPlaylist(const QString& path);
    void loadList(const QString& file);          // replaces the playlist
    void saveList(const QString& file);
    // Where the file windows start: the chosen folder, or the one used last.
    QString fileFolder() const { return settings_.defaultFolder.isEmpty() ? settings_.lastFolder : settings_.defaultFolder; }

    // An In or Out mark held with the mouse: the picture stands still and follows it.
    void holdMark();
    void moveMark(double seconds);
    void dropMark(bool out, double seconds);

    // Picture of the current output screen
    void setScreenName(const QString& name);
    const QString& screenName() const { return screenName_; }  // where the video is
    const Picture& picture() const { return picture_; }
    void setPicture(const Picture& picture);  // one step for Undo, or a part of the one being made
    // The next change starts a new step. soft: only after a pause, so that a row of key presses is one.
    void newStep(bool soft = false);
    bool canUndo() const { return !undo_.isEmpty(); }
    bool canRedo() const { return !redo_.isEmpty(); }

    // Colour and geometry are kept apart.
    const QList<Preset>& presets(bool geometry) const { return geometry ? settings_.geometryPresets : settings_.colourPresets; }
    bool usesPreset(bool geometry, const Preset& preset) const;  // the picture looks like this now
    void applyPreset(bool geometry, int index);
    void savePreset(bool geometry, const QString& name);  // a known name is replaced
    void renamePreset(bool geometry, int index, const QString& name);
    void removePreset(bool geometry, int index);

    render::TestCard testCard() const { return testCard_; }
    bool blackout() const { return blackout_; }

    // Keystone editing: the crosshair stands on the output while it is on.
    void setKeystone(bool on);
    bool keystone() const { return keystone_; }
    int selectedCorner() const { return corner_; }
    void pointerMoved(QPointF fraction);
    void pointerPressed(QPointF fraction);  // drags the nearest corner
    void pointerReleased() { setDragging(false); }
    void nudgeCorner(int dx, int dy, QSize outputPixels);
    void setCorner(int corner, QPointF fraction);  // typed by hand or reset
    QSize outputPixels() const;                    // of the monitor with the picture
    void simulate(QSize size) { simulated_ = size; }

    void setVolume(int percent);
    void setLanguage(const QString& code);
    void setPictureSeconds(int seconds);
    void setCrosshair(bool on);  // the guides
    void setLinked(bool Settings::* pair, bool on);  // sliders that move together
    void setCrosshairWidth(int pixels);
    bool endsSoon() const;  // the current file is about to end: its progress is shown in red
    void setCrosshairColor(bool picture, const QColor& color);  // picture: of the picture corners
    void saveLater();
    void saveNow();
    void setShortcuts(const QHash<QString, QStringList>& changes);

signals:
    void changed();          // playback state, volume, loop
    void playlistChanged();
    void pictureChanged();
    void draggingChanged(bool on);  // a corner is held with the mouse
    void uiRequested(Action action);
    void shortcutsChanged();

private:
    void applyView();
    void step(QList<Picture>& from, QList<Picture>& to);
    QList<Preset>& ownPresets(bool geometry) { return geometry ? settings_.geometryPresets : settings_.colourPresets; }
    void presetsChanged();
    void mark(Action action);  // In and Out of the playing file
    void storeTrim(const QString& file, Trim trim);
    void select(int corner);   // the crosshair jumps there
    void setDragging(bool on);
    int nearest(QPointF fraction) const;

    Engine* engine_;
    RenderThread* renderer_;
    Settings settings_;
    QStringList files_;
    QString stopped_;  // the file Stop was pressed on
    QString heldFile_;  // whose mark is held, empty = none
    double heldAt_ = 0;  // where it was playing before
    bool heldPaused_ = false;
    QSize simulated_;
    Picture picture_;
    QList<Picture> undo_, redo_;  // of the current screen, oldest first
    bool newStep_ = true;
    QElapsedTimer lastChange_;
    render::TestCard testCard_ = render::TestCard::None;
    bool blackout_ = false;
    QString screenName_;
    bool keystone_ = false, dragging_ = false;
    int corner_ = 0;
    QPointF pointer_{0.5, 0.5};
    QPointF grip_;  // from the pointer to the dragged corner
    QTimer saveTimer_;
};
