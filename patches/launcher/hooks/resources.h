#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace Game {
constexpr size_t pageSize = 1024 * 1024;
struct Font {
    int index;
    std::array<char, 256> signature;
    std::vector<char> pixels;
};

struct Chapter {
    int id;
    std::vector<char> original;
    std::vector<char> translated;
};

std::vector<char> mergeChapter(const std::vector<char>& original, const std::vector<char>& patch);

struct Resources {
    std::vector<char> original;
    std::vector<char> translation;
    std::vector<Font> fonts;
    std::vector<Chapter> chapters;
    std::string chapterError;

    Resources(const std::filesystem::path& game, const std::filesystem::path& assets);
    bool isScript(const void* data, uint32_t size) const;
    const Chapter* findChapter(const void* data, uint32_t size) const;
    const Font* findFont(const void* data, uint32_t size) const;
};
}
