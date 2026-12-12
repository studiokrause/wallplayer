#include "render/RenderThread.h"

#include <QImage>

#include "media/MpvPlayer.h"

using Microsoft::WRL::ComPtr;

RenderThread::RenderThread(HWND window, std::array<MpvPlayer*, 2> players) : window_(window), players_(players) {}

RenderThread::~RenderThread() { shutdown(); }

void RenderThread::shutdown() {
    {
        QMutexLocker lock(&mutex_);
        quit_ = true;
        condition_.wakeAll();
    }
    wait();
}

void RenderThread::redraw() {
    QMutexLocker lock(&mutex_);
    pending_ = true;
    condition_.wakeAll();
}

void RenderThread::setActive(int index) {
    QMutexLocker lock(&mutex_);
    if (active_ != index) {
        active_ = index;
        ++stats_.switches;
    }
    pending_ = true;
    condition_.wakeAll();
}

void RenderThread::setParams(const render::ViewParams& params) {
    QMutexLocker lock(&mutex_);
    params_ = params;
    pending_ = true;
    condition_.wakeAll();
}

void RenderThread::setBlank(bool blank) {
    QMutexLocker lock(&mutex_);
    blank_ = blank;
    pending_ = true;
    condition_.wakeAll();
}

void RenderThread::setPreview(bool on) {
    QMutexLocker lock(&mutex_);
    previewOn_ = on;
    pending_ = true;
    condition_.wakeAll();
}

void RenderThread::requestGrab() {
    QMutexLocker lock(&mutex_);
    grab_ = true;
    pending_ = true;
    condition_.wakeAll();
}

FrameStats RenderThread::takeStats() {
    QMutexLocker lock(&mutex_);
    FrameStats s = stats_;
    s.videoMs = videoCount_ ? videoSumMs_ / videoCount_ : 0;
    s.presentMs = presentCount_ ? presentSumMs_ / presentCount_ : 0;
    return s;
}

bool RenderThread::createDevice(QString* error) {
    const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, nullptr, 0, D3D11_SDK_VERSION,
                                 &device_, nullptr, &context_))) {
        *error = QStringLiteral("Cannot create a Direct3D 11 device");
        return false;
    }
    ComPtr<IDXGIDevice1> dxgi;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIFactory2> factory;
    if (FAILED(device_.As(&dxgi)) || FAILED(dxgi->GetAdapter(&adapter)) ||
        FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) {
        *error = QStringLiteral("Cannot reach DXGI");
        return false;
    }
    dxgi->SetMaximumFrameLatency(1);

    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    if (FAILED(factory->CreateSwapChainForHwnd(device_.Get(), window_, &desc, nullptr, nullptr, &swapChain_))) {
        *error = QStringLiteral("Cannot create the swap chain");
        return false;
    }
    factory->MakeWindowAssociation(window_, DXGI_MWA_NO_ALT_ENTER);
    return true;
}

// Keeps the back buffers the size of the window. False while there is nothing to draw on.
bool RenderThread::resizeOutput() {
    RECT rect{};
    GetClientRect(window_, &rect);
    const QSize size(rect.right - rect.left, rect.bottom - rect.top);
    if (size.isEmpty()) return false;
    if (size == outputSize_ && target_) return true;

    target_.Reset();
    context_->ClearState();
    ComPtr<ID3D11Texture2D> buffer;
    if (FAILED(swapChain_->ResizeBuffers(0, size.width(), size.height(), DXGI_FORMAT_UNKNOWN, 0)) ||
        FAILED(swapChain_->GetBuffer(0, IID_PPV_ARGS(&buffer))) ||
        FAILED(device_->CreateRenderTargetView(buffer.Get(), nullptr, &target_)))
        return false;
    outputSize_ = size;
    return true;
}

