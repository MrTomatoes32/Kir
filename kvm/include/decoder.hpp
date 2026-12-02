#pragma once

#include "bytecode.hpp"

#include <filesystem>

Bytecode readBytecode(
    const std::filesystem::path& path
);