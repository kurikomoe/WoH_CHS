#include "hooks/decompress_mzx.hpp"
#include "hooks/load_text_script_wrapper.hpp"
#include "hooks/signatures.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <stdexcept>

using namespace Game;

void Game::log(const char*, ...) noexcept {}

void require(bool test, const char* message)
{
    if (!test) throw std::runtime_error(message);
}

void expectFailure(std::span<const uint8_t> image)
{
    try {
        resolve(image);
    } catch (const std::runtime_error&) {
        return;
    }
    throw std::runtime_error("unexpected signature match");
}

void testSignatures(const wchar_t* path)
{
    // Map the checked-in analysis fixture as data, never invoke its entry point.
    auto handle = LoadLibraryExW(path, nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE | LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE);
    require(handle != nullptr, "cannot map old WoH.exe");
    const auto base = reinterpret_cast<const uint8_t*>(reinterpret_cast<uintptr_t>(handle) & ~uintptr_t(3));
    const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    std::vector<uint8_t> image(nt->OptionalHeader.SizeOfImage);
    std::memcpy(image.data(), base, nt->OptionalHeader.SizeOfHeaders);
    auto section = IMAGE_FIRST_SECTION(nt);
    for (unsigned n = 0; n < nt->FileHeader.NumberOfSections; ++n, ++section) {
        if (!(section->Characteristics & IMAGE_SCN_MEM_READ)) continue;
        auto rva = section->VirtualAddress;
        std::memcpy(image.data() + rva, base + rva, section->Misc.VirtualSize);
    }
    FreeLibrary(handle);

    auto targets = resolve(image);
    require(targets.script == 0xc5670 && targets.allocate == 0x17d8fc && targets.mzx == 0x15ee40,
            "legacy SIG returned wrong targets");
    expectFailure(std::span(image).first(64));

    // Perturb only the call displacement. It must be decoded, not hard-coded.
    auto edited = image;
    const int32_t direct = 0x17d60c - 0xc58fb;
    std::memcpy(edited.data() + 0xc58f7, &direct, sizeof direct);
    require(resolve(edited).allocate == 0x17d60c, "stale relative target");
    ++edited[0xc58f7];
    expectFailure(edited); // points inside the allocator
    edited = image;
    edited[0xc58ea] ^= 1;
    expectFailure(edited);
    edited = image;
    std::copy_n(edited.begin() + 0xc58ea, 28, edited.begin() + 0x2000);
    expectFailure(edited);
    edited = image;
    edited[0x15ee8d] ^= 1;
    expectFailure(edited);

    // Different compiler, same ABI. Use a different offset inside the function.
    constexpr uint8_t modern[] = {
        0x8b,0x94,0x24,0x80,1,0,0, 0x83,0xfa,8, 0x0f,0x82,0x8d,2,0,0,
        0x41,0x81,0x39,'M','Z','X','0', 0x0f,0x85,0x80,2,0,0
    };
    std::copy_n(modern, sizeof modern, edited.begin() + 0x15eea0);
    require(resolve(edited).mzx == targets.mzx, "modern MZX SIG failed");
    std::copy_n(modern, sizeof modern, image.begin() + 0x15ef00);
    expectFailure(image); // Both variants at once are ambiguous.
    std::puts("PASS: legacy PE, relative call, MZX variants, truncation, missing/duplicate SIGs");
}

