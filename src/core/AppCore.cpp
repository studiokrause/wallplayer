#include "core/AppCore.h"

#include <QCollator>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QGuiApplication>
#include <QScreen>
#include <algorithm>
#include <cmath>

#include "core/FileTypes.h"

#include "core/Lang.h"
#include "media/MpvPlayer.h"
#include "render/RenderThread.h"

AppCore::AppCore(Engine* engine, RenderThread* renderer, QObject* parent)
    : QObject(parent), engine_(engine), renderer_(renderer) {
    settings_.load();
    Lang::set(settings_.language);
    engine_->setLoop(settings_.loop);
    engine_->setVolume(settings_.volume);
    engine_->setMuted(settings_.muted);
    engine_->setPictureSeconds(settings_.pictureSeconds);
    files_ = Settings::readPlaylist(Settings::currentPlaylist(), &settings_.trims);
    engine_->setTrims(settings_.trims);
    connect(engine_, &Engine::changed, this, &AppCore::changed);
    saveTimer_.setSingleShot(true);
    saveTimer_.setInterval(500);
    connect(&saveTimer_, &QTimer::timeout, this, &AppCore::saveNow);
}

void AppCore::saveLater() { saveTimer_.start(); }

void AppCore::saveNow() {
    saveTimer_.stop();
    settings_.pictures.insert(screenName_, picture_);
    settings_.save();
}

void AppCore::command(Action action) {
    switch (action) {
    case Action::PlayStop:
        if (!engine_->playing())
            start();
        else if (engine_->paused())
            engine_->setPaused(false);
        else {
            stopped_ = engine_->file();  // Play starts this file again
            engine_->stop();
        }
        break;
    case Action::Pause:
        if (engine_->playing()) engine_->setPaused(!engine_->paused());
        break;
    case Action::Back: engine_->seekBy(-5); break;
    case Action::Forward: engine_->seekBy(5); break;
    case Action::MarkIn:
    case Action::MarkOut:
    case Action::ClearMarks: mark(action); break;
    case Action::Previous: engine_->previous(); break;
    case Action::Next: engine_->next(); break;
    case Action::Loop:
        settings_.loop = static_cast<Engine::Loop>((static_cast<int>(settings_.loop) + 1) % 3);
        engine_->setLoop(settings_.loop);
        saveLater();
        emit changed();
        break;
    case Action::VolumeUp: setVolume(settings_.volume + 5); break;
    case Action::VolumeDown: setVolume(settings_.volume - 5); break;
    case Action::Mute:
        settings_.muted = !settings_.muted;
        engine_->setMuted(settings_.muted);
        saveLater();
        emit changed();
        break;
    default: emit uiRequested(action); break;
    }
}

void AppCore::mark(Action action) {
    const QString file = engine_->file();
    if (file.isEmpty() || isPicture(file)) return;
    const double at = engine_->current()->position();
    Trim trim = settings_.trims.value(file);
    if (action == Action::MarkIn) {
        trim.in = at;
        if (trim.out > 0 && trim.out < at + 0.2) trim.out = 0;
    } else if (action == Action::MarkOut) {
        if (at < 0.2) return;  // nothing would be left to play
        if (trim.in > at - 0.2) trim.in = 0;
        trim.out = at;
    } else {
        trim = {};
    }
    if (trim.in > 0 || trim.out > 0)
        settings_.trims.insert(file, trim);
    else
        settings_.trims.remove(file);
    engine_->setTrim(file, trim);
    saveList(Settings::ownPlaylist());
    saveLater();
    emit changed();
}

void AppCore::loadList(const QString& file) {
    const QStringList files = Settings::readPlaylist(file, &settings_.trims);
    engine_->setTrims(settings_.trims);
    setFiles(files);
    saveLater();
    stopped_.clear();
    start();
}

void AppCore::saveList(const QString& file) { Settings::writePlaylist(file, files_, settings_.trims); }

bool AppCore::isPicture(const QString& path) {
    return FileTypes::pictureExtensions().contains(QFileInfo(path).suffix().toLower());
}

bool AppCore::isPlaylist(const QString& path) {
    return FileTypes::playlistExtensions().contains(QFileInfo(path).suffix().toLower());
}

void AppCore::openChosen(const QStringList& files) {
    if (files.isEmpty()) return;
    if (files.size() == 1 && isPlaylist(files.first())) {
        loadList(files.first());
        return;
    }
    if (files.size() == 1) {
        // Already on the list: play it there instead of adding it again.
        const int at = files_.indexOf(QFileInfo(files.first()).absoluteFilePath());
        if (at >= 0) {
            playIndex(at);
            return;
        }
    }
    const qsizetype first = files_.size();
    addPaths(files);
    if (files_.size() > first) playIndex(int(first));
}

void AppCore::setVolume(int percent) {
    settings_.volume = std::clamp(percent, 0, 100);
    engine_->setVolume(settings_.volume);
    saveLater();
    emit changed();
}

void AppCore::setPictureSeconds(int seconds) {
    settings_.pictureSeconds = seconds;
    engine_->setPictureSeconds(seconds);
    saveLater();
}

void AppCore::setCrosshairWidth(int pixels) {
    settings_.crosshairWidth = pixels;
    applyView();
    saveLater();
}

void AppCore::setCrosshairColor(bool picture, const QColor& color) {
    (picture ? settings_.pictureColor : settings_.crosshairColor) = color;
    applyView();
    saveLater();
}

void AppCore::setLanguage(const QString& code) {
    settings_.language = code;
    Lang::set(code);
    saveLater();
}

bool AppCore::isMedia(const QString& path) {
    const QString suffix = QFileInfo(path).suffix().toLower();
    return suffix == "gif" || isPicture(path) || FileTypes::videoExtensions().contains(suffix);
}

