#include "screen.hpp"

#include <algorithm>
#include <cmath>

namespace {
constexpr int kZoom = 4;                      // the television picture is prepared at 4x
constexpr float kBulge = 0.035f;              // how much the tube is curved
constexpr float kGlow = 0.26f;                // strength of the halo around bright areas
constexpr int kBlurDivider[5] = {2, 4, 8, 16, 8};
constexpr int kColumns = 24, kRows = 16;      // mesh of the tube
constexpr Uint8 kLineShade[kZoom] = {255, 255, 225, 150};  // brightness across one screen row
}  // namespace

void toPixels(const Frame& frame, void* pixels, int pitch) {
    for (int y = 0; y < H; y++) {
        auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(pixels) + y * pitch);
        for (int x = 0; x < W; x++) row[x] = 0xFF000000u | frame.palette[frame.px[static_cast<size_t>(y) * W + x]];
    }
}

SDL_Texture* Screen::target(int w, int h) {
    SDL_Texture* t = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h);
    if (t) SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    return t;
}

bool Screen::init(SDL_Renderer* renderer) {
    renderer_ = renderer;
    frame_ = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, W, H);
    scanlines_ = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 1, H * kZoom);
    sharp_ = target(W * kZoom, H * kZoom);
    if (!frame_ || !scanlines_ || !sharp_) return false;
    for (size_t i = 0; i < blur_.size(); i++) {
        blur_[i] = target(W / kBlurDivider[i], H / kBlurDivider[i]);
        if (!blur_[i]) return false;
        SDL_SetTextureBlendMode(blur_[i], i + 1 < blur_.size() ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_ADD);
    }
    // Dimmed on the way: SDL_RenderGeometry ignores the color of a texture.
    SDL_SetTextureColorModFloat(blur_[3], kGlow, kGlow, kGlow);

    std::vector<uint32_t> lines(H * kZoom);
    for (size_t y = 0; y < lines.size(); y++) lines[y] = 0xFF000000u | kLineShade[y % kZoom] * 0x010101u;
    SDL_UpdateTexture(scanlines_, nullptr, lines.data(), sizeof(uint32_t));
    SDL_SetTextureScaleMode(scanlines_, SDL_SCALEMODE_NEAREST);
    SDL_SetTextureBlendMode(frame_, SDL_BLENDMODE_NONE);
    SDL_SetTextureBlendMode(scanlines_, SDL_BLENDMODE_MOD);
    SDL_SetTextureBlendMode(sharp_, SDL_BLENDMODE_NONE);
    return true;
}

float Screen::mouseScale(SDL_Window* window) const { return W / area_.w * SDL_GetWindowPixelDensity(window); }

bool Screen::draw(const Frame& frame, bool television) {
    void* pixels = nullptr;
    int pitch = 0, w = 0, h = 0;
    if (!SDL_LockTexture(frame_, nullptr, &pixels, &pitch)) return false;
    toPixels(frame, pixels, pitch);
    SDL_UnlockTexture(frame_);
    if (!SDL_GetCurrentRenderOutputSize(renderer_, &w, &h)) return false;

    // Whole multiples keep every pixel the same size; the tube has no such constraint.
    float scale = std::min(static_cast<float>(w) / W, static_cast<float>(h) / H);
    if (!television && scale >= 1) scale = std::floor(scale);
    const SDL_FRect area{std::floor((w - W * scale) / 2), std::floor((h - H * scale) / 2), W * scale, H * scale};
    if (tube_.empty() || !SDL_RectsEqualFloat(&area, &area_)) buildTube(area);
    area_ = area;

    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
    if (television) {
        drawTelevision();
    } else {
        SDL_SetTextureScaleMode(frame_, SDL_SCALEMODE_NEAREST);
        SDL_RenderTexture(renderer_, frame_, nullptr, &area_);
    }
    return true;
}

void Screen::drawTelevision() {
    // Halo: shrink the picture until it is a blur.
    SDL_SetTextureScaleMode(frame_, SDL_SCALEMODE_LINEAR);
    for (size_t i = 0; i < blur_.size(); i++) {
        SDL_SetRenderTarget(renderer_, blur_[i]);
        SDL_RenderTexture(renderer_, i ? blur_[i - 1] : frame_, nullptr, nullptr);
    }
    // Sharp picture with its scanlines.
    SDL_SetTextureScaleMode(frame_, SDL_SCALEMODE_NEAREST);
    SDL_SetRenderTarget(renderer_, sharp_);
    SDL_RenderTexture(renderer_, frame_, nullptr, nullptr);
    SDL_RenderTexture(renderer_, scanlines_, nullptr, nullptr);
    SDL_SetRenderTarget(renderer_, nullptr);

    const int vertices = static_cast<int>(tube_.size()), indices = static_cast<int>(tubeIndices_.size());
    SDL_RenderGeometry(renderer_, sharp_, tube_.data(), vertices, tubeIndices_.data(), indices);
    SDL_RenderGeometry(renderer_, blur_.back(), tube_.data(), vertices, tubeIndices_.data(), indices);
}

void Screen::buildTube(const SDL_FRect& area) {
    tube_.clear();
    tubeIndices_.clear();
    for (int j = 0; j <= kRows; j++) {
        for (int i = 0; i <= kColumns; i++) {
            const float u = static_cast<float>(i) / kColumns, v = static_cast<float>(j) / kRows;
            const float x = u * 2 - 1, y = v * 2 - 1;
            const float px = x * (1 - kBulge * y * y), py = y * (1 - kBulge * 1.4f * x * x);
            const float corner = (x * x + y * y) / 2;
            const float light = 1 - 0.4f * corner * corner;
            tube_.push_back({{area.x + area.w * (px + 1) / 2, area.y + area.h * (py + 1) / 2}, {light, light, light, 1}, {u, v}});
            if (i == kColumns || j == kRows) continue;
            const int a = j * (kColumns + 1) + i, b = a + kColumns + 1;
            tubeIndices_.insert(tubeIndices_.end(), {a, a + 1, b, a + 1, b + 1, b});
        }
    }
}