// Returns true when the player delivered a new frame.
bool RenderThread::renderSource(int index) {
    Source& s = sources_[index];
    if (!(mpv_render_context_update(s.context) & MPV_RENDER_UPDATE_FRAME)) return false;

    const QSize size(players_[index]->videoWidth(), players_[index]->videoHeight());
    if (!size.isEmpty() && s.size != size) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = size.width();
        desc.Height = size.height();
        desc.MipLevels = desc.ArraySize = 1;
        // 10 bits: enough for the colour controls and half the bandwidth of 16 bit float,
        // which an integrated GPU cannot sustain at 4K60.
        desc.Format = DXGI_FORMAT_R10G10B10A2_UNORM;
        desc.SampleDesc.Count = 1;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        s.view.Reset();
        s.texture.Reset();
        s.hasFrame = false;
        s.size = {};
        if (SUCCEEDED(device_->CreateTexture2D(&desc, nullptr, &s.texture)) &&
            SUCCEEDED(device_->CreateShaderResourceView(s.texture.Get(), nullptr, &s.view)))
            s.size = size;
    }
    if (size.isEmpty() || s.size.isEmpty()) {
        // Nothing to show yet, but the frame still has to be consumed or playback stalls.
        int skip = 1;
        mpv_render_param params[] = {{MPV_RENDER_PARAM_SKIP_RENDERING, &skip}, {MPV_RENDER_PARAM_INVALID, nullptr}};
        mpv_render_context_render(s.context, params);
        return false;
    }
    mpv_d3d11_fbo fbo{s.texture.Get()};
    int block = 0;  // this thread must not sleep: both players share it
    mpv_render_param params[] = {{MPV_RENDER_PARAM_D3D11_FBO, &fbo},
                                 {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &block},
                                 {MPV_RENDER_PARAM_INVALID, nullptr}};
    const qint64 start = clock_.nsecsElapsed();
    mpv_render_context_render(s.context, params);
    {
        QMutexLocker lock(&mutex_);
        videoSumMs_ += (clock_.nsecsElapsed() - start) / 1e6;
        ++videoCount_;
    }
    s.hasFrame = true;
    return true;
}

QImage RenderThread::readBack(ID3D11Texture2D* texture) {
    ComPtr<ID3D11Texture2D> staging;
    D3D11_TEXTURE2D_DESC desc{};
    texture->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;
    if (FAILED(device_->CreateTexture2D(&desc, nullptr, &staging))) return {};
    context_->CopyResource(staging.Get(), texture);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context_->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return {};
    const QImage image = QImage(static_cast<const uchar*>(mapped.pData), desc.Width, desc.Height, mapped.RowPitch,
                                QImage::Format_RGB32)
                             .copy();
    context_->Unmap(staging.Get(), 0);
    return image;
}

// The same picture once more into a small texture, for the control panel.
void RenderThread::drawPreview(render::Warp& warp, const Source& source, ID3D11ShaderResourceView* view,
                               const render::ViewParams& params) {
    const QSize size(640, std::max(1, 640 * outputSize_.height() / outputSize_.width()));
    D3D11_TEXTURE2D_DESC desc{};
    if (previewTexture_) previewTexture_->GetDesc(&desc);
    if (!previewTexture_ || int(desc.Height) != size.height()) {
        desc = {};
        desc.Width = size.width();
        desc.Height = size.height();
        desc.MipLevels = desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET;
        previewTarget_.Reset();
        previewTexture_.Reset();
        if (FAILED(device_->CreateTexture2D(&desc, nullptr, &previewTexture_)) ||
            FAILED(device_->CreateRenderTargetView(previewTexture_.Get(), nullptr, &previewTarget_)))
            return;
    }
    warp.draw(context_.Get(), previewTarget_.Get(), view, source.size, size, params);
    emit preview(readBack(previewTexture_.Get()));
}

