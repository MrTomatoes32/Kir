#include "kffi.hpp"

#include <dlfcn.h>

#include <cstdlib>
#include <stdexcept>
#include <string>

KFFI::KFFI() = default;

KFFI::~KFFI() {
    for (auto& [path, handle] : libraries) {
        if (handle != nullptr) {
            dlclose(handle);
        }
    }
}

void* KFFI::getLibrary(
    const std::string& path
) {
    std::string libraryPath = path;

    if (libraryPath.empty()) {
        const char* kirHome =
            std::getenv("KIR_HOME");

        if (kirHome == nullptr || *kirHome == '\0') {
            throw std::runtime_error(
                "KFFI: KIR_HOME is not set"
            );
        }

        libraryPath =
            std::string(kirHome) +
            "/lib/libkir.so";
    }

    auto it =
        libraries.find(libraryPath);

    if (
        it != libraries.end()
    ) {
        return it->second;
    }

    void* handle =
        dlopen(
            libraryPath.c_str(),
            RTLD_LAZY
        );

    if (handle == nullptr) {
        const char* error =
            dlerror();

        throw std::runtime_error(
            "KFFI: failed to load library '" +
            libraryPath +
            "': " +
            (
                error != nullptr
                    ? error
                    : "unknown error"
            )
        );
    }

    libraries.emplace(
        libraryPath,
        handle
    );

    return handle;
}

void* KFFI::getSymbol(
    const std::string& libraryPath,
    const std::string& functionName
) {
    void* handle =
        getLibrary(
            libraryPath
        );

    dlerror();

    void* symbol =
        dlsym(
            handle,
            functionName.c_str()
        );

    const char* error =
        dlerror();

    if (error != nullptr) {
        throw std::runtime_error(
            "KFFI: symbol '" +
            functionName +
            "' not found in '" +
            libraryPath +
            "': " +
            error
        );
    }

    return symbol;
}

void KFFI::invoke(
    const FunctionInfo& function,
    ffi_type* returnType,
    std::vector<ffi_type*>& argumentTypes,
    void** arguments,
    void* result
) {
    if (!function.isExtern) {
        throw std::runtime_error(
            "KFFI: function is not extern"
        );
    }

    if (
        argumentTypes.size() !=
        function.parameterCount
    ) {
        throw std::runtime_error(
            "KFFI: argument type count mismatch"
        );
    }

    if (
        function.parameterTypes.size() !=
        function.parameterCount
    ) {
        throw std::runtime_error(
            "KFFI: function parameter metadata mismatch"
        );
    }

    void* symbol =
        getSymbol(
            function.externLibraryPath,
            function.name
        );

    ffi_cif cif;

    const ffi_status status =
        ffi_prep_cif(
            &cif,
            FFI_DEFAULT_ABI,
            static_cast<unsigned int>(
                argumentTypes.size()
            ),
            returnType,
            argumentTypes.empty()
                ? nullptr
                : argumentTypes.data()
        );

    if (status != FFI_OK) {
        throw std::runtime_error(
            "KFFI: ffi_prep_cif failed for '" +
            function.name +
            "'"
        );
    }

    ffi_call(
        &cif,
        reinterpret_cast<void (*)()>(
            symbol
        ),
        result,
        arguments
    );
}