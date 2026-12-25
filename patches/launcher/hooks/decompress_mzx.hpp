#pragma once

#include "runtime.h"

namespace Game {
using DecompressMZX = int32_t(__fastcall*)(void**, uint32_t*, uint32_t*, const void*, uint32_t);
inline DecompressMZX decompressMZX;

inline int32_t __fastcall replaceFont(void** out, uint32_t* capacity, uint32_t* written,
                                      const void* src, uint32_t size)
{
    auto font = resources->findFont(src, size);
    auto result = decompressMZX(out, capacity, written, src, size);
    if (font && result == 0 && out && *out && capacity && *capacity >= pageSize &&
        written && *written == pageSize) {
        std::memcpy(*out, font->pixels.data(), pageSize);
        log("font_replace-%d.bin", font->index);
    }
    return result;
}
}
