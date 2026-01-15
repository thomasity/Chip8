// Window, Draw Buffer, Keyboard Mapping
#pragma once
#include <SDL2/SDL.h>
#include <cstdint>
#include <array>
#include <vector>

class PlatformSDL {
    public:
        PlatformSDL(const char* title, int windowW, int windowH, int texW, int texH);
        ~PlatformSDL();

        bool pollInput(std::array<uint8_t, 16>& keys);
        void render(const std::array<uint8_t, 64 * 32>& fb);
    
    private:
        SDL_Window* window_ = nullptr;
        SDL_Renderer* renderer_ = nullptr;
        SDL_Texture* texture_ = nullptr;

        int texW_ = 0;
        int texH_ = 0;

        std::vector<uint32_t> pixels_;

        static int mapKey(SDL_Keycode key);

};
