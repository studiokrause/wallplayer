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
#include <memory>
#include <wrl/client.h>

#include "core/Masks.h"
#include "render/SourceRenderer.h"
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

// Puts the active player's frames onto the output window with Direct3D 11; each player is drawn
// into textures by its own SourceRenderer.
// The GUI thread never touches the device, so menus and panels cannot stall playback.
class RenderThread : public QThread {
    Q_OBJECT
public:
    RenderThread(HWND window, std::array<MpvPlayer*, 2> players);
    ~RenderThread() override;

    void shutdown();

    void setActive(int index);  // show this player's picture
    void setParams(const render::ViewParams& params);
    void setMasks(std::shared_ptr<const mask::Bitmap> masks);  // null: none
    void redraw();              // the window was exposed or resized
    void setBlank(bool blank);  // black output (stopped)
    // Send a small copy of the output about 15 times a second, while anyone wants it: 0 the panel, 1 the masks.
    void setPreview(bool on, int reason = 0);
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
    // A player's renderer and its newest frame as seen by the output device.
    struct Source {
        std::unique_ptr<render::SourceRenderer> renderer;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
        Microsoft::WRL::ComPtr<IDXGIKeyedMutex> lock;
        HANDLE handle = nullptr;
        QSize size;
        qint64 number = 0;
    };

    bool createDevice(QString* error);
    QImage readBack(ID3D11Texture2D* texture);
    void drawPreview(render::Warp& warp, QSize size, ID3D11ShaderResourceView* view, render::ViewParams params);
    // Puts the test card in the place of the picture: the same area, so it shows where the picture lands.
    // The output and the preview keep a card each, drawn for their pixels: thin lines survive. Null = failed.
    ID3D11ShaderResourceView* testCard(bool forPreview, QSize video, QSize screen, QSize& size, render::ViewParams& params);
    bool resizeOutput();
    void updateMasks();  // the newest bitmap into a texture
    bool update(Source& source);
    void frameReady();

    HWND window_;
    std::array<MpvPlayer*, 2> players_;
    std::array<Source, 2> sources_;
    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> previewTexture_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> previewTarget_;
    qint64 lastPreviewNs_ = 0;
    struct Card {
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
        render::TestCard kind = render::TestCard::None;
        QSize size, real;
        QString clock;
    };
    std::array<Card, 2> cards_;  // of the output, of the preview
    QString cardTime_;  // on the test card, empty while it is not shown
    float light_ = 1;  // of the output: 0 = blackout
    qint64 lastLightNs_ = 0;
    QSize outputSize_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> maskView_;
    float maskOutside_ = 1;

    QMutex mutex_;
    QWaitCondition condition_;
    bool quit_ = false, pending_ = false, blank_ = false, previewOn_ = false, grab_ = false, frame_ = false;
    int active_ = 0, previewReasons_ = 0;
    render::ViewParams params_;
    std::shared_ptr<const mask::Bitmap> masks_;
    bool masksChanged_ = false;

    FrameStats stats_;
    double videoMs_ = 0, presentSumMs_ = 0;
    qint64 presentCount_ = 0;
    QElapsedTimer clock_;
    qint64 lastFrameNs_ = -1;
    int shownActive_ = 0;
};
