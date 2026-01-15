#include "Chip8.h"

#include <fstream>
#include <iterator>
#include <random>
#include <stdexcept>
#include <vector>

// A common CHIP-8 fontset (each character 0-F is 5 bytes tall).
// Each byte is a row of 8 bits; the leftmost 4 bits are typically used.
static constexpr uint8_t kFontset[16 * 5] = {
    // 0
    0xF0, 0x90, 0x90, 0x90, 0xF0,
    // 1
    0x20, 0x60, 0x20, 0x20, 0x70,
    // 2
    0xF0, 0x10, 0xF0, 0x80, 0xF0,
    // 3
    0xF0, 0x10, 0xF0, 0x10, 0xF0,
    // 4
    0x90, 0x90, 0xF0, 0x10, 0x10,
    // 5
    0xF0, 0x80, 0xF0, 0x10, 0xF0,
    // 6
    0xF0, 0x80, 0xF0, 0x90, 0xF0,
    // 7
    0xF0, 0x10, 0x20, 0x40, 0x40,
    // 8
    0xF0, 0x90, 0xF0, 0x90, 0xF0,
    // 9
    0xF0, 0x90, 0xF0, 0x10, 0xF0,
    // A
    0xF0, 0x90, 0xF0, 0x90, 0x90,
    // B
    0xE0, 0x90, 0xE0, 0x90, 0xE0,
    // C
    0xF0, 0x80, 0x80, 0x80, 0xF0,
    // D
    0xE0, 0x90, 0x90, 0x90, 0xE0,
    // E
    0xF0, 0x80, 0xF0, 0x80, 0xF0,
    // F
    0xF0, 0x80, 0xF0, 0x80, 0x80,
};

static constexpr uint16_t kProgramStart = 0x200;
static constexpr uint16_t kFontStart = 0x050; // common convention

// RNG for CXNN opcode
static std::mt19937& rng() {
    static std::mt19937 gen{std::random_device{}()};
    return gen;
}

Chip8::Chip8() {
    reset();
    loadFontset();
}

void Chip8::reset() {
    mem.fill(0);
    V.fill(0);
    stack.fill(0);
    keys.fill(0);
    gfx.fill(0);

    I = 0;
    pc = kProgramStart;
    sp = 0;

    delayTimer = 0;
    soundTimer = 0;

    needsRedraw = true;
}

void Chip8::loadFontset() {
    for (size_t i = 0; i < sizeof(kFontset); ++i) {
        mem[kFontStart + static_cast<uint16_t>(i)] = kFontset[i];
    }
}

bool Chip8::loadROM(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;

    std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)),
                              std::istreambuf_iterator<char>());

    if (data.empty()) return false;

    const size_t maxSize = mem.size() - kProgramStart;
    if (data.size() > maxSize) return false;

    reset();
    loadFontset();

    for (size_t i = 0; i < data.size(); ++i) {
        mem[kProgramStart + static_cast<uint16_t>(i)] = data[i];
    }

    return true;
}

void Chip8::setKey(uint8_t key, bool down) {
    if (key < 16) keys[key] = down ? 1 : 0;
}

void Chip8::tickTimers60Hz() {
    if (delayTimer > 0) --delayTimer;
    if (soundTimer > 0) --soundTimer;
}

