#include "core/Engine.h"

#include <algorithm>

#include "media/MpvPlayer.h"
#include "render/RenderThread.h"

Engine::Engine(std::array<MpvPlayer*, 2> players, RenderThread* renderer, QObject* parent)
    : QObject(parent), players_(players), renderer_(renderer) {
    for (int i = 0; i < 2; ++i) {
        connect(players_[i], &MpvPlayer::readyChanged, this, [this, i] { onReady(i); });
        connect(players_[i], &MpvPlayer::endReached, this, [this, i] { onEnd(i); });
        connect(players_[i], &MpvPlayer::failed, this, [this, i] { onFailed(i); });
    }
}

int Engine::nextIndex(int from) const {
    if (files_.isEmpty()) return -1;
    if (loop_ == Loop::One) return from;
    if (from + 1 < files_.size()) return from + 1;
    return loop_ == Loop::List ? 0 : -1;
}

void Engine::play(const QStringList& files, int index) {
    files_ = files;
    waiting_ = paused_ = false;
    failures_ = 0;
    if (index < 0 || index >= files_.size()) return;
    index_ = index;
    load(active_, index_, false);
    renderer_->setBlank(false);
    renderer_->setActive(active_);
    preload();
    emit changed();
}

void Engine::setFiles(const QStringList& files) {
    const QString playing = file();
    files_ = files;
    if (index_ < 0) return;
    const int at = files_.indexOf(playing);
    if (at >= 0) {
        index_ = at;
        preload();
    } else if (!files_.isEmpty()) {
        play(files_, std::min<int>(index_, files_.size() - 1));  // the playing file was removed
        return;
    } else {
        stop();
        return;
    }
    emit changed();
}

void Engine::next() {
    if (index_ < 0 || files_.isEmpty()) return;
    const int to = (index_ + 1) % files_.size();
    // The standby player usually holds it already: change places without a gap.
    if (to == standbyIndex_ && players_[1 - active_]->ready())
        advance();
    else
        play(files_, to);
}

void Engine::previous() {
    if (index_ < 0 || files_.isEmpty()) return;
    play(files_, (index_ + files_.size() - 1) % files_.size());
}

void Engine::stop() {
    index_ = standbyIndex_ = -1;
    waiting_ = paused_ = false;
    for (MpvPlayer* p : players_) p->stop();
    renderer_->setBlank(true);
    emit changed();
}

void Engine::preload() {
    MpvPlayer* standby = players_[1 - active_];
    standbyIndex_ = nextIndex(index_);
    if (standbyIndex_ < 0)
        standby->stop();
    else
        load(1 - active_, standbyIndex_, true);
}

void Engine::load(int player, int index, bool paused) {
    const Trim t = trims_.value(files_[index]);
    players_[player]->load(files_[index], paused, t.in, t.out);
}

void Engine::setTrim(const QString& file, Trim trim) {
    if (trim.in > 0 || trim.out > 0)
        trims_.insert(file, trim);
    else
        trims_.remove(file);
    if (index_ < 0) return;
    if (files_[index_] == file) {
        // An Out point set at the playing position must not make the picture jump away:
        // the file plays on and the point counts from the next time round.
        const bool ahead = trim.out > current()->position() + 0.5;
        current()->setRange(trim.in, ahead ? trim.out : 0);
    }
    // The waiting player has to stand on the new first frame.
    if (standbyIndex_ >= 0 && files_[standbyIndex_] == file) preload();
}

double Engine::played() const {
    const Trim t = trim();
    const double end = t.out > 0 ? t.out : current()->duration();
    return end > t.in ? std::clamp((current()->position() - t.in) / (end - t.in), 0.0, 1.0) : 0;
}

double Engine::left() const {
    const Trim t = trim();
    const double end = t.out > 0 ? t.out : current()->duration();
    return playing() && end > 0 ? std::max(0.0, end - current()->position()) : -1;
}

void Engine::seekTo(double seconds) {
    const Trim t = trim();
    seconds = std::max(seconds, t.in);
    if (t.out > 0) seconds = std::min(seconds, std::max(t.in, t.out - 0.1));
    current()->seekTo(seconds);
}

void Engine::seekBy(double seconds) {
    const Trim t = trim();
    if (t.in > 0 || t.out > 0)
        seekTo(current()->position() + seconds);
    else
        current()->seekBy(seconds);
}

void Engine::setLoop(Loop loop) {
    loop_ = loop;
    if (index_ >= 0 && nextIndex(index_) != standbyIndex_) preload();
}

void Engine::setPaused(bool paused) {
    paused_ = paused;
    players_[active_]->setPaused(paused);
    emit changed();
}

void Engine::setVolume(int percent) {
    for (MpvPlayer* p : players_) p->setVolume(percent);
}

void Engine::setMuted(bool muted) {
    for (MpvPlayer* p : players_) p->setMuted(muted);
}

void Engine::setPictureSeconds(int seconds) {
    for (MpvPlayer* p : players_) p->setPictureSeconds(seconds);
}

void Engine::advance() {
    waiting_ = false;
    const int old = active_;
    active_ = 1 - active_;
    index_ = standbyIndex_;
    players_[active_]->setPaused(paused_);
    renderer_->setActive(active_);
    players_[old]->setPaused(true);
    preload();
    emit changed();
}

void Engine::onReady(int player) {
    if (player == active_) {
        failures_ = 0;
    } else if (waiting_) {
        advance();
    }
}

void Engine::onEnd(int player) {
    if (player != active_ || standbyIndex_ < 0) return;
    if (players_[1 - active_]->ready())
        advance();
    else
        waiting_ = true;
}

// A broken or missing file is skipped without anything on screen.
void Engine::onFailed(int player) {
    if (++failures_ > files_.size() || (player == active_ && standbyIndex_ < 0)) {
        emit unplayable();
        return;
    }
    if (player == active_) {
        if (players_[1 - active_]->ready())
            advance();
        else
            waiting_ = true;
    } else {
        standbyIndex_ = nextIndex(standbyIndex_);
        if (standbyIndex_ >= 0) load(player, standbyIndex_, true);
    }
}
