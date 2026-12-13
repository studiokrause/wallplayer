#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
#include <atomic>
#include <mpv/client.h>

// One libmpv instance. All methods are asynchronous and safe to call from the GUI thread;
// the render context belongs to RenderThread.
class MpvPlayer : public QObject {
    Q_OBJECT
public:
    // extra: additional "name=value" mpv options (used by the measurements).
    MpvPlayer(const QString& hwdec, const QStringList& extra = {}, QObject* parent = nullptr);
    ~MpvPlayer() override;

    mpv_handle* handle() const { return mpv_; }

    void load(const QString& path, bool paused, double in = 0, double out = 0);
    void setRange(double in, double out);  // out = 0: to the end of the file
    void setPaused(bool paused);
    void stop();
    void setMuted(bool muted);
    void setPictureSeconds(int seconds);
    void setVolume(int percent);
    void seekBy(double seconds);
    void seekTo(double seconds);
    double position() const { return position_; }
    double duration() const { return duration_; }
    bool ready() const { return ready_; }  // first frame of the loaded file is available

    // Displayed size of the video in pixels, 0 until known. Read by the render thread.
    int videoWidth() const { return width_; }
    int videoHeight() const { return height_; }

    QString property(const char* name) const;

signals:
    void readyChanged();
    void positionChanged();
    void endReached();
    void failed();

private:
    void drainEvents();
    void command(std::initializer_list<QByteArray> args);
    void setFlag(const char* name, bool value);

    mpv_handle* mpv_ = nullptr;
    bool ready_ = false;
    QString path_;  // file that is open now, empty after stop or an error
    uint64_t loads_ = 0, started_ = 0;
    int64_t dw_ = 0, dh_ = 0, rotate_ = 0;
    double position_ = 0, duration_ = 0;
    std::atomic<int> width_{0}, height_{0};
};
