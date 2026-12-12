#pragma once
#include <QElapsedTimer>
#include <QImage>
#include <QMutex>
#include <QThread>
#include <QWaitCondition>
#include <array>
#include <atomic>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <mpv/render_d3d11.h>
#include <wrl/client.h>

#include "render/Warp.h"

class MpvPlayer;

struct FrameStats {
    qint64 shown = 0;           // new video frames put on screen
    double maxGapMs = 0;        // longest wait between two of them while playing
    int switches = 0;           // changes of the active player
    double maxSwitchGapMs = 0;  // longest wait across a change
    double videoMs = 0;         // average time of one mpv render call
    double presentMs = 0;       // average time of drawing and presenting one output frame
};

// Renders both players into textures with Direct3D 11 and the active one onto the output window.
// The GUI thread never touches the device, so menus and panels cannot stall playback.
class RenderThread : public QThread {
    Q_OBJECT
public:
    RenderThread(HWND window, std::array<MpvPlayer*, 2> players);
    ~RenderThread() override;

    void shutdown();

    void setActive(int index);  // show this player's picture
    void setParams(const render::ViewParams& params);
    void redraw();              // the window was exposed or resized
    void setBlank(bool blank);  // black output (stopped)
    void setPreview(bool on);   // send a small copy of the output about 15 times a second
    void requestGrab();  // the next output frame is sent with grabbed()
    FrameStats takeStats();

signals:
    void ready();  // render contexts exist, files can be loaded
    void grabbed(const QImage& image);
    void preview(const QImage& image);
    void failed(const QString& message);

protected:
    void run() override;

private:
    struct Source {
        mpv_render_context* context = nullptr;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
        QSize size;
        bool hasFrame = false;
    };

    bool createDevice(QString* error);
    QImage readBack(ID3D11Texture2D* texture);
    void drawPreview(render::Warp& warp, const Source& source, ID3D11ShaderResourceView* view,
                     const render::ViewParams& params);
    bool resizeOutput();
    bool renderSource(int index);

    HWND window_;
    std::array<MpvPlayer*, 2> players_;
    std::array<Source, 2> sources_;
    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> previewTexture_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> previewTarget_;
    qint64 lastPreviewNs_ = 0;
    QSize outputSize_;

    QMutex mutex_;
    QWaitCondition condition_;
    bool quit_ = false, pending_ = false, blank_ = false, previewOn_ = false, grab_ = false;
    int active_ = 0;
    render::ViewParams params_;

    FrameStats stats_;
    double videoSumMs_ = 0, presentSumMs_ = 0;
    qint64 videoCount_ = 0, presentCount_ = 0;
    QElapsedTimer clock_;
    qint64 lastFrameNs_ = -1;
    int shownActive_ = 0;
};
