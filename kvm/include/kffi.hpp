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

    void addSearchPath(
        const std::string& path
    ) {
        if (!path.empty()) {
            librarySearchPaths.push_back(path);
        }
    }

    void invoke(
        const FunctionInfo& function,
        ffi_type* returnType,
        std::vector<ffi_type*>& argumentTypes,
        void** arguments,
        void* result
    );

    void invokeVariadic(
        const FunctionInfo& function,
        ffi_type* returnType,
        std::vector<ffi_type*>& fixedArgumentTypes,
        std::vector<ffi_type*>& variadicArgumentTypes,
        void** arguments,
        std::size_t fixedArgumentCount,
        void* result
    );

    void* loadLibrary(
        const std::string& path
    );

    void unloadLibrary(
        const std::string& path
    );

    void* resolveSymbol(
        const std::string& libraryPath,
        const std::string& functionName
    );

private:
    using LibraryHandle = void*;

    std::unordered_map<
        std::string,
        LibraryHandle
    > libraries;

    std::vector<std::string> librarySearchPaths;

    LibraryHandle getLibrary(
        const std::string& path
    );

    void* getSymbol(
        const std::string& libraryPath,
        const std::string& functionName
    );

    void invokeCif(
        void* function,
        ffi_type* returnType,
        std::vector<ffi_type*>& argumentTypes,
        void** arguments,
        void* result
    );

    void invokeVariadicCif(
        void* function,
        ffi_type* returnType,
        std::vector<ffi_type*>& fixedArgumentTypes,
        std::vector<ffi_type*>& variadicArgumentTypes,
        void** arguments,
        std::size_t fixedArgumentCount,
        void* result
    );
};