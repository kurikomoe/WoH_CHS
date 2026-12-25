#include "resources.h"
#include "../data/remapped.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <fstream>
#include <stdexcept>
#include <string_view>

namespace Game {
namespace {
namespace fs = std::filesystem;
struct HfaHeader {
    char magic[12];
    uint32_t count;
};
struct Entry {
    char name[96];
    uint32_t offset, size;
    char reserved[24];
};
static_assert(sizeof(HfaHeader) == 16 && sizeof(Entry) == 128);

class Archive {
    std::ifstream file;
    std::vector<Entry> entries;
    size_t dataStart;
public:
    explicit Archive(const fs::path& path) : file(path, std::ios::binary) {
        HfaHeader header{};
        if (!file.read(reinterpret_cast<char*>(&header), sizeof header) ||
            std::memcmp(header.magic, "HUNEXGGEFA10", 12) || header.count > 65536)
            throw std::runtime_error("invalid archive: " + path.filename().string());
        entries.resize(header.count);
        const auto length = sizeof(Entry) * entries.size();
        if (!file.read(reinterpret_cast<char*>(entries.data()), length))
            throw std::runtime_error("short HFA directory");
        dataStart = sizeof header + length;
    }

    std::vector<char> load(std::string_view name) {
        for (const auto& e : entries) {
            if (name.size() >= sizeof e.name || e.name[name.size()] ||
                std::memcmp(e.name, name.data(), name.size())) continue;
            if (!e.size || e.size > 16 * pageSize) break;
            std::vector<char> result(e.size);
            file.seekg(dataStart + e.offset);
            if (file.read(result.data(), e.size)) return result;
            break;
        }
        throw std::runtime_error("invalid HFA entry: " + std::string(name));
    }
};

std::vector<char> loadFile(const fs::path& path, size_t required = 0)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const auto length = file.tellg();
    if (length <= 0 || length > 16 * pageSize || (required && size_t(length) != required))
        throw std::runtime_error("missing or invalid " + path.filename().string());
    std::vector<char> bytes(static_cast<size_t>(length));
    file.seekg(0);
    if (!file.read(bytes.data(), length)) throw std::runtime_error("short read");
    return bytes;
}

std::string fontName(int index)
{
    if (index <= 2) return std::format("FONT_zc_H{:02}.mzp", index - 1);
    if (index <= 37) return std::format("FONT_zc_{:03}.mzp", index - 3);
    return std::format("FONT_zc_font3_{:02}.mzp", index - 41);
}
}

Resources::Resources(const fs::path& dir, const fs::path& assets)
{
    original = Archive(dir / "data00200.hfa").load("script_text_zc.ctd");
    if (original.size() < 48 || std::memcmp(original.data(), "LenZuCompressor", 16))
        throw std::runtime_error("unknown script format");

    const auto folder = assets / "fonts";
    if (fs::exists(folder / "remapped.txt")) {
        translation = loadFile(folder / "remapped.txt");
    } else {
        const auto& embedded = bin2cpp::getRemappedTxtFile();
        translation.assign(embedded.getBuffer(), embedded.getBuffer() + embedded.getSize());
    }
    if (std::count(translation.begin(), translation.end(), '\n') != 24134 ||
        std::find(translation.begin(), translation.end(), '\0') != translation.end())
        throw std::runtime_error("invalid remapped.txt");

    Archive archive(dir / "data00100.hfa");
    for (int i = 1; i <= 53; ++i) {
        if (i >= 38 && i <= 40) continue; // Original italic pages
        auto mzp = archive.load(fontName(i));
        if (mzp.size() < 24 || std::memcmp(mzp.data(), "mrgd00\x02\x00", 8))
            throw std::runtime_error("invalid MZP");
        // Second MZP descriptor: sector and byte offset relative to end of table.
        uint16_t offset[2];
        std::memcpy(offset, mzp.data() + 16, sizeof offset);
        size_t pos = 24 + size_t(offset[0]) * 2048 + offset[1];
        Font font{i};
        if (pos + font.signature.size() > mzp.size() ||
            std::memcmp(mzp.data() + pos, "MZX0\x00\x00\x10\x00", 8))
            throw std::runtime_error("invalid MZX font page");
        std::memcpy(font.signature.data(), mzp.data() + pos, font.signature.size());
        if (findFont(font.signature.data(), static_cast<uint32_t>(font.signature.size())))
            throw std::runtime_error("ambiguous font signature");
        font.pixels = loadFile(folder / std::format("font_replace-{}.bin", i), pageSize);
        fonts.push_back(std::move(font));
    }

    // Optional title art must not disable the script if the game changes atlas layout.
    try {
        if (!fs::is_directory(assets / "chapters")) return;
        Archive images(dir / "data02000.hfa");
        for (int id : {416, 417, 420, 421}) {
            auto name = std::format("img{:04}.mzp", id);
            auto originalImage = images.load(name);
            auto patch = loadFile(assets / "chapters" / name);
            auto merged = mergeChapter(originalImage, patch);
            chapters.push_back({id, std::move(originalImage), std::move(merged)});
        }
    } catch (const std::runtime_error& error) {
        chapters.clear();
        chapterError = error.what();
    }
}

const Chapter* Resources::findChapter(const void* data, uint32_t size) const
{
    for (const auto& image : chapters) {
        if (data && image.original.size() == size && !std::memcmp(data, image.original.data(), size))
            return &image;
    }
    return nullptr;
}

bool Resources::isScript(const void* data, uint32_t size) const
{
    return data && size == original.size() && !std::memcmp(data, original.data(), size);
}

const Font* Resources::findFont(const void* data, uint32_t size) const
{
    if (!data || size < sizeof(Font::signature) || std::memcmp(data, "MZX0\x00\x00\x10\x00", 8))
        return nullptr;
    for (const auto& font : fonts)
        if (!std::memcmp(data, font.signature.data(), font.signature.size())) return &font;
    return nullptr;
}
}
