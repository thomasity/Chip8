// CPU + Memory + Timers + Instruction decode/execute
#pragma once
#include <array>
#include <cstdint>
#include <string>

class Chip8 {
    public:

        Chip8();

        bool loadROM(const std::string& path);
        void cycle();
        void tickTimers60Hz();
        void setKey(uint8_t key, bool down);

        const std::array<uint8_t, 64 * 32>& framebuffer() const { return gfx; }
        bool drawFlag() const { return needsRedraw; }
        void clearDrawFlag() { needsRedraw = false; }

    private:

        void reset();
        void loadFontset();

        std::array<uint8_t, 4096> mem{};
        std::array<uint8_t, 16> V{};
        uint16_t I = 0;
        uint16_t pc = 0x200;

        std::array<uint16_t, 16> stack{};
        uint8_t sp = 0;
        uint8_t delayTimer = 0;
        uint8_t soundTimer = 0;

        std::array<uint8_t, 16> keys{};

        std::array<uint8_t, 64 * 32> gfx{};
        bool needsRedraw = false;
};