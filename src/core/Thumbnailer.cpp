#include "core/Thumbnailer.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <atomic>
#include <mpv/client.h>
#include <mpv/render.h>

#include "core/Settings.h"

namespace {
constexpr int kWidth = 160, kHeight = 90;
constexpr int kPatience = 8000;  // milliseconds for one picture

// late: no answer in time, as on a busy computer; it says nothing about the file.
Thumbnailer::Item grab(const QString& file, bool* late) {
    Thumbnailer::Item item;
    item.failed = true;
    mpv_handle* mpv = mpv_create();
    if (!mpv) return item;
    for (const auto& [name, value] : {std::pair{"vo", "libmpv"}, {"hwdec", "no"}, {"aid", "no"}, {"pause", "yes"},
                                      {"config", "no"}, {"terminal", "no"}, {"ytdl", "no"}, {"start", "10%"},
                                      {"image-display-duration", "inf"}, {"sid", "no"}})
        mpv_set_option_string(mpv, name, value);
    mpv_render_context* render = nullptr;
    mpv_render_param init[] = {{MPV_RENDER_PARAM_API_TYPE, const_cast<char*>(MPV_RENDER_API_TYPE_SW)},
                               {MPV_RENDER_PARAM_INVALID, nullptr}};
    if (mpv_initialize(mpv) >= 0 && mpv_render_context_create(&render, mpv, init) >= 0) {
        const QByteArray path = file.toUtf8();
        const char* command[] = {"loadfile", path.constData(), nullptr};
        mpv_command(mpv, command);

        QImage image(kWidth, kHeight, QImage::Format_RGBX8888);
        QElapsedTimer timer;
        timer.start();
        bool loaded = false, ended = false;
        while (!ended && item.failed && timer.elapsed() < kPatience) {
            const mpv_event* e = mpv_wait_event(mpv, 0.02);
            if (e->event_id == MPV_EVENT_PLAYBACK_RESTART) loaded = true;
            if (e->event_id == MPV_EVENT_END_FILE) ended = true;
            if (!loaded || !(mpv_render_context_update(render) & MPV_RENDER_UPDATE_FRAME)) continue;
            int size[] = {kWidth, kHeight};
            size_t stride = image.bytesPerLine();
            mpv_render_param params[] = {{MPV_RENDER_PARAM_SW_SIZE, size},
                                         {MPV_RENDER_PARAM_SW_FORMAT, const_cast<char*>("rgb0")},
                                         {MPV_RENDER_PARAM_SW_STRIDE, &stride},
                                         {MPV_RENDER_PARAM_SW_POINTER, image.bits()},
                                         {MPV_RENDER_PARAM_INVALID, nullptr}};
            if (mpv_render_context_render(render, params) < 0) break;
            item.failed = false;
            item.image = image.convertToFormat(QImage::Format_RGB888);
            double seconds = 0;
            if (mpv_get_property(mpv, "duration", MPV_FORMAT_DOUBLE, &seconds) >= 0) item.seconds = seconds;
        }
        *late = item.failed && !ended && timer.elapsed() >= kPatience;
    }
    if (render) mpv_render_context_free(render);
    mpv_terminate_destroy(mpv);
    return item;
}

QString cachePath(const QString& file) {
    const QFileInfo info(file);
    const QByteArray key = (file + '|' + QString::number(info.size()) + '|' +
                            QString::number(info.lastModified().toMSecsSinceEpoch()))
                               .toUtf8();
    const QString dir = qEnvironmentVariableIsSet("WALLPLAYER_PROFILE")
                            ? Settings::profileDir() + "/thumbs"
                            : qEnvironmentVariable("LOCALAPPDATA") + "/WallPlayer/thumbs";
    QDir().mkpath(dir);
    return dir + '/' + QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex() + ".png";
}
}  // namespace

Thumbnailer::Thumbnailer(QObject* parent) : QThread(parent) { start(QThread::LowPriority); }

Thumbnailer::~Thumbnailer() {
    {
        QMutexLocker lock(&mutex_);
        quit_ = true;
        condition_.wakeAll();
    }
    wait();
}

Thumbnailer::Item Thumbnailer::item(const QString& file) {
    QMutexLocker lock(&mutex_);
    const auto it = items_.constFind(file);
    if (it != items_.constEnd()) return *it;
    if (!queue_.contains(file)) {
        queue_ << file;
        condition_.wakeAll();
    }
    return {};
}

void Thumbnailer::run() {
    QHash<QString, int> tries;
    while (true) {
        QString file;
        {
            QMutexLocker lock(&mutex_);
            while (queue_.isEmpty() && !quit_) condition_.wait(&mutex_);
            if (quit_) return;
            file = queue_.takeFirst();
        }
        Item item;
        const QString cache = cachePath(file);
        QImage cached;
        if (cached.load(cache)) {
            item.image = cached;
            item.seconds = cached.text("seconds").toDouble();
        } else {
            bool late = false;
            item = QFileInfo::exists(file) ? grab(file, &late) : Item{{}, 0, true};
            if (late) {
                if (++tries[file] < 3) {  // again, after the others
                    QMutexLocker lock(&mutex_);
                    queue_ << file;
                    continue;
                }
                item.failed = false;  // without a picture, but not marked as broken
            }
            if (!item.image.isNull()) {
                QImage save = item.image;
                save.setText("seconds", QString::number(item.seconds));
                save.save(cache);
            }
        }
        {
            QMutexLocker lock(&mutex_);
            items_.insert(file, item);
        }
        emit done(file);
    }
}
