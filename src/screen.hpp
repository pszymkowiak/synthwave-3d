// Shows a frame in the window: either as crisp pixels, or as an old curved television.
#pragma once
#include <SDL3/SDL.h>

#include <array>
#include <vector>

#include "scene.hpp"

void toPixels(const Frame&, void* pixels, int pitch);

class Screen {
public:
    bool init(SDL_Renderer*);
    bool draw(const Frame&, bool television);

    // Frame pixels covered by a mouse move of one window unit.
    float mouseScale(SDL_Window*) const;

private:
    SDL_Texture* target(int w, int h);
    void drawTelevision();
    void buildTube(const SDL_FRect& area);

    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture *frame_ = nullptr, *scanlines_ = nullptr, *sharp_ = nullptr;
    std::array<SDL_Texture*, 5> blur_{};  // smaller and smaller, then back up
    SDL_FRect area_{0, 0, W, H};
    std::vector<SDL_Vertex> tube_;
    std::vector<int> tubeIndices_;
};
