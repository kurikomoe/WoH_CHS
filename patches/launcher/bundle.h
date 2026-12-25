#pragma once

#include <filesystem>

// Keep the temporary game executable alive until the game process exits.
class RuntimeFile {
    std::filesystem::path path_;
public:
    explicit RuntimeFile(const std::filesystem::path& path);
    RuntimeFile(const RuntimeFile&) = delete;
    RuntimeFile& operator=(const RuntimeFile&) = delete;
    ~RuntimeFile();
};