void Chip8::cycle() {
    // Fetch
    uint16_t opcode = (static_cast<uint16_t>(mem[pc]) << 8) | mem[pc + 1];
    pc += 2;

    // Decode helpers
    const uint16_t nnn = opcode & 0x0FFF;
    const uint8_t  nn  = static_cast<uint8_t>(opcode & 0x00FF);
    const uint8_t  n   = static_cast<uint8_t>(opcode & 0x000F);
    const uint8_t  x   = static_cast<uint8_t>((opcode >> 8) & 0x000F);
    const uint8_t  y   = static_cast<uint8_t>((opcode >> 4) & 0x000F);

    switch (opcode & 0xF000) {
        case 0x0000: {
            switch (opcode) {
                case 0x00E0: // CLS
                    gfx.fill(0);
                    needsRedraw = true;
                    break;

                case 0x00EE: // RET
                    if (sp == 0) {
                        // Stack underflow — ignore or throw. We'll ignore safely.
                        pc = kProgramStart;
                    } else {
                        pc = stack[--sp];
                    }
                    break;

                default:
                    // 0x0NNN (SYS addr) is ignored in most modern interpreters.
                    break;
            }
        } break;

        case 0x1000: // JP addr
            pc = nnn;
            break;

        case 0x2000: // CALL addr
            if (sp < stack.size()) {
                stack[sp++] = pc;
                pc = nnn;
            }
            break;

        case 0x3000: // SE Vx, byte
            if (V[x] == nn) pc += 2;
            break;

        case 0x4000: // SNE Vx, byte
            if (V[x] != nn) pc += 2;
            break;

        case 0x5000: // SE Vx, Vy (only 5XY0)
            if ((opcode & 0x000F) == 0x0) {
                if (V[x] == V[y]) pc += 2;
            }
            break;

        case 0x6000: // LD Vx, byte
            V[x] = nn;
            break;

        case 0x7000: // ADD Vx, byte
            V[x] = static_cast<uint8_t>(V[x] + nn);
            break;

        case 0x8000: {
            switch (opcode & 0x000F) {
                case 0x0: // LD Vx, Vy
                    V[x] = V[y];
                    break;

                case 0x1: // OR Vx, Vy
                    V[x] |= V[y];
                    break;

                case 0x2: // AND Vx, Vy
                    V[x] &= V[y];
                    break;

                case 0x3: // XOR Vx, Vy
                    V[x] ^= V[y];
                    break;

                case 0x4: { // ADD Vx, Vy (VF = carry)
                    uint16_t sum = static_cast<uint16_t>(V[x]) + static_cast<uint16_t>(V[y]);
                    V[0xF] = (sum > 255) ? 1 : 0;
                    V[x] = static_cast<uint8_t>(sum & 0xFF);
                } break;

                case 0x5: { // SUB Vx, Vy (VF = NOT borrow)
                    V[0xF] = (V[x] >= V[y]) ? 1 : 0;
                    V[x] = static_cast<uint8_t>(V[x] - V[y]);
                } break;

                case 0x6: { // SHR Vx {, Vy} (common modern behavior: shift Vx)
                    V[0xF] = static_cast<uint8_t>(V[x] & 0x1);
                    V[x] = static_cast<uint8_t>(V[x] >> 1);
                } break;

                case 0x7: { // SUBN Vx, Vy (Vx = Vy - Vx), VF = NOT borrow
                    V[0xF] = (V[y] >= V[x]) ? 1 : 0;
                    V[x] = static_cast<uint8_t>(V[y] - V[x]);
                } break;

                case 0xE: { // SHL Vx {, Vy} (common modern behavior: shift Vx)
                    V[0xF] = static_cast<uint8_t>((V[x] >> 7) & 0x1);
                    V[x] = static_cast<uint8_t>(V[x] << 1);
                } break;

                default:
                    break;
            }
        } break;

        case 0x9000: // SNE Vx, Vy (only 9XY0)
            if ((opcode & 0x000F) == 0x0) {
                if (V[x] != V[y]) pc += 2;
            }
            break;

        case 0xA000: // LD I, addr
            I = nnn;
            break;

        case 0xB000: // JP V0, addr
            pc = static_cast<uint16_t>(nnn + V[0]);
            break;

        case 0xC000: { // RND Vx, byte
            std::uniform_int_distribution<int> dist(0, 255);
            V[x] = static_cast<uint8_t>(dist(rng()) & nn);
        } break;

        case 0xD000: { // DRW Vx, Vy, nibble
            // Draw n-byte sprite from mem[I..I+n-1] at (Vx, Vy).
            // XOR pixels, VF=1 if any pixel is erased (collision).
            const uint8_t x0 = static_cast<uint8_t>(V[x] % 64);
            const uint8_t y0 = static_cast<uint8_t>(V[y] % 32);

            V[0xF] = 0;

            for (uint8_t row = 0; row < n; ++row) {
                uint8_t spriteByte = mem[I + row];
                uint8_t py = static_cast<uint8_t>((y0 + row) % 32);

                for (uint8_t col = 0; col < 8; ++col) {
                    // If bit is set in sprite
                    if ((spriteByte & (0x80u >> col)) != 0) {
                        uint8_t px = static_cast<uint8_t>((x0 + col) % 64);
                        size_t idx = static_cast<size_t>(py) * 64 + px;

                        // collision: if pixel was on and we toggle it off
                        if (gfx[idx] == 1) V[0xF] = 1;

                        gfx[idx] ^= 1;
                    }
                }
            }

            needsRedraw = true;
        } break;

        case 0xE000: {
            switch (opcode & 0x00FF) {
                case 0x9E: // SKP Vx
                    if (keys[V[x] & 0x0F]) pc += 2;
                    break;

                case 0xA1: // SKNP Vx
                    if (!keys[V[x] & 0x0F]) pc += 2;
                    break;

                default:
                    break;
            }
        } break;

        case 0xF000: {
            switch (opcode & 0x00FF) {
                case 0x07: // LD Vx, DT
                    V[x] = delayTimer;
                    break;

                case 0x0A: { // LD Vx, K (wait for key press)
                    bool pressed = false;
                    for (uint8_t k = 0; k < 16; ++k) {
                        if (keys[k]) {
                            V[x] = k;
                            pressed = true;
                            break;
                        }
                    }
                    if (!pressed) {
                        // Repeat this instruction until a key is pressed
                        pc -= 2;
                    }
                } break;

                case 0x15: // LD DT, Vx
                    delayTimer = V[x];
                    break;

                case 0x18: // LD ST, Vx
                    soundTimer = V[x];
                    break;

                case 0x1E: // ADD I, Vx
                    I = static_cast<uint16_t>(I + V[x]);
                    break;

                case 0x29: { // LD F, Vx (I = location of sprite for digit Vx)
                    uint8_t digit = static_cast<uint8_t>(V[x] & 0x0F);
                    I = static_cast<uint16_t>(kFontStart + digit * 5);
                } break;

                case 0x33: { // LD B, Vx (BCD)
                    uint8_t value = V[x];
                    mem[I + 0] = static_cast<uint8_t>(value / 100);
                    mem[I + 1] = static_cast<uint8_t>((value / 10) % 10);
                    mem[I + 2] = static_cast<uint8_t>(value % 10);
                } break;

                case 0x55: { // LD [I], V0..Vx
                    for (uint8_t i = 0; i <= x; ++i) mem[I + i] = V[i];
                    // Some interpreters increment I; many modern ones don't.
                    // Uncomment if you want the "old" behavior:
                    // I = static_cast<uint16_t>(I + x + 1);
                } break;

                case 0x65: { // LD V0..Vx, [I]
                    for (uint8_t i = 0; i <= x; ++i) V[i] = mem[I + i];
                    // Some interpreters increment I; many modern ones don't.
                    // I = static_cast<uint16_t>(I + x + 1);
                } break;

                default:
                    break;
            }
        } break;

        default:
            break;
    }
}