#pragma once

#include "runtime.h"

namespace Game {
using LoadScript = int32_t(__fastcall*)(void**, uint32_t*, const void*, uint32_t, uintptr_t, uintptr_t);
using Allocate = void*(__cdecl*)(size_t);
inline LoadScript loadScript;
inline Allocate allocate;

// The LenZu success branch writes both outputs and transfers ownership to the
// caller. Use the same allocator, without decoding and leaking the old buffer.
inline int32_t __fastcall replaceScript(void** out, uint32_t* length, const void* src,
                                       uint32_t size, uintptr_t a5, uintptr_t a6)
{
    // This dispatcher handles both mrgd00 images and LenZu scripts. Keep the
    // image decoder and all output allocation in the game.
    if (const auto* chapter = resources->findChapter(src, size)) {
        const auto& image = chapter->translated;
        auto status = loadScript(out, length, image.data(), static_cast<uint32_t>(image.size()), a5, a6);
        log("img%04d.mzp: decoder status %d", chapter->id, status);
        return status;
    }
    if (out && length && resources->isScript(src, size)) {
        const auto& text = resources->translation;
        constexpr size_t padding = 100;
        auto buffer = static_cast<char*>(allocate(text.size() + padding));
        if (buffer) {
            std::memcpy(buffer, text.data(), text.size());
            std::memset(buffer + text.size(), 0, padding);
            *out = buffer;
            *length = static_cast<uint32_t>(text.size());
            log("script_text_zc.ctd replaced");
            return 0;
        }
    }
    return loadScript(out, length, src, size, a5, a6);
}
}
