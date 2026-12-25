#include "hooks/hookbase.h"
#include "hooks/createwindowexw.hpp"
#include "hooks/decompress_mzx.hpp"
#include "hooks/load_text_script_wrapper.hpp"
#include "hooks/signatures.h"

#include <cstdarg>
#include <cstdio>

namespace Game {
void log(const char* message, ...) noexcept
{
    FILE* file{};
    if (fopen_s(&file, "WoH_CHS.log", "a") == 0) {
        va_list args;
        va_start(args, message);
        std::vfprintf(file, message, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

bool install() noexcept
{
    try {
        const auto base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
        const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        const auto targets = resolve({base, nt->OptionalHeader.SizeOfImage});
        log("SIG: script=%08lX allocator=%08lX mzx=%08lX", targets.script, targets.allocate, targets.mzx);

        resources = std::make_unique<Resources>(L".", L".");
        log("Chapter images: %zu/4 ready", resources->chapters.size());
        if (!resources->chapterError.empty())
            log("Chapter images disabled: %s", resources->chapterError.c_str());
        log("Script: %zu compressed -> %zu translated, %zu font pages",
            resources->original.size(), resources->translation.size(), resources->fonts.size());
        loadScript = reinterpret_cast<LoadScript>(base + targets.script);
        allocate = reinterpret_cast<Allocate>(base + targets.allocate);
        decompressMZX = reinterpret_cast<DecompressMZX>(base + targets.mzx);

        Transaction transaction;
        transaction.attach(loadScript, replaceScript);
        transaction.attach(decompressMZX, replaceFont);
        auto result = transaction.commit();
        if (!result) {
            log("Hooks installed");
            return true;
        }
        log("Detours failed: %ld", result);
    } catch (const std::exception& error) {
        log("Patch disabled: %s", error.what());
    }
    resources.reset();
    return false;
}
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH && !DetourIsHelperProcess()) {
        DetourRestoreAfterWith();
        Game::Transaction transaction;
        transaction.attach(Game::createWindow, Game::onWindow);
        auto status = transaction.commit();
        Game::log("WoH CHS window hook: %ld", status);
    }
    return TRUE;
}

extern "C" __declspec(dllexport) int WINAPI KurikoPatches() { return 0; }
