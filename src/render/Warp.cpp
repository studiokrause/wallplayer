#include "render/Warp.h"

#include <d3dcompiler.h>
#include <cstring>

using Microsoft::WRL::ComPtr;

namespace render {
namespace {

// The layout follows HLSL packing: every member starts on its own 16 byte register
// or fills one up exactly.
struct Constants {
    float screenToFlat[3][4];      // output pixel -> flat screen (undoes the corner pin), 0..1
    float pictureToSource[3][4];
    float fitRect[4];              // picture position on the flat screen: x, y, w, h in 0..1
    float crosshairPos[2];         // output pixels
    float blackLevel, whiteLevel;
    float gammaValue, contrast, saturation;
    int filterMode;
    int supersample, crosshair, hasVideo, lineWidth;
    float cornerPos[4][2];  // the corners of the picture, output pixels
    float screenSize[2];
    float light, padding;
    float movedColor[4], pictureColor[4];
    float maskFromScreen[3][4];  // output pixel -> masks (screen fractions)
    float maskColor[4];
    int maskMode;
    float maskOpacity, maskOutside, maskReach;
};

const char* kShader = R"(
cbuffer Constants : register(b0) {
    float4 screenToFlat[3];
    float4 pictureToSource[3];
    float4 fitRect;
    float2 crosshairPos;
    float blackLevel, whiteLevel;
    float gammaValue, contrast, saturation;
    int filterMode;
    int supersample, crosshair, hasVideo, lineWidth;
    float4 cornerPos[2];  // two points in each
    float2 screenSize;
    float light;
    float4 movedColor, pictureColor;
    float4 maskFromScreen[3];
    float4 maskColor;
    int maskMode;
    float maskOpacity, maskOutside, maskReach;
};
Texture2D video : register(t0);
Texture2D masks : register(t1);  // r: how much of the picture is seen, g: outlines
SamplerState linearClamp : register(s0);

static const float PI = 3.14159265358979;

float4 vertexMain(uint id : SV_VertexID) : SV_Position {
    // One triangle that covers the whole screen.
    float2 p = float2((id << 1) & 2, id & 2);
    return float4(p * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

float mitchell(float x, float B, float C) {
    x = abs(x);
    if (x < 1.0) return ((12.0 - 9.0*B - 6.0*C)*x*x*x + (-18.0 + 12.0*B + 6.0*C)*x*x + (6.0 - 2.0*B)) / 6.0;
    if (x < 2.0) return ((-B - 6.0*C)*x*x*x + (6.0*B + 30.0*C)*x*x + (-12.0*B - 48.0*C)*x + (8.0*B + 24.0*C)) / 6.0;
    return 0.0;
}

float lanczos3(float x) {
    x = abs(x);
    if (x < 1e-5) return 1.0;
    if (x >= 3.0) return 0.0;
    float a = PI * x;
    return 3.0 * sin(a) * sin(a / 3.0) / (a * a);
}

float weight(float x) {
    if (filterMode == 2) return mitchell(x, 0.0, 0.5);              // Catmull-Rom
    if (filterMode == 3) return mitchell(x, 1.0 / 3.0, 1.0 / 3.0);  // Mitchell
    return lanczos3(x);
}

float3 sampleVideo(float2 uv) {
    uint w, h;
    video.GetDimensions(w, h);
    int2 size = int2(w, h);
    if (filterMode == 0) return video.Load(int3(clamp(int2(uv * size), int2(0, 0), size - 1), 0)).rgb;
    if (filterMode == 1) return video.SampleLevel(linearClamp, uv, 0.0).rgb;
    float2 pos = uv * size - 0.5;
    int2 base = int2(floor(pos));
    float2 f = pos - base;
    int radius = filterMode == 4 ? 3 : 2;
    float3 sum = 0.0;
    float total = 0.0;
    [loop] for (int j = 1 - radius; j <= radius; ++j) {
        float wy = weight(j - f.y);
        [loop] for (int i = 1 - radius; i <= radius; ++i) {
            float wt = weight(i - f.x) * wy;
            sum += wt * video.Load(int3(clamp(base + int2(i, j), int2(0, 0), size - 1), 0)).rgb;
            total += wt;
        }
    }
    return sum / total;
}

float3 apply(float4 rows[3], float2 p) {
    float3 v = float3(p, 1.0);
    return float3(dot(rows[0].xyz, v), dot(rows[1].xyz, v), dot(rows[2].xyz, v));
}

// Position inside the picture (0..1) for an output pixel.
float2 toPicture(float2 pixel) {
    float3 flatPos = apply(screenToFlat, pixel);
    if (flatPos.z <= 0.0) return float2(-1.0, -1.0);
    return (flatPos.xy / flatPos.z - fitRect.xy) / fitRect.zw;
}

float4 shade(float2 pixel) {
    float2 p = toPicture(pixel);
    // Coverage of the picture edge, one output pixel wide: smooth after distortion.
    float2 width = max(abs(toPicture(pixel + float2(1, 0)) - p) + abs(toPicture(pixel + float2(0, 1)) - p), 1e-6);
    float2 cover = saturate(min(p, 1.0 - p) / width + 0.5);
    float alpha = cover.x * cover.y;
    if (alpha <= 0.0) return 0.0;
    float3 s = apply(pictureToSource, saturate(p));
    return float4(sampleVideo(s.xy) * alpha, 1.0);
}

float3 grade(float3 c) {
    c = saturate((c - blackLevel) / max(whiteLevel - blackLevel, 0.001));
    c = pow(c, 1.0 / gammaValue);
    c = (c - 0.5) * contrast + 0.5;
    float luma = dot(c, float3(0.2126, 0.7152, 0.0722));
    return saturate(lerp(float3(luma, luma, luma), c, saturation));
}

// Lines exactly lineWidth pixels wide through the point, and a dot on it. At the edge of the screen the
// whole line stays visible.
bool onCross(float2 pixel, float2 centre, float2 screen) {
    float2 first = floor(centre - lineWidth * 0.5 + 0.5);
    float2 inside = clamp(first, 0.0, screen - lineWidth);
    first = lerp(first, inside, step(0.0, centre) * step(centre, screen));
    float2 at = floor(pixel) - first;
    bool2 line2 = at >= 0.0 && at < float(lineWidth);
    return line2.x || line2.y || length(pixel - centre) < max(5.0, lineWidth * 2.0);
}

float4 pixelMain(float4 position : SV_Position) : SV_Target {
    float2 pixel = position.xy;  // top-left origin
    float3 color = 0.0;
    if (hasVideo) {
        float4 s = 0.0;
        if (supersample) {
            [unroll] for (int j = 0; j < 2; ++j)
                [unroll] for (int i = 0; i < 2; ++i) s += shade(pixel + float2(i, j) * 0.5 - 0.25);
            s /= 4.0;
        } else {
            s = shade(pixel);
        }
        // Outside the picture stays truly black whatever the colour settings are.
        if (s.a > 0.0) color = grade(s.rgb / s.a) * s.a;
    }
    if (maskMode > 0) {
        float3 at = apply(maskFromScreen, pixel);
        float2 m = float2(maskOutside, 0.0);
        if (at.z > 0.0) {
            float2 uv = (at.xy / at.z + maskReach) / (1.0 + 2.0 * maskReach);
            if (all(uv >= 0.0) && all(uv <= 1.0)) m = masks.SampleLevel(linearClamp, uv, 0.0).rg;
        }
        if (maskMode == 1) color *= m.x;
        else if (maskMode == 2) color = lerp(color, maskColor.rgb, m.y);
        else color *= lerp(1.0, m.x, maskOpacity);
    }
    if (crosshair) {
        // Where the picture really ends, and on top of that the corner that is being moved.
        if (hasVideo)
            [unroll] for (int i = 0; i < 4; ++i) {
                float2 corner = i < 2 ? (i == 0 ? cornerPos[0].xy : cornerPos[0].zw) : (i == 2 ? cornerPos[1].xy : cornerPos[1].zw);
                if (onCross(pixel, corner, screenSize)) color = pictureColor.rgb;
            }
        if (onCross(pixel, crosshairPos, screenSize)) color = movedColor.rgb;
    }
    return float4(color * light, 1.0);
}
)";

ComPtr<ID3DBlob> compile(const char* entry, const char* target, QString* error) {
    ComPtr<ID3DBlob> code, messages;
    if (FAILED(D3DCompile(kShader, std::strlen(kShader), nullptr, nullptr, nullptr, entry, target,
                          D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &messages))) {
        *error = messages ? QString::fromUtf8(static_cast<const char*>(messages->GetBufferPointer()))
                          : QStringLiteral("Shader compilation failed");
        return nullptr;
    }
    return code;
}

void setRows(float (&rows)[3][4], const geom::Mat3& m) {
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col) rows[row][col] = static_cast<float>(m.m[row * 3 + col]);
}

}  // namespace

bool Warp::init(ID3D11Device* device, QString* error) {
    const ComPtr<ID3DBlob> vs = compile("vertexMain", "vs_5_0", error);
    if (!vs) return false;
    const ComPtr<ID3DBlob> ps = compile("pixelMain", "ps_5_0", error);
    if (!ps) return false;

    D3D11_BUFFER_DESC buffer{};
    buffer.ByteWidth = (sizeof(Constants) + 15) / 16 * 16;
    buffer.Usage = D3D11_USAGE_DEFAULT;
    buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    D3D11_SAMPLER_DESC sampler{};
    sampler.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &vertex_)) ||
        FAILED(device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &pixel_)) ||
        FAILED(device->CreateBuffer(&buffer, nullptr, &constants_)) ||
        FAILED(device->CreateSamplerState(&sampler, &sampler_))) {
        *error = QStringLiteral("Cannot create the shader objects");
        return false;
    }
    return true;
}

