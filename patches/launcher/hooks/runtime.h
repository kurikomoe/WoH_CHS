#pragma once

#include "resources.h"

#include <cstring>
#include <memory>

namespace Game {
inline std::unique_ptr<Resources> resources;
void log(const char* format, ...) noexcept;
bool install() noexcept;
}
