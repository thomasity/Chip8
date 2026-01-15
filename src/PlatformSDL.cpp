#include "PlatformSDL.h"
#include <stdexcept>
#include <vector>

PlatformSDL::PlatformSDL(const char* title, int windowW, int windowH, int texW, int texH)
    : texW_(texW), texH_(texH), pixels_(static_cast<size_t>(texW) * texH, 0u)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0) {
        throw std::runtime_error(std::string("SDL_Init failed: ") + SDL_GetError());
    }

    window_ = SDL_CreateWindow(
        title,
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        windowW, windowH,
        SDL_WINDOW_SHOWN
    );
    if (!window_) {
        throw std::runtime_error(std::string("SDL_CreateWindow failed: ") + SDL_GetError());
    }

    renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_) {
        throw std::runtime_error(std::string("SDL_CreateRenderer failed: ") + SDL_GetError());
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

    texture_ = SDL_CreateTexture(
        renderer_,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        texW_, texH_
    );
    if (!texture_) {
        throw std::runtime_error(std::string("SDL_CreateTexture failed: ") + SDL_GetError());
    }
}

PlatformSDL::~PlatformSDL() {
    if (texture_) SDL_DestroyTexture(texture_);
    if (texture_) SDL_DestroyTexture(texture_);
    if (renderer_) SDL_DestroyRenderer(renderer_);
    if (window_) SDL_DestroyWindow(window_);
    SDL_Quit();
}

// CHIP-8 keypad layout mapping (common):
// 1 2 3 C      -> 1 2 3 4
// 4 5 6 D      -> Q W E R
// 7 8 9 E      -> A S D F
// A 0 B F      -> Z X C V
int PlatformSDL::mapKey(SDL_Keycode key) {
    switch (key) {
        case SDLK_1: return 0x1;
        case SDLK_2: return 0x2;
        case SDLK_3: return 0x3;
        case SDLK_4: return 0xC;

        case SDLK_q: return 0x4;
        case SDLK_w: return 0x5;
        case SDLK_e: return 0x6;
        case SDLK_r: return 0xD;

        case SDLK_a: return 0x7;
        case SDLK_s: return 0x8;
        case SDLK_d: return 0x9;
        case SDLK_f: return 0xE;

        case SDLK_z: return 0xA;
        case SDLK_x: return 0x0;
        case SDLK_c: return 0xB;
        case SDLK_v: return 0xF;

        default: return -1;
    }
}

bool PlatformSDL::pollInput(std::array<uint8_t, 16>& keys) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) return false;

        if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
            const bool down = (e.type == SDL_KEYDOWN);
            const int k = mapKey(e.key.keysym.sym);
            if (k >= 0) keys[static_cast<size_t>(k)] = down ? 1 : 0;

            if (e.key.keysym.sym == SDLK_ESCAPE && down) return false;
        }
    }
    return true;
}

void PlatformSDL::render(const std::array<uint8_t, 64 * 32>& fb) {
    const uint32_t on  = 0xFFFFFFFFu;
    const uint32_t off = 0xFF000000u;

    for (int y = 0; y < texH_; ++y) {
        for (int x = 0; x < texW_; ++x) {
            const size_t i = static_cast<size_t>(y) * texW_ + x;
            pixels_[i] = fb[i] ? on : off;
        }
    }

    SDL_UpdateTexture(texture_, nullptr, pixels_.data(), texW_ * static_cast<int>(sizeof(uint32_t)));

    SDL_RenderClear(renderer_);
    SDL_RenderCopy(renderer_, texture_, nullptr, nullptr);
    SDL_RenderPresent(renderer_);
}
