#include "resources.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace Game {
namespace {
using Buffer = std::vector<char>;

// These four title atlases store 4 x 5 tiles per language. ZC is the third
// strip. Entry 0 is the image metadata and a byte of visibility per tile.
constexpr size_t strip = 20;
constexpr size_t firstZc = 1 + 2 * strip;
constexpr size_t afterZc = firstZc + strip;
constexpr size_t infoSize = 16;
constexpr size_t sector = 2048;

struct Descriptor {
    uint16_t sectors, offset, sizeSectors, size;
};
static_assert(sizeof(Descriptor) == 8);

struct Atlas {
    const Buffer& data;
    size_t count;
    size_t start;
    std::vector<size_t> offsets;

    explicit Atlas(const Buffer& bytes) : data(bytes) {
        if (data.size() < 8 || std::memcmp(data.data(), "mrgd00", 6))
            throw std::runtime_error("not a chapter MZP");
        uint16_t n;
        std::memcpy(&n, data.data() + 6, 2);
        count = n;
        start = 8 + count * sizeof(Descriptor);
        if ((count != 81 && count != 101) || data.size() < start + infoSize + count - 1)
            throw std::runtime_error("unsupported chapter atlas");
        uint16_t geometry[8];
        std::memcpy(geometry, data.data() + start, infoSize);
        if (geometry[0] != 2048 || geometry[1] != (count - 1) / 4 * 256 ||
            geometry[2] != 512 || geometry[3] != 256 || geometry[4] != 4 ||
            geometry[5] != (count - 1) / 4 || geometry[6] != 12 || geometry[7] != 0x111)
            throw std::runtime_error("unexpected chapter tile layout");

        size_t previousEnd = start;
        for (size_t i = 0; i < count; ++i) {
            Descriptor d;
            std::memcpy(&d, data.data() + 8 + i * sizeof d, sizeof d);
            const auto pos = start + d.sectors * sector + d.offset;
            // All tiles in these title cards fit in the low 16-bit size field.
            if (d.offset >= sector || !d.sizeSectors || d.sizeSectors > 32 ||
                pos < previousEnd || pos + d.size > data.size() ||
                (!i && (pos != start || d.size != infoSize + count - 1)) ||
                (i && (d.size < 8 || std::memcmp(data.data() + pos, "MZX0\x20\x04\x02\x00", 8))))
                throw std::runtime_error("invalid chapter tile descriptor");
            offsets.push_back(pos);
            previousEnd = pos + d.size;
        }
        offsets.push_back(data.size());
    }
};
}

Buffer mergeChapter(const Buffer& original, const Buffer& patch)
{
    Atlas game(original), translated(patch);
    Buffer result(original.begin(), original.begin() + game.offsets[1]);
    // Preserve the game's dimensions and all other language strips (including
    // Korean on 1.2). Some previously transparent tiles now contain lettering.
    std::copy_n(patch.data() + translated.start + infoSize + firstZc - 1, strip,
                result.data() + game.start + infoSize + firstZc - 1);
    for (size_t i = 1; i < game.count; ++i) {
        auto& src = i >= firstZc && i < afterZc ? translated : game;
        const auto offset = result.size() - game.start;
        const auto slot = 8 + i * sizeof(Descriptor);
        Descriptor d;
        std::memcpy(&d, src.data.data() + slot, sizeof d);
        d.sectors = static_cast<uint16_t>(offset / sector);
        d.offset = static_cast<uint16_t>(offset % sector);
        std::memcpy(result.data() + slot, &d, sizeof d);
        result.insert(result.end(), src.data.begin() + src.offsets[i],
                      src.data.begin() + src.offsets[i + 1]);
    }
    return result;
}
}
