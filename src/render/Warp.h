#pragma once
#include <QColor>
#include <QPointF>
#include <QSize>
#include <QString>
#include <d3d11.h>
#include <wrl/client.h>

#include "render/Geometry.h"
#include "render/TestCard.h"

namespace render {

enum class Filter { Nearest = 0, Bilinear, CatmullRom, Mitchell, Lanczos3 };

struct Color {
    float black = 0.f;  // input level shown as black
    float white = 1.f;  // input level shown as white
    float gamma = 1.f;
    float contrast = 1.f;
    float saturation = 1.f;

    bool operator==(const Color&) const = default;
};

struct ViewParams {
    geom::Geometry geometry;
    Color color;
    Filter filter = Filter::Bilinear;
    bool supersample = false;
    bool crosshair = false;
    QPointF crosshairPos;  // screen fractions
    int crosshairWidth = 2;  // pixels
    QColor movedColor{0xff, 0xe0, 0x00}, pictureColor{0xff, 0x1f, 0x1a};
    TestCard testCard = TestCard::None;  // shown in place of the video
    bool blackout = false;               // the output fades to black
    float light = 1;                     // of the whole output; the render thread fades it
    // Masks: 0 none, 1 shown, 2 outlines over the whole picture, 3 see-through.
    int maskMode = 0;
    bool maskFollow = true;  // through the geometry, or fixed in output pixels
    float maskOpacity = 0.5f;  // of the covering while see-through
    QColor maskColor{0x00, 0xe0, 0xff};  // of the outlines
    float maskOutside = 1;  // beyond the mask texture; the render thread sets it
};

// Draws the video texture to the output with crop, rotation, flip, corner pin, filter and colour
// in a single pass, so the picture is resampled only once.
class Warp {
public:
    bool init(ID3D11Device* device, QString* error);
    // Draws into the given target. A null video means a black screen.
    void draw(ID3D11DeviceContext* context, ID3D11RenderTargetView* target, ID3D11ShaderResourceView* video,
              QSize videoSize, QSize screen, const ViewParams& params, ID3D11ShaderResourceView* masks = nullptr);

private:
    Microsoft::WRL::ComPtr<ID3D11VertexShader> vertex_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> pixel_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> sampler_;
};

}  // namespace render