void testChapters(const std::filesystem::path& assets)
{
    require(resources->chapters.size() == 4, "missing chapter overlays");
    auto word = [](const auto& data, size_t pos) {
        return uint8_t(data.at(pos)) + 256u * uint8_t(data.at(pos + 1));
    };
    auto entry = [&](const auto& data, size_t index) {
        const auto pos = 8 + index * 8;
        auto start = 8 + 8 * word(data, 6) + 2048 * word(data, pos) + word(data, pos + 2);
        auto size = word(data, pos + 6);
        require(start + size <= data.size(), "chapter tile out of bounds");
        return std::string_view(data.data() + start, size);
    };
    for (auto& chapter : resources->chapters) {
        const auto name = std::format("img{:04}.mzp", chapter.id);
        std::ifstream file(assets / "chapters" / name, std::ios::binary);
        std::vector<char> patch(std::istreambuf_iterator<char>{file}, {});
        const auto& original = chapter.original;
        const auto& result = chapter.translated;
        const auto count = word(original, 6);
        require(word(result, 6) == count && entry(result, 0).substr(0, 16) ==
                entry(original, 0).substr(0, 16), "chapter atlas resized");
        for (unsigned i = 1; i < count; ++i) {
            const auto& expected = i >= 41 && i <= 60 ? patch : original;
            require(entry(result, i) == entry(expected, i), "wrong chapter tile");
            require(entry(result, 0).at(15 + i) == entry(expected, 0).at(15 + i),
                    "wrong chapter tile visibility");
        }
        require(mergeChapter(patch, patch) == patch, "old atlas round-trip failed");
        auto size = static_cast<uint32_t>(original.size());
        require(resources->findChapter(original.data(), size) == &chapter, "missed chapter");
        loadScript = [](void**, uint32_t*, const void* src, uint32_t len, uintptr_t id, uintptr_t) {
            for (const auto& item : resources->chapters)
                if (uintptr_t(item.id) == id && item.translated.data() == src &&
                    item.translated.size() == len) return 0;
            return 2;
        };
        require(!replaceScript(nullptr, nullptr, original.data(), size, chapter.id, 0), "wrong decoder call");
        auto invalid = original;
        invalid[8] ^= 1;
        require(!resources->findChapter(invalid.data(), size), "accepted unrelated image");
        try {
            mergeChapter(invalid, patch);
            throw std::logic_error("accepted invalid MZP offset");
        } catch (const std::runtime_error&) {}
        std::printf("PASS: %s, %u tiles, visibility and dispatch\n", name.c_str(), count - 1);
    }
}

void testResources(const wchar_t* dir, const wchar_t* assets)
{
    resources = std::make_unique<Resources>(dir, assets);
    const auto& data = *resources;
    auto input = data.original;
    auto size = static_cast<uint32_t>(input.size());
    loadScript = [](void**, uint32_t*, const void*, uint32_t, uintptr_t, uintptr_t) { return 2; };
    Game::allocate = [](size_t bytes) -> void* { return new char[bytes]; };
    void* output = nullptr;
    uint32_t length = 0;
    require(!replaceScript(&output, &length, input.data(), size, 0, 0), "missed actual zc script");
    std::unique_ptr<char[]> text(static_cast<char*>(output));
    require(length == data.translation.size() && text[length] == 0 &&
            !std::memcmp(text.get(), data.translation.data(), length), "invalid script output");
    input.back() ^= 1;
    require(replaceScript(&output, &length, input.data(), size, 0, 0) == 2,
            "accepted unrelated script of same size");
    require(data.fonts.size() == 50, "missing font pages");
    decompressMZX = [](void**, uint32_t*, uint32_t*, const void*, uint32_t bytes) {
        return bytes == 256 ? 0 : -1;
    };
    std::vector<char> pixels(pageSize);
    output = pixels.data();
    uint32_t capacity = static_cast<uint32_t>(pixels.size());
    for (auto it = data.fonts.rbegin(); it != data.fonts.rend(); ++it) {
        auto sig = it->signature;
        length = capacity;
        require(!replaceFont(&output, &capacity, &length, sig.data(), 256) &&
                pixels == it->pixels, "wrong font output");
        pixels.front() ^= 1;
        length = capacity - 1;
        replaceFont(&output, &capacity, &length, sig.data(), 256);
        require(pixels.front() != it->pixels.front(), "overwrote short MZX output");
        require(!data.findFont(sig.data(), 255), "accepted short MZX buffer");
        sig.back() ^= 1;
        require(!data.findFont(sig.data(), 256), "accepted unrelated page");
    }
    std::printf("PASS: %u script bytes, %zu translation bytes, %zu font pages\n",
                size, data.translation.size(), data.fonts.size());
    testChapters(assets);
}

int wmain(int argc, wchar_t** argv)
{
    try {
        require(argc >= 2 && argc <= 4, "Usage: woh_tests <old analysis exe> [game directory [patch directory]]");
        testSignatures(argv[1]);
        if (argc >= 3) testResources(argv[2], argc == 4 ? argv[3] : argv[2]);
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
}
