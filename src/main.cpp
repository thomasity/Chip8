#include "Chip8.h"
#include "PlatformSDL.h"
#include <chrono>
#include <thread>
#include <iostream>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: chip8 <path/to/rom>\n";
        return 1;
    }

    Chip8 chip8;
    if (!chip8.loadROM(argv[1])) {
        std::cerr << "Failed to load ROM: " << argv[1] << "\n";
        return 1;
    }

    // CHIP-8 framebuffer is 64x32; scale up the window for visibility
    constexpr int FB_W = 64;
    constexpr int FB_H = 32;
    constexpr int SCALE = 12; // change to taste

    PlatformSDL platform("CHIP-8", FB_W * SCALE, FB_H * SCALE, FB_W, FB_H);

    using clock = std::chrono::steady_clock;

    // Typical speeds (tweakable):
    // - CPU: ~700 instructions/sec
    // - Timers: 60 Hz
    constexpr int CPU_HZ = 700;
    constexpr int TIMER_HZ = 60;

    auto nextCpuTick = clock::now();
    auto nextTimerTick = clock::now();

    const auto cpuStep = std::chrono::microseconds(1'000'000 / CPU_HZ);
    const auto timerStep = std::chrono::microseconds(1'000'000 / TIMER_HZ);

    std::array<uint8_t, 16> keys{};
    bool running = true;

    while (running) {
        running = platform.pollInput(keys);

        // Update key states into emulator
        for (uint8_t k = 0; k < 16; ++k) {
            chip8.setKey(k, keys[k] != 0);
        }

        const auto now = clock::now();

        // Run CPU cycles at CPU_HZ (catch-up loop if needed)
        while (now >= nextCpuTick) {
            chip8.cycle();
            nextCpuTick += cpuStep;
        }

        //Run timers at 60Hz
        while (now >= nextTimerTick) {
            chip8.tickTimers60Hz();
            nextTimerTick += timerStep;
        }

        if (chip8.drawFlag()) {
            platform.render(chip8.framebuffer());
            chip8.clearDrawFlag();
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));

    }

    return 0;

}