void RenderThread::run() {
    QString error;
    render::Warp warp;
    if (!createDevice(&error) || !warp.init(device_.Get(), &error)) {
        emit failed(error);
        return;
    }
    for (int i = 0; i < 2; ++i) {
        mpv_d3d11_init_params d3d{device_.Get()};
        int advanced = 1;
        mpv_render_param params[] = {{MPV_RENDER_PARAM_API_TYPE, const_cast<char*>(MPV_RENDER_API_TYPE_D3D11)},
                                     {MPV_RENDER_PARAM_D3D11_INIT_PARAMS, &d3d},
                                     {MPV_RENDER_PARAM_ADVANCED_CONTROL, &advanced},
                                     // Much cheaper than gpu-next on integrated graphics (4K60 drops frames there).
                                     {MPV_RENDER_PARAM_RENDERER, const_cast<char*>(MPV_RENDER_RENDERER_GPU)},
                                     {MPV_RENDER_PARAM_INVALID, nullptr}};
        if (mpv_render_context_create(&sources_[i].context, players_[i]->handle(), params) < 0) {
            emit failed(QStringLiteral("Cannot create the mpv render context"));
            return;
        }
        mpv_render_context_set_update_callback(
            sources_[i].context, [](void* self) { static_cast<RenderThread*>(self)->redraw(); }, this);
    }
    clock_.start();
    emit ready();

    while (true) {
        int active;
        bool changed;
        render::ViewParams params;
        bool grab, blank, previewOn;
        {
            QMutexLocker lock(&mutex_);
            if (!pending_ && !quit_) condition_.wait(&mutex_, 50);
            if (quit_) break;
            changed = pending_;
            pending_ = false;
            active = active_;
            params = params_;
            grab = std::exchange(grab_, false);
            blank = blank_;
            previewOn = previewOn_;
        }

        const std::array<bool, 2> fresh{renderSource(0), renderSource(1)};
        const bool switched = active != shownActive_;
        // A frame of the hidden player alone does not need a new output frame.
        const bool previewDue = previewOn && clock_.nsecsElapsed() - lastPreviewNs_ > 66'000'000;
        if (!changed && !fresh[active] && !previewDue) continue;
        if (!resizeOutput()) continue;

        const Source& s = sources_[active];
        const qint64 presentStart = clock_.nsecsElapsed();
        ID3D11ShaderResourceView* view = s.hasFrame && !blank ? s.view.Get() : nullptr;
        if (previewDue) {
            lastPreviewNs_ = clock_.nsecsElapsed();
            drawPreview(warp, s, view, params);
            if (!changed && !fresh[active]) continue;
        }
        warp.draw(context_.Get(), target_.Get(), view, s.size, outputSize_, params);
        if (grab) {
            ComPtr<ID3D11Texture2D> buffer;
            if (SUCCEEDED(swapChain_->GetBuffer(0, IID_PPV_ARGS(&buffer)))) emit grabbed(readBack(buffer.Get()));
        }
        swapChain_->Present(1, 0);
        {
            QMutexLocker lock(&mutex_);
            presentSumMs_ += (clock_.nsecsElapsed() - presentStart) / 1e6;
            ++presentCount_;
        }
        for (const Source& src : sources_) mpv_render_context_report_swap(src.context);

        if (fresh[active] || switched) {
            QMutexLocker lock(&mutex_);
            const qint64 now = clock_.nsecsElapsed();
            if (lastFrameNs_ >= 0) {
                const double gap = (now - lastFrameNs_) / 1e6;
                if (gap > 60) qInfo("late frame: %.0f ms at %.2f s%s", gap, now / 1e9, switched ? " (switch)" : "");
                if (switched)
                    stats_.maxSwitchGapMs = std::max(stats_.maxSwitchGapMs, gap);
                else if (stats_.shown > 30)  // ignore the start-up
                    stats_.maxGapMs = std::max(stats_.maxGapMs, gap);
            }
            lastFrameNs_ = now;
            ++stats_.shown;
            shownActive_ = active;
        }
    }

    for (Source& s : sources_) {
        if (s.context) mpv_render_context_free(s.context);
        s = {};
    }
}
