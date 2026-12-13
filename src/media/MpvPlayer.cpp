#include "media/MpvPlayer.h"

#include <QDebug>
#include <QMetaObject>
#include <cstring>
#include <vector>

MpvPlayer::MpvPlayer(const QString& hwdec, const QStringList& extra, QObject* parent) : QObject(parent), mpv_(mpv_create()) {
    if (!mpv_) qFatal("mpv_create failed");
    const std::pair<const char*, QByteArray> options[] = {
        // Cheap scaling and no debanding: the picture is scaled once, by our own shader.
        {"profile", "fast"},
        {"vo", "libmpv"},
        {"hwdec", hwdec.toUtf8()},
        {"keep-open", "yes"},
        // The render thread does not wait for frame times, so mpv must not hand frames out early.
        {"video-timing-offset", "0"},
        {"image-display-duration", "10"},
        {"idle", "yes"},
        {"config", "no"},
        {"terminal", "no"},
        {"ytdl", "no"},
        {"osc", "no"},
        {"input-default-bindings", "no"},
    };
    for (const auto& [name, value] : options) mpv_set_option_string(mpv_, name, value.constData());
    for (const QString& option : extra)
        mpv_set_option_string(mpv_, option.section('=', 0, 0).toUtf8().constData(),
                              option.section('=', 1).toUtf8().constData());
    if (mpv_initialize(mpv_) < 0) qFatal("mpv_initialize failed");

    mpv_observe_property(mpv_, 0, "eof-reached", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv_, 0, "video-params/dw", MPV_FORMAT_INT64);
    mpv_observe_property(mpv_, 0, "video-params/dh", MPV_FORMAT_INT64);
    mpv_observe_property(mpv_, 0, "video-params/rotate", MPV_FORMAT_INT64);
    mpv_observe_property(mpv_, 0, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv_, 0, "duration", MPV_FORMAT_DOUBLE);
    mpv_request_log_messages(mpv_, "error");
    mpv_set_wakeup_callback(
        mpv_,
        [](void* self) {
            QMetaObject::invokeMethod(static_cast<MpvPlayer*>(self), [self] { static_cast<MpvPlayer*>(self)->drainEvents(); },
                                      Qt::QueuedConnection);
        },
        this);
}

MpvPlayer::~MpvPlayer() {
    mpv_set_wakeup_callback(mpv_, nullptr, nullptr);
    mpv_terminate_destroy(mpv_);
}

void MpvPlayer::command(std::initializer_list<QByteArray> args) {
    std::vector<const char*> argv;
    for (const QByteArray& a : args) argv.push_back(a.constData());
    argv.push_back(nullptr);
    mpv_command_async(mpv_, 0, argv.data());
}

void MpvPlayer::setFlag(const char* name, bool value) {
    int flag = value;
    mpv_set_property_async(mpv_, 0, name, MPV_FORMAT_FLAG, &flag);
}

void MpvPlayer::setRange(double in, double out) {
    const auto set = [this](const char* name, double seconds) {
        const QByteArray value = seconds > 0 ? QByteArray::number(seconds, 'f', 3) : QByteArray("none");
        const char* text = value.constData();
        mpv_set_property_async(mpv_, 0, name, MPV_FORMAT_STRING, &text);
    };
    set("start", in);
    set("end", out);
}

void MpvPlayer::load(const QString& path, bool paused, double in, double out) {
    ready_ = false;
    setFlag("pause", paused);
    setRange(in, out);
    if (path == path_) {
        // Already open (a looping file): rewinding keeps the video output, reopening would stall
        // the render thread for over 100 ms with 4K pictures.
        command({"seek", QByteArray::number(in, 'f', 3), "absolute+exact"});
        return;
    }
    path_ = path;
    ++loads_;
    command({"loadfile", path.toUtf8(), "replace"});
}

void MpvPlayer::setPaused(bool paused) { setFlag("pause", paused); }
void MpvPlayer::setMuted(bool muted) { setFlag("mute", muted); }

void MpvPlayer::setVolume(int percent) {
    double value = percent;
    mpv_set_property_async(mpv_, 0, "volume", MPV_FORMAT_DOUBLE, &value);
}

void MpvPlayer::setPictureSeconds(int seconds) {
    command({"set", "image-display-duration", QByteArray::number(seconds)});
}

void MpvPlayer::seekBy(double seconds) { command({"seek", QByteArray::number(seconds), "relative+exact"}); }
void MpvPlayer::seekTo(double seconds) { command({"seek", QByteArray::number(seconds), "absolute+exact"}); }

void MpvPlayer::stop() {
    position_ = duration_ = 0;
    ready_ = false;
    path_.clear();
    command({"stop"});
}

QString MpvPlayer::property(const char* name) const {
    char* value = mpv_get_property_string(mpv_, name);
    const QString result = QString::fromUtf8(value);
    mpv_free(value);
    return result;
}

void MpvPlayer::drainEvents() {
    while (true) {
        const mpv_event* e = mpv_wait_event(mpv_, 0);
        if (e->event_id == MPV_EVENT_NONE) break;
        switch (e->event_id) {
        case MPV_EVENT_START_FILE: ++started_; break;
        case MPV_EVENT_PLAYBACK_RESTART:
            // Events of a file that has already been replaced must not mark the new one ready.
            if (started_ == loads_ && !ready_) {
                ready_ = true;
                emit readyChanged();
            }
            break;
        case MPV_EVENT_END_FILE: {
            const auto* end = static_cast<mpv_event_end_file*>(e->data);
            if (end->reason == MPV_END_FILE_REASON_ERROR && started_ == loads_) {
                path_.clear();
                emit failed();
            }
            break;
        }
        case MPV_EVENT_LOG_MESSAGE: {
            const auto* log = static_cast<mpv_event_log_message*>(e->data);
            qWarning("mpv [%s] %s", log->prefix, QByteArray(log->text).trimmed().constData());
            break;
        }
        case MPV_EVENT_PROPERTY_CHANGE: {
            const auto* prop = static_cast<mpv_event_property*>(e->data);
            if (!prop->data) break;
            if (!std::strcmp(prop->name, "eof-reached")) {
                if (*static_cast<int*>(prop->data) && ready_) emit endReached();
                break;
            }
            if (prop->format == MPV_FORMAT_DOUBLE) {
                (std::strcmp(prop->name, "duration") ? position_ : duration_) = *static_cast<double*>(prop->data);
                emit positionChanged();
                break;
            }
            const int64_t value = *static_cast<int64_t*>(prop->data);
            if (!std::strcmp(prop->name, "video-params/dw")) dw_ = value;
            else if (!std::strcmp(prop->name, "video-params/dh")) dh_ = value;
            else rotate_ = value;
            // The render API applies the file's own rotation, so the picture may be turned.
            const bool turned = rotate_ % 180 != 0;
            width_ = static_cast<int>(turned ? dh_ : dw_);
            height_ = static_cast<int>(turned ? dw_ : dh_);
            break;
        }
        default: break;
        }
    }
}
