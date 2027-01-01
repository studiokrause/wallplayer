#include "core/AppCore.h"

#include <QCollator>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QGuiApplication>
#include <QScreen>
#include <QThreadPool>
#include <algorithm>
#include <cmath>
#include <utility>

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

AppCore::~AppCore() { QThreadPool::globalInstance()->waitForDone(); }  // masks being drawn

void AppCore::saveLater() { saveTimer_.start(); }

void AppCore::saveNow() {
    saveTimer_.stop();
    settings_.pictures.insert(screenName_, picture_);
    settings_.masks.insert(screenName_, masks_);
    settings_.save();
}

void AppCore::setShortcuts(const QHash<QString, QStringList>& changes) {
    settings_.shortcuts = changes;
    saveLater();
    emit shortcutsChanged();
}

void AppCore::command(Action action) {
    switch (action) {
    case Action::PlayStop:  // the first button of the bar
        command(engine_->playing() && !engine_->paused() ? Action::Stop : Action::PlayPause);
        break;
    case Action::PlayPause:
        if (!engine_->playing())
            start();
        else
            engine_->setPaused(!engine_->paused());
        break;
    case Action::Stop:
        if (!engine_->playing()) break;
        stopped_ = engine_->file();  // Play starts this file again
        engine_->stop();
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
    case Action::TestCard:
        testCard_ = static_cast<render::TestCard>((static_cast<int>(testCard_) + 1) % 3);
        applyView();
        emit changed();
        break;
    case Action::Blackout:
        blackout_ = !blackout_;
        applyView();
        emit changed();
        break;
    case Action::Undo: maskEditing_ ? undoMasks() : step(undo_, redo_); break;
    case Action::Redo: maskEditing_ ? redoMasks() : step(redo_, undo_); break;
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
    storeTrim(file, trim);
}

void AppCore::storeTrim(const QString& file, Trim trim) {
    if (trim.in > 0 || trim.out > 0)
        settings_.trims.insert(file, trim);
    else
        settings_.trims.remove(file);
    engine_->setTrim(file, trim);
    saveList(Settings::ownPlaylist());
    saveLater();
    emit changed();
}

void AppCore::holdMark() {
    const QString file = engine_->file();
    if (file.isEmpty() || isPicture(file)) return;
    heldFile_ = file;
    heldAt_ = engine_->current()->position();
    heldPaused_ = engine_->paused();
    engine_->setPaused(true);
    engine_->current()->setRange(0, 0);  // the old marks must not stop the search
}

void AppCore::moveMark(double seconds) {
    MpvPlayer* p = engine_->current();
    // Not onto the very end: that would finish the file.
    if (!heldFile_.isEmpty()) p->seekTo(std::clamp(seconds, 0.0, std::max(0.0, p->duration() - 0.2)));
}

void AppCore::dropMark(bool out, double seconds) {
    const QString file = std::exchange(heldFile_, {});
    if (file.isEmpty() || engine_->file() != file) return;
    MpvPlayer* p = engine_->current();
    const double length = p->duration();
    Trim trim = settings_.trims.value(file);
    // A mark pulled to its end of the bar is removed.
    if (out)
        trim.out = seconds > length - 0.25 ? 0 : std::max(seconds, trim.in + 0.2);
    else
        trim.in = seconds < 0.25 ? 0 : std::min(seconds, (trim.out > 0 ? trim.out : length) - 0.2);
    const double last = std::max(trim.in, (trim.out > 0 ? trim.out : length) - 0.2);
    p->seekTo(std::clamp(heldAt_, trim.in, last));
    storeTrim(file, trim);
    p->setRange(trim.in, trim.out);
    engine_->setPaused(heldPaused_);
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
    emit changed();  // the playlist shows it as the length of pictures
}

bool AppCore::endsSoon() const {
    const double left = engine_->left();
    return left >= 0 && left <= settings_.endWarning && settings_.endWarning > 0;
}

void AppCore::setCrosshair(bool on) {
    settings_.crosshair = on;
    applyView();
    saveLater();
    emit pictureChanged();  // every checkbox of this setting follows
}

void AppCore::setLinked(bool Settings::* pair, bool on) {
    settings_.*pair = on;
    saveLater();
    emit pictureChanged();  // the other copy of the panel follows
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
    settings_.lastFolder = QFileInfo(list.first()).absolutePath();
    saveLater();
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
    const QFileInfo from(paths.first());
    settings_.lastFolder = from.isDir() ? from.absoluteFilePath() : from.absolutePath();
    saveLater();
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
    if (!screenName_.isEmpty()) {
        settings_.pictures.insert(screenName_, picture_);
        settings_.masks.insert(screenName_, masks_);
    }
    screenName_ = name;
    picture_ = settings_.pictures.value(name);
    masks_ = settings_.masks.value(name);
    maskUndo_.clear();
    maskRedo_.clear();
    maskStep_ = true;
    composeMasks();
    emit masksChanged();
    undo_.clear();  // these steps belong to the other screen
    redo_.clear();
    newStep_ = true;
    applyView();
    emit pictureChanged();
}

void AppCore::newStep(bool soft) {
    if (!soft || !lastChange_.isValid() || lastChange_.elapsed() > 700) newStep_ = true;
}

// Takes the picture back to the newest one in "from"; "to" gets the way back.
void AppCore::step(QList<Picture>& from, QList<Picture>& to) {
    if (from.isEmpty() || dragging_) return;
    to << picture_;
    picture_ = from.takeLast();
    newStep_ = true;
    pointer_ = picture_.geometry.corners[corner_];
    applyView();
    saveLater();
    emit pictureChanged();
}

bool AppCore::usesPreset(bool geometry, const Preset& preset) const {
    const Picture& p = preset.picture;
    if (!geometry) return p.color == picture_.color;
    return p.geometry == picture_.geometry && p.filter == picture_.filter && p.supersample == picture_.supersample;
}

void AppCore::applyPreset(bool geometry, int index) {
    if (index < 0 || index >= presets(geometry).size()) return;
    const Preset preset = presets(geometry)[index];
    const Picture& from = preset.picture;
    Picture p = picture_;
    if (geometry) {
        p.geometry = from.geometry;
        p.filter = from.filter;
        p.supersample = from.supersample;
        if (preset.links) {
            settings_.linkScale = preset.links->scale;
            settings_.linkCropSides = preset.links->cropSides;
            settings_.linkCropEnds = preset.links->cropEnds;
        }
    } else {
        p.color = from.color;
    }
    newStep();
    setPicture(p);
    newStep();
    pointer_ = picture_.geometry.corners[corner_];
    applyView();
}

void AppCore::savePreset(bool geometry, const QString& name) {
    if (name.isEmpty()) return;
    QList<Preset>& list = ownPresets(geometry);
    const auto known = std::find_if(list.begin(), list.end(), [&name](const Preset& p) { return p.name == name; });
    Preset preset{name, picture_, {}};
    if (geometry) preset.links = Preset::Links{settings_.linkScale, settings_.linkCropSides, settings_.linkCropEnds};
    if (known != list.end())
        *known = preset;
    else
        list << preset;
    presetsChanged();
}

void AppCore::renamePreset(bool geometry, int index, const QString& name) {
    QList<Preset>& list = ownPresets(geometry);
    if (name.isEmpty() || index < 0 || index >= list.size()) return;
    for (int i = 0; i < list.size(); ++i)
        if (i != index && list[i].name == name) return;  // taken
    list[index].name = name;
    presetsChanged();
}

void AppCore::removePreset(bool geometry, int index) {
    QList<Preset>& list = ownPresets(geometry);
    if (index < 0 || index >= list.size()) return;
    list.removeAt(index);
    presetsChanged();
}

void AppCore::presetsChanged() {
    saveLater();
    emit pictureChanged();  // both copies of the panel follow
}

void AppCore::setPicture(const Picture& picture) {
    if (!(picture == picture_)) {
        if (newStep_) {
            undo_ << picture_;
            if (undo_.size() > 100) undo_.removeFirst();
        }
        newStep_ = false;
        redo_.clear();
        lastChange_.start();
    }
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
    newStep();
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

void AppCore::setMasks(const mask::Set& set) {
    if (set == masks_) return;
    if (maskStep_) {
        maskUndo_ << masks_;
        while (maskUndo_.size() > mask::kUndoSteps) maskUndo_.removeFirst();
        maskRedo_.clear();
        maskStep_ = false;
    }
    const bool follow = set.followGeometry != masks_.followGeometry;
    masks_ = set;
    if (follow) applyView();
    composeMasks();
    saveLater();
    emit masksChanged();
}

void AppCore::stepMasks(QList<mask::Set>& from, QList<mask::Set>& to) {
    if (from.isEmpty()) return;
    to << masks_;
    masks_ = from.takeLast();
    maskStep_ = true;
    applyView();
    composeMasks();
    saveLater();
    emit masksChanged();
}

void AppCore::undoMasks() { stepMasks(maskUndo_, maskRedo_); }
void AppCore::redoMasks() { stepMasks(maskRedo_, maskUndo_); }

void AppCore::applyMaskPreset(int index) {
    if (index < 0 || index >= settings_.maskPresets.size()) return;
    newMaskStep();
    setMasks(settings_.maskPresets[index].set);
    newMaskStep();
}

void AppCore::saveMaskPreset(const QString& name) {
    if (name.isEmpty()) return;
    QList<mask::Preset>& list = settings_.maskPresets;
    const auto known = std::find_if(list.begin(), list.end(), [&name](const mask::Preset& p) { return p.name == name; });
    if (known != list.end())
        known->set = masks_;
    else
        list << mask::Preset{name, masks_};
    saveLater();
    emit masksChanged();
}

void AppCore::renameMaskPreset(int index, const QString& name) {
    QList<mask::Preset>& list = settings_.maskPresets;
    if (name.isEmpty() || index < 0 || index >= list.size()) return;
    for (int i = 0; i < list.size(); ++i)
        if (i != index && list[i].name == name) return;  // taken
    list[index].name = name;
    saveLater();
    emit masksChanged();
}

void AppCore::removeMaskPreset(int index) {
    if (index < 0 || index >= settings_.maskPresets.size()) return;
    settings_.maskPresets.removeAt(index);
    saveLater();
    emit masksChanged();
}

void AppCore::setMaskDisplay(mask::Display display) {
    if (settings_.maskDisplay == display) return;
    const bool outlines = (display == mask::Display::Outlines) != (settings_.maskDisplay == mask::Display::Outlines);
    settings_.maskDisplay = display;
    if (outlines) composeMasks();
    applyView();
    saveLater();
    emit masksChanged();
}

void AppCore::setMaskOpacity(int percent) {
    settings_.maskOpacity = std::clamp(percent, 0, 100);
    applyView();
    saveLater();
    emit masksChanged();
}

void AppCore::setMaskOutline(const QColor& color, int width) {
    const bool wider = width != settings_.maskOutlineWidth;
    settings_.maskOutlineColor = color;
    settings_.maskOutlineWidth = width;
    if (wider) composeMasks();
    applyView();
    saveLater();
    emit masksChanged();
}

// Drawing the masks of a large screen takes a while: it is done away from the GUI thread, one at a time,
// and a change made meanwhile draws them once more when that one is ready.
void AppCore::composeMasks() {
    if (composing_) {
        composeAgain_ = true;
        return;
    }
    composing_ = true;
    composeAgain_ = false;
    const mask::Set set = masks_;
    const QSize pixels = outputPixels();
    const int outline = settings_.maskDisplay == mask::Display::Outlines ? settings_.maskOutlineWidth : 0;
    QThreadPool::globalInstance()->start([this, set, pixels, outline] {
        auto bitmap = mask::compose(set, pixels, outline);
        QMetaObject::invokeMethod(this, [this, bitmap] {
            renderer_->setMasks(bitmap);
            composing_ = false;
            if (composeAgain_) composeMasks();
        }, Qt::QueuedConnection);
    });
}

void AppCore::applyView() {
    render::ViewParams v;
    v.geometry = picture_.geometry;
    v.color = picture_.color;
    v.filter = picture_.filter;
    v.supersample = picture_.supersample;
    v.crosshair = keystone_ && settings_.crosshair;
    v.crosshairPos = pointer_;
    v.testCard = testCard_;
    v.blackout = blackout_;
    v.crosshairWidth = settings_.crosshairWidth;
    v.movedColor = settings_.crosshairColor;
    v.pictureColor = settings_.pictureColor;
    switch (settings_.maskDisplay) {
    case mask::Display::On: v.maskMode = 1; break;
    case mask::Display::Outlines: v.maskMode = 2; break;
    case mask::Display::Translucent: v.maskMode = 3; break;
    default: v.maskMode = 0; break;
    }
    v.maskFollow = masks_.followGeometry;
    v.maskOpacity = settings_.maskOpacity / 100.f;
    v.maskColor = settings_.maskOutlineColor;
    renderer_->setParams(v);
}
