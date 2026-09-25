#pragma once

#include "bytecode.hpp"

#include <string>
#include <vector>

struct ModuleInfo {
    std::string moduleName;
    std::vector<FunctionInfo> functions;
    std::vector<ClassInfo> classes;
    std::vector<EnumInfo> enums;
};