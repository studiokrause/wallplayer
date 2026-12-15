#pragma once
#include <QHash>
#include <QObject>
#include <QStringList>
#include <array>

#include "core/Trim.h"

class MpvPlayer;
class RenderThread;

// Gapless playback: one player is on screen, the other already holds the next file,
// paused on its first frame. At the end they change places.
class Engine : public QObject {
    Q_OBJECT
public:
    enum class Loop { List, One, Off };

    Engine(std::array<MpvPlayer*, 2> players, RenderThread* renderer, QObject* parent = nullptr);

    void play(const QStringList& files, int index = 0);
    void setFiles(const QStringList& files);  // edited list: the current file keeps playing
    void next();
    void previous();
    void stop();
    bool playing() const { return index_ >= 0; }
    void setLoop(Loop loop);
    void setPaused(bool paused);
    void setMuted(bool muted);
    void setVolume(int percent);
    void setPictureSeconds(int seconds);
    void setTrims(const QHash<QString, Trim>& trims) { trims_ = trims; }
    void setTrim(const QString& file, Trim trim);        // applies to what is playing now
    Trim trim() const { return trims_.value(file()); }   // of the current file
    double played() const;  // of the current file between In and Out: 0 to 1
    double left() const;    // seconds to Out or to the end of the file; below zero: not known
    void seekTo(double seconds);                         // stays between In and Out
    void seekBy(double seconds);
    bool paused() const { return paused_; }
    int index() const { return index_; }
    QString file() const { return index_ >= 0 ? files_.value(index_) : QString(); }
    MpvPlayer* current() const { return players_[active_]; }

signals:
    void changed();     // another file, stop or pause
    void unplayable();  // the picture stays black: nothing left to try

private:
    int nextIndex(int from) const;
    void preload();
    void load(int player, int index, bool paused);
    void advance();
    void onReady(int player);
    void onEnd(int player);
    void onFailed(int player);

    std::array<MpvPlayer*, 2> players_;
    RenderThread* renderer_;
    QStringList files_;
    QHash<QString, Trim> trims_;
    Loop loop_ = Loop::List;
    int active_ = 0, index_ = -1, standbyIndex_ = -1, failures_ = 0;
    bool waiting_ = false;  // the current file ended before the next one was ready
    bool paused_ = false;
};
