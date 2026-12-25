#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "music.hpp"
#include "scene.hpp"
#include "screen.hpp"
#include "tour.hpp"

namespace {

constexpr const char* kHelp =
    "Synthwave 3D\n"
    "  The cruise starts by itself. Steer, or move the camera, to take over.\n"
    "\n"
    "  up / down      speed of the boat\n"
    "  left / right   steer\n"
    "  drag mouse     look around the boat\n"
    "  wheel          camera height\n"
    "  T              resume the cruise\n"
    "  R              start again from the original view\n"
    "  C              television / crisp pixels\n"
    "  M              music on / off\n"
    "  space          pause\n"
    "  F              fullscreen\n"
    "  Esc            quit\n"
    "\n"
    "synthwave --capture out.png [--time s] [--x v] [--y v] [--z v] [--yaw rad] [--pitch px] [--cruise s]\n"
    "  renders one frame to a file, without opening a window; --cruise lets the boat go first\n";

int fail(const char* what) {
    std::fprintf(stderr, "%s: %s\n", what, SDL_GetError());
    return 1;
}

int capture(const char* path, View view, float cruise) {
    static Frame frame;
    constexpr float kStep = 1.f / 60;
    for (float t = 0; t < cruise; t += kStep) advance(view, {}, kStep);
    renderScene(frame, worldOf(view));
    SDL_Surface* surface = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) return fail("SDL_CreateSurface");
    toPixels(frame, surface->pixels, surface->pitch);
    const bool ok = SDL_SavePNG(surface, path);
    SDL_DestroySurface(surface);
    return ok ? 0 : fail("SDL_SavePNG");
}

// Plays the tune, and tells where it is so that the picture can follow the beat.
class Player {
public:
    // The scene works without sound: a missing audio device is reported, not fatal.
    void start() {
        const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, Music::kRate};
        stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, this);
        if (!stream_) fail("No sound");
        apply();
    }
    void stop() {
        SDL_DestroyAudioStream(stream_);
        stream_ = nullptr;
    }
    void pause(bool paused) {
        if (stream_) paused ? SDL_PauseAudioStreamDevice(stream_) : SDL_ResumeAudioStreamDevice(stream_);
    }
    void toggleMute() {
        muted_ = !muted_;
        apply();
    }
    float beat() const { return stream_ && !muted_ ? Music::beatAt(frames_.load(std::memory_order_relaxed)) : 0; }

private:
    void apply() {
        if (stream_) SDL_SetAudioStreamGain(stream_, muted_ ? 0.f : 0.7f);
    }
    static void SDLCALL feed(void* self, SDL_AudioStream* stream, int needed, int) {
        auto* player = static_cast<Player*>(self);
        float samples[512 * 2];
        while (needed > 0) {
            player->music_.render(samples, 512);
            SDL_PutAudioStreamData(stream, samples, sizeof samples);
            needed -= static_cast<int>(sizeof samples);
            player->frames_.fetch_add(512, std::memory_order_relaxed);
        }
    }

    Music music_;
    SDL_AudioStream* stream_ = nullptr;
    std::atomic<int64_t> frames_ = 0;
    bool muted_ = false;
};

int run(View view) {
    if (!SDL_Init(SDL_INIT_VIDEO)) return fail("SDL_Init");
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!SDL_CreateWindowAndRenderer("Synthwave 3D", W * 3, H * 3,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &window, &renderer))
        return fail("SDL_CreateWindowAndRenderer");
    SDL_SetWindowMinimumSize(window, W, H);
    SDL_SetRenderVSync(renderer, 1);
    Screen screen;
    if (!screen.init(renderer)) return fail("SDL_CreateTexture");

    static Player player;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) fail("No sound");
    player.start();
    player.pause(false);

    static Frame frame;
    const View start = view;
    startTour(view);
    bool running = true, paused = false, television = false;
    uint64_t last = SDL_GetTicksNS();
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) running = false;
            if (e.type == SDL_EVENT_MOUSE_MOTION && (e.motion.state & SDL_BUTTON_LMASK)) {
                const float scale = screen.mouseScale(window);
                view.touring = false;
                view.yaw = std::remainder(view.yaw - e.motion.xrel * scale / kFocal, 2 * SDL_PI_F);
                view.pitch = std::clamp(view.pitch + e.motion.yrel * scale, -kMaxPitch, kMaxPitch);
            }
            if (e.type == SDL_EVENT_MOUSE_WHEEL) {
                view.touring = false;
                view.height = std::clamp(view.height * std::exp(e.wheel.y * 0.06f), kMinHeight, kMaxHeight);
            }
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
                switch (e.key.key) {
                    case SDLK_ESCAPE: running = false; break;
                    case SDLK_SPACE:
                        paused = !paused;
                        player.pause(paused);
                        break;
                    case SDLK_T: startTour(view); break;
                    case SDLK_R:
                        view = start;
                        startTour(view);
                        break;
                    case SDLK_C: television = !television; break;
                    case SDLK_M: player.toggleMute(); break;
                    case SDLK_F:
                        SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
                        break;
                    default: break;
                }
            }
        }

        const uint64_t now = SDL_GetTicksNS();
        const float dt = std::min(0.1f, static_cast<float>(now - last) / 1e9f);
        last = now;
        const bool* keys = SDL_GetKeyboardState(nullptr);
        const auto axis = [&](SDL_Scancode plus, SDL_Scancode minus) {
            return static_cast<float>(keys[plus]) - static_cast<float>(keys[minus]);
        };
        if (!paused)
            advance(view, {axis(SDL_SCANCODE_UP, SDL_SCANCODE_DOWN), axis(SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT)}, dt);

        renderScene(frame, worldOf(view, player.beat()));
        if (!screen.draw(frame, television)) return fail("Screen::draw");
        SDL_RenderPresent(renderer);
    }
    player.stop();
    SDL_Quit();
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    View view;
    const char* out = nullptr;
    float cruise = 0;
    const struct { const char* name; float* value; } options[] = {
        {"--time", &view.time}, {"--x", &view.x},     {"--y", &view.height}, {"--z", &view.z},
        {"--yaw", &view.yaw},   {"--pitch", &view.pitch}, {"--cruise", &cruise}};
    for (int i = 1; i < argc; i += 2) {
        const char* value = i + 1 < argc ? argv[i + 1] : nullptr;
        bool known = false;
        if (value && !std::strcmp(argv[i], "--capture")) {
            out = value;
            known = true;
        }
        for (const auto& o : options) {
            if (value && !std::strcmp(argv[i], o.name)) {
                *o.value = std::strtof(value, nullptr);
                known = true;
            }
        }
        if (!known) {
            std::fputs(kHelp, stderr);
            return std::strcmp(argv[i], "--help") ? 2 : 0;
        }
    }
    view.height = std::clamp(view.height, kMinHeight, kMaxHeight);
    view.pitch = std::clamp(view.pitch, -kMaxPitch, kMaxPitch);
    if (out) return capture(out, view, cruise);
    std::fputs(kHelp, stdout);
    return run(view);
}
