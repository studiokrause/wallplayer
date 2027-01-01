#include "render/RenderThread.h"

#include <QImage>
#include <QTime>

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

void RenderThread::setMasks(std::shared_ptr<const mask::Bitmap> masks) {
    QMutexLocker lock(&mutex_);
    masks_ = std::move(masks);
    masksChanged_ = pending_ = true;
    condition_.wakeAll();
}

void RenderThread::updateMasks() {
    std::shared_ptr<const mask::Bitmap> bitmap;
    {
        QMutexLocker lock(&mutex_);
        if (!masksChanged_) return;
        masksChanged_ = false;
        bitmap = masks_;
    }
    maskView_.Reset();
    if (!bitmap || bitmap->size.isEmpty()) return;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = bitmap->size.width();
    desc.Height = bitmap->size.height();
    desc.MipLevels = desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    const D3D11_SUBRESOURCE_DATA data{bitmap->pixels.constData(), UINT(bitmap->size.width() * 2), 0};
    ComPtr<ID3D11Texture2D> texture;
    if (SUCCEEDED(device_->CreateTexture2D(&desc, &data, &texture)))
        device_->CreateShaderResourceView(texture.Get(), nullptr, &maskView_);
    maskOutside_ = bitmap->outside;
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

void RenderThread::setPreview(bool on, int reason) {
    QMutexLocker lock(&mutex_);
    previewReasons_ = on ? previewReasons_ | (1 << reason) : previewReasons_ & ~(1 << reason);
    previewOn_ = previewReasons_ != 0;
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
    s.videoMs = videoMs_;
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
    ComPtr<IDXGIFactory2> factory;
    if (FAILED(device_.As(&dxgi)) || FAILED(dxgi->GetAdapter(&adapter_)) ||
        FAILED(adapter_->GetParent(IID_PPV_ARGS(&factory)))) {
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

// A player finished a frame: wake the output loop, which decides whether it is visible.
void RenderThread::frameReady() {
    QMutexLocker lock(&mutex_);
    frame_ = true;
    condition_.wakeAll();
}

// Takes the player's newest frame over to the output device. True when it is a new one.
bool RenderThread::update(Source& s) {
    const render::SourceFrame frame = s.renderer->take();
    if (!frame.handle || frame.number == s.number) return false;
    if (frame.handle != s.handle) {
        s.view.Reset();
        s.lock.Reset();
        s.texture.Reset();
        s.handle = nullptr;
        if (FAILED(device_->OpenSharedResource(frame.handle, IID_PPV_ARGS(&s.texture))) || FAILED(s.texture.As(&s.lock)) ||
            FAILED(device_->CreateShaderResourceView(s.texture.Get(), nullptr, &s.view)))
            return false;
        s.handle = frame.handle;
    }
    s.size = frame.size;
    s.number = frame.number;
    const double ms = s.renderer->videoMs();
    QMutexLocker lock(&mutex_);
    videoMs_ = ms;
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
void RenderThread::drawPreview(render::Warp& warp, QSize videoSize, ID3D11ShaderResourceView* view,
                               render::ViewParams params) {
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
    if (params.testCard != render::TestCard::None) view = testCard(true, videoSize, size, videoSize, params);
    warp.draw(context_.Get(), previewTarget_.Get(), view, videoSize, size, params, maskView_.Get());
    emit preview(readBack(previewTexture_.Get()));
}

ID3D11ShaderResourceView* RenderThread::testCard(bool forPreview, QSize video, QSize screen, QSize& size,
                                                 render::ViewParams& params) {
    geom::Geometry& g = params.geometry;
    // Without a picture the card fills the screen.
    const auto fitted = [&g, video](QSize into) {
        if (g.rotation % 180) into.transpose();
        QSizeF area = video.isEmpty() ? QSizeF(into)
                                      : QSizeF(video.width() * (1 - g.cropLeft - g.cropRight),
                                               video.height() * (1 - g.cropTop - g.cropBottom));
        area.scale(into, Qt::KeepAspectRatio);
        return area.toSize().expandedTo({16, 16});
    };
    const QSize wanted = fitted(screen), real = fitted(outputSize_);
    Card& card = cards_[forPreview];
    if (!card.view || card.kind != params.testCard || card.size != wanted || card.real != real || card.clock != cardTime_) {
        card = {};
        const QImage image = render::drawTestCard(params.testCard, wanted, real, cardTime_);
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = wanted.width();
        desc.Height = wanted.height();
        desc.MipLevels = desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        const D3D11_SUBRESOURCE_DATA data{image.constBits(), UINT(image.bytesPerLine()), 0};
        ComPtr<ID3D11Texture2D> texture;
        if (FAILED(device_->CreateTexture2D(&desc, &data, &texture)) ||
            FAILED(device_->CreateShaderResourceView(texture.Get(), nullptr, &card.view)))
            return nullptr;
        card.kind = params.testCard;
        card.size = wanted;
        card.real = real;
        card.clock = cardTime_;
    }
    size = wanted;
    g.cropLeft = g.cropRight = g.cropTop = g.cropBottom = 0;  // the card already has the size of what is left
    return card.view.Get();
}

void RenderThread::run() {
    QString error;
    render::Warp warp;
    if (!createDevice(&error) || !warp.init(device_.Get(), &error)) {
        emit failed(error);
        return;
    }
    for (int i = 0; i < 2; ++i) {
        sources_[i].renderer =
            std::make_unique<render::SourceRenderer>(players_[i], adapter_.Get(), [this] { frameReady(); });
        if (!sources_[i].renderer->create(&error)) {
            emit failed(error);
            return;
        }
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
            // A fade needs every output frame; Present keeps the pace.
            if (!pending_ && !frame_ && !quit_ && light_ == (params_.blackout ? 0.f : 1.f)) {
                condition_.wait(&mutex_, 50);
                lastLightNs_ = clock_.nsecsElapsed();
            }
            frame_ = false;
            if (quit_) break;
            changed = pending_;
            pending_ = false;
            active = active_;
            params = params_;
            grab = std::exchange(grab_, false);
            blank = blank_;
            previewOn = previewOn_;
        }

        const std::array<bool, 2> fresh{update(sources_[0]), update(sources_[1])};
        const bool switched = active != shownActive_;
        // A frame of the hidden player alone does not need a new output frame.
        const bool previewDue = previewOn && clock_.nsecsElapsed() - lastPreviewNs_ > 66'000'000;
        // The clock of the test card: a new output frame every second.
        const QString clock = params.testCard == render::TestCard::Colour ? QTime::currentTime().toString("HH:mm:ss") : QString();
        if (clock != cardTime_) {
            cardTime_ = clock;
            changed = true;
        }
        const float light = params.blackout ? 0.f : 1.f;
        if (light_ != light) {
            constexpr double fadeNs = 500e6;
            const qint64 now = clock_.nsecsElapsed();
            const float step = float(std::min<qint64>(now - lastLightNs_, 40'000'000) / fadeNs);
            lastLightNs_ = now;
            light_ = light > light_ ? std::min(light, light_ + step) : std::max(light, light_ - step);
            changed = true;
        }
        params.light = light_ * light_;  // even to the eye
        if (changed) updateMasks();
        params.maskOutside = maskOutside_;
        if (!maskView_) params.maskMode = 0;
        if (!changed && !fresh[active] && !previewDue) continue;
        if (!resizeOutput()) {
            if (light_ != light) msleep(20);
            continue;
        }

        const Source& s = sources_[active];
        const qint64 presentStart = clock_.nsecsElapsed();
        // The renderer of this player must not write into the texture while it is read.
        const bool locked = s.lock && s.lock->AcquireSync(0, 100) == S_OK;
        ID3D11ShaderResourceView* view = locked && !blank ? s.view.Get() : nullptr;
        QSize size = view ? s.size : QSize();
        const auto unlock = [&s, locked] {
            if (locked) s.lock->ReleaseSync(0);
        };
        if (previewDue) {
            lastPreviewNs_ = clock_.nsecsElapsed();
            drawPreview(warp, size, view, params);
            if (!changed && !fresh[active]) {
                unlock();
                continue;
            }
        }
        if (params.testCard != render::TestCard::None) view = testCard(false, size, outputSize_, size, params);
        warp.draw(context_.Get(), target_.Get(), view, size, outputSize_, params, maskView_.Get());
        unlock();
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

    for (Source& s : sources_) s = {};  // stops the threads and frees their render contexts
}
