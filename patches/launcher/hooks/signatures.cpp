#include "signatures.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace Game {
namespace {
using Bytes = std::span<const uint8_t>;
constexpr int any = -1;

// LenZu wrapper: select the decoded size, call the game's new[], retain the result.
constexpr int scriptAlloc[] = {
    0x8b,0x44,0x24,any, 0x85,0xc0, 0x0f,0x45,0xd8, 0x48,0x63,0xcb,
    0xe8,any,any,any,any, 0x48,0x8b,0xf8, 0x48,0x8b,0xd8, 0x48,0x89,0x44,0x24,any
};
// Success branch writes the pointer to *rcx and the length to *rdx.
constexpr int scriptOutput[] = {
    0x49,0x89,0x3f, 0x41,0x89,0x04,0x24, 0x48,0x8b,0xfe,
    0xeb,0x05, 0xbe,0x09,0x00,0x00,0x80
};
// Size argument on the stack, followed by the MZX0 magic check in r9.
constexpr int mzxMagic[] = {
    0x8b,0x94,0x24,any,any,0,0, 0x83,0xfa,0x08, 0x0f,0x82,any,any,any,any,
    0x41,0x81,0x39,0x4d,0x5a,0x58,0x30, 0x0f,0x85,any,any,any,any
};
// Earlier compiler loads the magic via RIP instead of an immediate.
constexpr int mzxLegacy[] = {
    0x41,0x83,0xfd,0x08, 0x73,0x0a, 0xb8,0x04,0,0,0x80, 0xe9,any,any,any,any,
    0x48,0x8b,0x54,0x24,any, 0x8b,0x02, 0x3b,0x05,any,any,any,any, 0x75,any
};

template<class T>
T read(Bytes image, size_t pos)
{
    if (pos > image.size() || sizeof(T) > image.size() - pos)
        throw std::runtime_error("truncated PE");
    T value;
    std::memcpy(&value, image.data() + pos, sizeof value);
    return value;
}

size_t findUnique(Bytes code, std::span<const int> sig)
{
    const auto matches = [](uint8_t b, int expected) { return expected == any || b == expected; };
    auto pos = std::search(code.begin(), code.end(), sig.begin(), sig.end(), matches);
    if (pos == code.end()) return std::dynamic_extent;
    if (std::search(pos + 1, code.end(), sig.begin(), sig.end(), matches) != code.end())
        throw std::runtime_error("ambiguous signature");
    return pos - code.begin();
}
}

Targets resolve(Bytes image)
{
    auto dos = read<IMAGE_DOS_HEADER>(image, 0);
    if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0)
        throw std::runtime_error("invalid DOS header");
    auto nt = read<IMAGE_NT_HEADERS64>(image, dos.e_lfanew);
    auto& opt = nt.OptionalHeader;
    if (nt.Signature != IMAGE_NT_SIGNATURE || nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        opt.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC || opt.SizeOfImage > image.size() ||
        opt.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXCEPTION)
        throw std::runtime_error("invalid x64 PE");
    image = image.first(opt.SizeOfImage);
    const auto sections = dos.e_lfanew + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) +
                          nt.FileHeader.SizeOfOptionalHeader;
    DWORD start = 0;
    Bytes code;
    for (unsigned i = 0; i < nt.FileHeader.NumberOfSections; ++i) {
        auto s = read<IMAGE_SECTION_HEADER>(image, sections + i * sizeof(IMAGE_SECTION_HEADER));
        if (std::memcmp(s.Name, ".text", 6) != 0) continue;
        if (!(s.Characteristics & IMAGE_SCN_MEM_EXECUTE) || s.VirtualAddress > image.size() ||
            s.Misc.VirtualSize > image.size() - s.VirtualAddress || !code.empty())
            throw std::runtime_error("invalid .text section");
        start = s.VirtualAddress;
        code = image.subspan(start, s.Misc.VirtualSize);
    }
    if (code.empty()) throw std::runtime_error("missing .text");

    // Find the function enclosing an interior signature via the x64 exception table.
    // This remains valid when prologue or stack-frame lengths change.
    const auto& table = opt.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    if (table.VirtualAddress > image.size() || table.Size > image.size() - table.VirtualAddress ||
        table.Size % sizeof(RUNTIME_FUNCTION))
        throw std::runtime_error("invalid exception table");
    auto enclosing = [&](size_t offset, size_t length) {
        for (size_t i = 0; i < table.Size; i += sizeof(RUNTIME_FUNCTION)) {
            auto f = read<RUNTIME_FUNCTION>(image, table.VirtualAddress + i);
            if (f.BeginAddress >= start && f.BeginAddress <= start + offset &&
                f.EndAddress >= start + offset + length && f.EndAddress <= start + code.size())
                return f;
        }
        throw std::runtime_error("signature outside function");
    };
    auto relative = [&](size_t next) {
        int64_t target = int64_t(start + next) + read<int32_t>(code, next - 4);
        if (target < 0 || target >= int64_t(image.size()))
            throw std::runtime_error("invalid relative target");
        return static_cast<DWORD>(target);
    };

    auto alloc = findUnique(code, scriptAlloc);
    if (alloc == std::dynamic_extent) throw std::runtime_error("script allocation SIG missing");
    auto script = enclosing(alloc, std::size(scriptAlloc));
    auto tail = code.subspan(alloc, script.EndAddress - start - alloc);
    if (findUnique(tail, scriptOutput) == std::dynamic_extent)
        throw std::runtime_error("script output SIG missing");
    const auto allocate = relative(alloc + 17); // instruction immediately after E8 rel32
    if (allocate < start || allocate >= start + code.size())
        throw std::runtime_error("allocator outside .text");
    // In both observed builds new[] is a JMP thunk. Also accept a direct call,
    // but never call an address in the middle of an unrelated function.
    auto entry = allocate;
    if (image[entry] == 0xe9)
        entry = relative(entry - start + 5);
    if (entry < start || entry >= start + code.size() || enclosing(entry - start, 1).BeginAddress != entry)
        throw std::runtime_error("invalid allocator entry");

    auto modern = findUnique(code, mzxMagic);
    auto legacy = findUnique(code, mzxLegacy);
    if ((modern == std::dynamic_extent) == (legacy == std::dynamic_extent))
        throw std::runtime_error("MZX SIG missing or ambiguous");
    if (legacy != std::dynamic_extent && read<DWORD>(image, relative(legacy + 29)) != 0x30585a4d)
        throw std::runtime_error("invalid MZX magic");
    auto mzx = modern != std::dynamic_extent ? enclosing(modern, std::size(mzxMagic))
                                             : enclosing(legacy, std::size(mzxLegacy));
    if (script.BeginAddress == mzx.BeginAddress)
        throw std::runtime_error("overlapping signatures");
    return {script.BeginAddress, allocate, mzx.BeginAddress};
}
}
