#pragma once

#include "bytecode.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct LoadedModule {
    Bytecode bytecode;
    std::filesystem::path path;
};

class Linker {
public:
    std::size_t load(
        const std::filesystem::path& path
    );

    Bytecode link(
        std::size_t rootModule
    ) const;

private:
    std::vector<LoadedModule> modules;

    std::unordered_map<
        std::string,
        std::size_t
    > moduleIndices;

    std::unordered_set<std::string> loading;
};