void AppCore::open(const QStringList& paths) {
    if (paths.isEmpty()) return;
    if (paths.size() == 1) {
        // A media file is not looked up first: an unreachable network share would freeze the window.
        if (isMedia(paths.first()) || (!isPlaylist(paths.first()) && !QFileInfo(paths.first()).isDir())) {
            openFile(paths.first());
            return;
        }
    }
    setFiles({}, false);
    addPaths(paths);
}

void AppCore::openFile(const QString& file) {
    const QStringList list{QDir::cleanPath(QFileInfo(file).absoluteFilePath())};
    engine_->play(list, 0);  // first, so that the file is loaded only once
    setFiles(list);
}

void AppCore::addPaths(const QStringList& paths) {
    QCollator natural;
    natural.setNumericMode(true);
    natural.setCaseSensitivity(Qt::CaseInsensitive);
    QStringList added;
    for (const QString& path : paths) {
        const QFileInfo info(path);
        if (info.isDir()) {
            QStringList found;
            QDirIterator it(path, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                // Absolute: the saved playlist lives in another folder.
                const QString file = QFileInfo(it.next()).absoluteFilePath();
                if (isMedia(file)) found << file;
            }
            std::sort(found.begin(), found.end(), natural);
            added << found;
        } else if (isPlaylist(path)) {
            added << Settings::readPlaylist(path, &settings_.trims);
        } else if (info.isFile() && isMedia(path)) {
            added << info.absoluteFilePath();
        }
    }
    if (added.isEmpty()) return;
    engine_->setTrims(settings_.trims);
    const bool wasEmpty = files_.isEmpty();
    setFiles(files_ + added);
    if (wasEmpty) start();
}

void AppCore::setFiles(const QStringList& files, bool save) {
    files_ = files;
    if (save) saveList(Settings::ownPlaylist());
    engine_->setFiles(files_);
    emit playlistChanged();
    emit changed();
}

void AppCore::playIndex(int index) { engine_->play(files_, index); }
void AppCore::start() { engine_->play(files_, std::max<int>(0, files_.indexOf(stopped_))); }

void AppCore::setScreenName(const QString& name) {
    if (!screenName_.isEmpty()) settings_.pictures.insert(screenName_, picture_);
    screenName_ = name;
    picture_ = settings_.pictures.value(name);
    applyView();
    emit pictureChanged();
}

void AppCore::setPicture(const Picture& picture) {
    picture_ = picture;
    applyView();
    saveLater();
    emit pictureChanged();
}

void AppCore::setKeystone(bool on) {
    keystone_ = on;
    setDragging(false);
    pointer_ = picture_.geometry.corners[corner_];
    applyView();
    emit pictureChanged();
}

int AppCore::nearest(QPointF fraction) const {
    double aspect = 16.0 / 9;
    for (const QScreen* screen : QGuiApplication::screens())
        if (screen->name() == screenName_ && screen->size().height() > 0)
            aspect = double(screen->size().width()) / screen->size().height();
    if (!simulated_.isEmpty()) aspect = double(simulated_.width()) / simulated_.height();
    return geom::nearestCorner(picture_.geometry.corners, fraction, aspect);
}

void AppCore::select(int corner) {
    corner_ = corner;
    pointer_ = picture_.geometry.corners[corner_];
    applyView();
    emit pictureChanged();
}

// The crosshair stands on the corner that a click would take. Dragging moves that corner by as much
// as the mouse moves, so nothing jumps and the corner does not have to be hit.
void AppCore::pointerMoved(QPointF fraction) {
    if (!keystone_) return;
    if (dragging_) {
        Picture p = picture_;
        p.geometry.corners[corner_] = fraction + grip_;
        pointer_ = fraction + grip_;
        setPicture(p);
    } else if (const int corner = nearest(fraction); corner != corner_) {
        select(corner);
    }
}

void AppCore::pointerPressed(QPointF fraction) {
    if (!keystone_) return;
    select(nearest(fraction));
    grip_ = picture_.geometry.corners[corner_] - fraction;
    setDragging(true);
}

void AppCore::setDragging(bool on) {
    if (dragging_ == on) return;
    dragging_ = on;
    emit draggingChanged(on);
}

QSize AppCore::outputPixels() const {
    if (!simulated_.isEmpty()) return simulated_;
    for (const QScreen* screen : QGuiApplication::screens())
        if (screen->name() == screenName_) return screen->size() * screen->devicePixelRatio();
    return {1920, 1080};
}

void AppCore::setCorner(int corner, QPointF fraction) {
    corner_ = corner;
    pointer_ = fraction;
    Picture p = picture_;
    p.geometry.corners[corner] = fraction;
    setPicture(p);
}

void AppCore::nudgeCorner(int dx, int dy, QSize outputPixels) {
    if (!keystone_ || outputPixels.isEmpty()) return;
    Picture p = picture_;
    QPointF& c = p.geometry.corners[corner_];
    c += QPointF(double(dx) / outputPixels.width(), double(dy) / outputPixels.height());
    pointer_ = c;
    setPicture(p);
}

void AppCore::applyView() {
    render::ViewParams v;
    v.geometry = picture_.geometry;
    v.color = picture_.color;
    v.filter = picture_.filter;
    v.supersample = picture_.supersample;
    v.crosshair = keystone_ && settings_.crosshair;
    v.crosshairPos = pointer_;
    v.crosshairWidth = settings_.crosshairWidth;
    v.movedColor = settings_.crosshairColor;
    v.pictureColor = settings_.pictureColor;
    renderer_->setParams(v);
}
