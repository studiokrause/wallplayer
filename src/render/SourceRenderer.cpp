#include "render/SourceRenderer.h"

#include <QElapsedTimer>

#include "media/MpvPlayer.h"

using Microsoft::WRL::ComPtr;

namespace render {

SourceRenderer::SourceRenderer(MpvPlayer* player, IDXGIAdapter* adapter, std::function<void()> frameReady)
    : player_(player), adapter_(adapter), frameReady_(std::move(frameReady)) {}

SourceRenderer::~SourceRenderer() { shutdown(); }

bool SourceRenderer::create(QString* error) {
    start(QThread::HighPriority);
    QMutexLocker lock(&mutex_);
    while (!done_) created_.wait(&mutex_);
    *error = error_;
    return error_.isEmpty();
}

void SourceRenderer::shutdown() {
    {
        QMutexLocker lock(&mutex_);
        quit_ = true;
        condition_.wakeAll();
    }
    wait();
}

SourceFrame SourceRenderer::take() {
    QMutexLocker lock(&mutex_);
    taken_ = newest_;
    if (taken_ < 0) return {};
    return {buffers_[taken_].handle, buffers_[taken_].size, number_};
}

double SourceRenderer::videoMs() {
    QMutexLocker lock(&mutex_);
    return videoCount_ ? videoSumMs_ / videoCount_ : 0;
}

bool SourceRenderer::createContext() {
    const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT;
    if (FAILED(D3D11CreateDevice(adapter_.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, flags, nullptr, 0,
                                 D3D11_SDK_VERSION, &device_, nullptr, nullptr))) {
        error_ = QStringLiteral("Cannot create a Direct3D 11 device");
        return false;
    }
    mpv_d3d11_init_params d3d{device_.Get()};
    int advanced = 1;
    mpv_render_param params[] = {{MPV_RENDER_PARAM_API_TYPE, const_cast<char*>(MPV_RENDER_API_TYPE_D3D11)},
                                 {MPV_RENDER_PARAM_D3D11_INIT_PARAMS, &d3d},
                                 {MPV_RENDER_PARAM_ADVANCED_CONTROL, &advanced},
                                 // Much cheaper than gpu-next on integrated graphics (4K60 drops frames there).
                                 {MPV_RENDER_PARAM_RENDERER, const_cast<char*>(MPV_RENDER_RENDERER_GPU)},
                                 {MPV_RENDER_PARAM_INVALID, nullptr}};
    if (mpv_render_context_create(&context_, player_->handle(), params) < 0) {
        error_ = QStringLiteral("Cannot create the mpv render context");
        return false;
    }
    mpv_render_context_set_update_callback(
        context_,
        [](void* self) {
            auto* source = static_cast<SourceRenderer*>(self);
            QMutexLocker lock(&source->mutex_);
            source->pending_ = true;
            source->condition_.wakeAll();
        },
        this);
    return true;
}

bool SourceRenderer::prepare(Buffer& buffer, QSize size) {
    if (buffer.texture && buffer.size == size) return true;
    buffer = {};
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = size.width();
    desc.Height = size.height();
    desc.MipLevels = desc.ArraySize = 1;
    // 10 bits: enough for the colour controls and half the bandwidth of 16 bit float,
    // which an integrated GPU cannot sustain at 4K60.
    desc.Format = DXGI_FORMAT_R10G10B10A2_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    desc.MiscFlags = D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX;
    ComPtr<IDXGIResource> resource;
    if (FAILED(device_->CreateTexture2D(&desc, nullptr, &buffer.texture)) || FAILED(buffer.texture.As(&buffer.lock)) ||
        FAILED(buffer.texture.As(&resource)) || FAILED(resource->GetSharedHandle(&buffer.handle))) {
        buffer = {};
        return false;
    }
    buffer.size = size;
    return true;
}

void SourceRenderer::draw() {
    if (!(mpv_render_context_update(context_) & MPV_RENDER_UPDATE_FRAME)) return;

    int index = 0;
    {
        QMutexLocker lock(&mutex_);
        while (index == newest_ || index == taken_) ++index;
    }
    const QSize size(player_->videoWidth(), player_->videoHeight());
    bool usable = false;
    if (!size.isEmpty()) {
        QMutexLocker lock(&mutex_);  // take() reads the handle and size
        usable = prepare(buffers_[index], size);
    }
    Buffer& buffer = buffers_[index];
    if (!usable || buffer.lock->AcquireSync(0, 100) != S_OK) {
        // Nothing to draw into, but the frame still has to be consumed or playback stalls.
        int skip = 1;
        mpv_render_param params[] = {{MPV_RENDER_PARAM_SKIP_RENDERING, &skip}, {MPV_RENDER_PARAM_INVALID, nullptr}};
        mpv_render_context_render(context_, params);
        return;
    }
    mpv_d3d11_fbo fbo{buffer.texture.Get()};
    int block = 0;  // frames are shown as they come
    mpv_render_param params[] = {{MPV_RENDER_PARAM_D3D11_FBO, &fbo},
                                 {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &block},
                                 {MPV_RENDER_PARAM_INVALID, nullptr}};
    QElapsedTimer timer;
    timer.start();
    mpv_render_context_render(context_, params);
    buffer.lock->ReleaseSync(0);
    mpv_render_context_report_swap(context_);
    {
        QMutexLocker lock(&mutex_);
        videoSumMs_ += timer.nsecsElapsed() / 1e6;
        ++videoCount_;
        newest_ = index;
        ++number_;
    }
    frameReady_();
}

void SourceRenderer::run() {
    const bool ok = createContext();
    {
        QMutexLocker lock(&mutex_);
        done_ = true;
        created_.wakeAll();
    }
    while (ok) {
        {
            QMutexLocker lock(&mutex_);
            if (!pending_ && !quit_) condition_.wait(&mutex_, 50);
            if (quit_) break;
            pending_ = false;
        }
        draw();
    }
    if (context_) mpv_render_context_free(context_);
    context_ = nullptr;
}

}  // namespace render
