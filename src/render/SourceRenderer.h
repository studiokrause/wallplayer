#pragma once
#include <QMutex>
#include <QSize>
#include <QString>
#include <QThread>
#include <QWaitCondition>
#include <array>
#include <d3d11.h>
#include <dxgi.h>
#include <functional>
#include <mpv/render_d3d11.h>
#include <wrl/client.h>

class MpvPlayer;

namespace render {

// The newest frame of one player, ready to be opened on another device.
struct SourceFrame {
    HANDLE handle = nullptr;  // shared texture with a keyed mutex (key 0), nullptr before the first frame
    QSize size;
    qint64 number = 0;        // grows with every frame
};

// Draws one player with its own Direct3D device on its own thread. The decoder shares that device,
// so a player that is busy opening or seeking a file cannot hold up the output window.
class SourceRenderer : public QThread {
public:
    // adapter: the one the output window uses. frameReady is called from this thread.
    SourceRenderer(MpvPlayer* player, IDXGIAdapter* adapter, std::function<void()> frameReady);
    ~SourceRenderer() override;

    bool create(QString* error);  // starts the thread and waits for the render context
    void shutdown();

    // The newest frame; its texture is not written to again until the next call.
    SourceFrame take();
    double videoMs();  // average time of one mpv render call

protected:
    void run() override;

private:
    struct Buffer {
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        Microsoft::WRL::ComPtr<IDXGIKeyedMutex> lock;
        HANDLE handle = nullptr;
        QSize size;
    };
    static constexpr int bufferCount = 3;  // one shown, one newest, one being drawn

    bool createContext();
    void draw();
    bool prepare(Buffer& buffer, QSize size);

    MpvPlayer* player_;
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter_;
    std::function<void()> frameReady_;
    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    mpv_render_context* context_ = nullptr;
    std::array<Buffer, bufferCount> buffers_;

    QMutex mutex_;
    QWaitCondition condition_, created_;
    bool quit_ = false, pending_ = false, done_ = false;
    QString error_;
    int newest_ = -1, taken_ = -1;
    qint64 number_ = 0;
    double videoSumMs_ = 0;
    qint64 videoCount_ = 0;
};

}  // namespace render
