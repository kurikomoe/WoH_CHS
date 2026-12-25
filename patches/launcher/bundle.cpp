#include "bundle.h"

#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <format>
#include <stdexcept>
#include <system_error>
#include <vector>

namespace {
bool validGame(std::vector<BYTE>& bytes)
{
    std::array<BYTE, 32> hash{};
    BCRYPT_ALG_HANDLE alg{};
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0)))
        return false;
    const auto status = BCryptHash(alg, nullptr, 0, bytes.data(), static_cast<ULONG>(bytes.size()),
                                   hash.data(), static_cast<ULONG>(hash.size()));
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!BCRYPT_SUCCESS(status)) return false;

    std::string hex;
    for (auto b : hash) hex += std::format("{:02x}", b);
    return hex == WOH_GAME_SHA256;
}
}

RuntimeFile::RuntimeFile(const std::filesystem::path& path) : path_(path)
{
    const auto module = GetModuleHandleW(nullptr);
    const auto info = FindResourceW(module, L"WOH_STEAM_EXE_V1", MAKEINTRESOURCEW(10)); // RT_RCDATA
    const DWORD size = info ? SizeofResource(module, info) : 0;
    const auto bytes = info ? LockResource(LoadResource(module, info)) : nullptr;
    if (!bytes || !size || size > 128 * 1024 * 1024)
        throw std::runtime_error("Invalid game resource");

    // CREATE_NEW avoids truncating any pre-existing file, including a running game.
    std::vector<BYTE> copy(size);
    auto file = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                            CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        throw std::system_error(GetLastError(), std::system_category());
    DWORD count{};
    const bool ok = WriteFile(file, bytes, size, &count, nullptr) && count == size &&
                    SetFilePointerEx(file, {}, nullptr, FILE_BEGIN) &&
                    ReadFile(file, copy.data(), size, &count, nullptr) && count == size;
    CloseHandle(file);
    try {
        if (!ok || !validGame(copy))
            throw std::runtime_error("Game verification failed");
    } catch (...) {
        DeleteFileW(path_.c_str());
        throw;
    }
}

RuntimeFile::~RuntimeFile()
{
    DeleteFileW(path_.c_str());
}
