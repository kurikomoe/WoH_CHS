#pragma once

#include <windows.h>
#include <span>
#include <cstdint>

namespace Game {
struct Targets {
    DWORD script;
    DWORD allocate;
    DWORD mzx;
};

// All offsets are relative to a mapped AMD64 image, including in offline tests.
Targets resolve(std::span<const uint8_t> image);
}