void Warp::draw(ID3D11DeviceContext* context, ID3D11RenderTargetView* target, ID3D11ShaderResourceView* video,
                QSize videoSize, QSize screen, const ViewParams& params, ID3D11ShaderResourceView* masks) {
    const geom::Geometry& g = params.geometry;
    const double w = screen.width(), h = screen.height();

    std::array<QPointF, 4> quad = g.corners;
    for (QPointF& c : quad) c = {c.x() * w, c.y() * h};
    geom::Mat3 screenToFlat;
    const bool pinOk = geom::invert(geom::squareToQuad(quad), screenToFlat);
    const QRectF fit = geom::fitRect(g, videoSize, screen);
    const bool hasVideo = video && pinOk && !fit.isEmpty();

    Constants c{};
    setRows(c.screenToFlat, screenToFlat);
    setRows(c.pictureToSource, geom::pictureToSource(g));
    if (hasVideo) {
        const float rect[4] = {float(fit.x() / w), float(fit.y() / h), float(fit.width() / w), float(fit.height() / h)};
        std::memcpy(c.fitRect, rect, sizeof rect);
        for (int i = 0; i < 4; ++i) {
            const QPointF corner = geom::pictureCorner(g, videoSize, screen, i);
            c.cornerPos[i][0] = float(corner.x());
            c.cornerPos[i][1] = float(corner.y());
        }
    }
    c.crosshairPos[0] = float(params.crosshairPos.x() * w);
    c.crosshairPos[1] = float(params.crosshairPos.y() * h);
    c.blackLevel = params.color.black;
    c.whiteLevel = params.color.white;
    c.gammaValue = params.color.gamma;
    c.contrast = params.color.contrast;
    c.saturation = params.color.saturation;
    c.filterMode = static_cast<int>(params.filter);
    c.supersample = params.supersample;
    c.crosshair = params.crosshair;
    c.hasVideo = hasVideo;
    c.lineWidth = params.crosshairWidth;
    const auto put = [](float (&to)[4], const QColor& from) {
        to[0] = float(from.redF());
        to[1] = float(from.greenF());
        to[2] = float(from.blueF());
    };
    put(c.movedColor, params.movedColor);
    put(c.pictureColor, params.pictureColor);
    c.screenSize[0] = float(w);
    c.screenSize[1] = float(h);
    c.light = params.light;
    if (masks && params.maskMode > 0) {
        geom::Mat3 toScreen = params.maskFollow ? geom::masksToScreen(g, screen) : geom::Mat3{};
        geom::Mat3 toPixels;
        toPixels.m = {w, 0, 0, 0, h, 0, 0, 0, 1};
        geom::Mat3 fromPixels;
        if (geom::invert(toPixels * toScreen, fromPixels)) {
            setRows(c.maskFromScreen, fromPixels);
            c.maskMode = params.maskMode;
        }
        put(c.maskColor, params.maskColor);
        c.maskOpacity = params.maskOpacity;
        c.maskOutside = params.maskOutside;
        c.maskReach = 0.5f;  // mask::kReach
    }

    // mpv leaves its own state on the shared context, so everything is set again here.
    context->ClearState();
    context->UpdateSubresource(constants_.Get(), 0, nullptr, &c, 0, 0);
    const D3D11_VIEWPORT viewport{0, 0, float(w), float(h), 0, 1};
    context->RSSetViewports(1, &viewport);
    context->OMSetRenderTargets(1, &target, nullptr);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(vertex_.Get(), nullptr, 0);
    context->PSSetShader(pixel_.Get(), nullptr, 0);
    context->PSSetConstantBuffers(0, 1, constants_.GetAddressOf());
    context->PSSetSamplers(0, 1, sampler_.GetAddressOf());
    ID3D11ShaderResourceView* views[2] = {video, masks};
    context->PSSetShaderResources(0, 2, views);
    context->Draw(3, 0);
    // Unbind, so mpv can render into this texture again.
    context->ClearState();
}

}  // namespace render
