#pragma once

#include "bytecode.hpp"

#include <ffi.h>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

class KFFI {
public:
    KFFI();
    ~KFFI();

    KFFI(const KFFI&) = delete;
    KFFI& operator=(const KFFI&) = delete;

    void invoke(
        const FunctionInfo& function,
        ffi_type* returnType,
        std::vector<ffi_type*>& argumentTypes,
        void** arguments,
        void* result
    );

private:
    std::unordered_map<std::string, void*> libraries;

    void* getLibrary(
        const std::string& path
    );

    void* getSymbol(
        const std::string& libraryPath,
        const std::string& functionName
    );
};