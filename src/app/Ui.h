#pragma once
#include <QObject>
#include <functional>
#include <QHash>
#include <QPointer>
#include <QScreen>
#include <QWindow>

#include "core/AppCore.h"
#include "core/Thumbnailer.h"

class AdjustPanel;
class PanelWindow;
class PlaylistView;
class QScreen;
class VideoWindow;

// Decides which windows are on which screen and turns keys into actions.
// One screen: video full screen, the bar and the panels lie on top of it (Tab).
// Output on another screen: the control panel stays on the primary one.
class Ui : public QObject {
public:
    Ui(VideoWindow* video, QObject* parent = nullptr);
    ~Ui() override;
    void attach(AppCore* core, Thumbnailer* thumbs);

    void setOutput(QScreen* screen, bool askMasks = true);  // askMasks: offer the masks of the screen left
    void askSecondScreen(QScreen* screen);
    void askDefaultPlayer();  // at start, if the person wants to be asked
    void showBar(bool on);
    void showPlaylist(bool on);
    void showAdjust(bool on, int tab);  // 0 colour, 1 geometry, 2 masks
    void showSettings(bool on);
    bool dual() const;
    QList<QWidget*> visibleWindows() const;  // for the screenshots
    void setOffscreen(bool on) { offscreen_ = on; }
    void setSimulated(QSize size) { simulated_ = size; }  // pretend the monitor has this size
    void forcePanel();                       // the panel although there is one screen (screenshots)

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool key(class QKeyEvent* e);
    void perform(Action action);
    PlaylistView* shownList() const;  // the playlist on the screen, if there is one
    void place();
    QRect area() const;  // of the picture on its monitor
    void moveTo(int screen);  // the person picked a monitor
    void build();             // the windows over the video
    void retranslate();       // makes every window again in the new language
    void applyLook();         // see-through or solid
    void chooseDefaultPlayer();
    void quit();
    // A frameless window on the video; with a title it gets a header to drag it by.
    QWidget* overlay(QWidget* content, const QString& title = {}, const QString& key = {},
                     std::function<void()> closed = {});  // with it, an X in the header
    bool floating() const;  // the panel leaves colour and geometry to the window used over the picture
    void put(QWidget* window, const QString& key, QRect usual, const QRect& s);  // where the person left it, or usual
    void shade();  // the bar fades while the mouse is elsewhere
    void uncover(bool on);  // nothing over the picture while a corner is dragged

    VideoWindow* video_;
    AppCore* core_ = nullptr;
    Thumbnailer* thumbs_ = nullptr;
    QPointer<QScreen> output_;  // a monitor can be unplugged
    QWidget *bar_ = nullptr, *playlist_ = nullptr, *adjust_ = nullptr, *prompt_ = nullptr, *settings_ = nullptr;
    PlaylistView* list_ = nullptr;  // over the video; the panel has its own
    AdjustPanel* adjustPanel_ = nullptr;
    PanelWindow* panel_ = nullptr;
    class ControlBar* controls_ = nullptr;
    class SettingsPanel* settingsPanel_ = nullptr;
    QSize simulated_;
    QList<QWidget*> covered_;  // hidden for the time of a drag
    bool offscreen_ = false, fullScreen_ = true;
};
