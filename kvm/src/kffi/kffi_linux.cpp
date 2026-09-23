#include "kffi/kffi.hpp"

#include <dlfcn.h>

#include <stdexcept>

KFFI::KFFI() = default;

KFFI::~KFFI() {
    for (auto& [path, handle] : libraries) {
        if (handle) {
            dlclose(handle);
        }
    }
}

void KFFI::invoke(
    const FunctionInfo& function,
    ffi_type* returnType,
    const std::vector<ffi_type*>& argumentTypes,
    void** arguments,
    void* result
) {
    if (!function.isExtern) {
        throw std::runtime_error(
            "KFFI: function is not extern"
        );
    }

    if (argumentTypes.size() != function.parameterCount) {
        throw std::runtime_error(
            "KFFI: argument type count mismatch"
        );
    }

    if (function.parameterTypes.size() != function.parameterCount) {
        throw std::runtime_error(
            "KFFI: function parameter metadata mismatch"
        );
    }

    void* symbol = getSymbol(
        function.externLibraryPath,
        function.name
    );

    ffi_cif cif;

    ffi_status status = ffi_prep_cif(
        &cif,
        FFI_DEFAULT_ABI,
        static_cast<unsigned int>(argumentTypes.size()),
        returnType,
        argumentTypes.data()
    );

    if (status != FFI_OK) {
        throw std::runtime_error(
            "KFFI: ffi_prep_cif failed for " +
            function.name
        );
    }

    ffi_call(
        &cif,
        reinterpret_cast<void (*)()>(symbol),
        result,
        arguments
    );
}

void* KFFI::getLibrary(const std::string& path) {
    auto it = libraries.find(path);

    if (it != libraries.end()) {
        return it->second;
    }

    void* handle = dlopen(
        path.empty() ? nullptr : path.c_str(),
        RTLD_LAZY
    );

    if (!handle) {
        const char* error = dlerror();

        throw std::runtime_error(
            "KFFI: failed to load library '" +
            path +
            "': " +
            (error ? error : "unknown error")
        );
    }

    libraries.emplace(path, handle);

    return handle;
}

void* KFFI::getSymbol(
    const std::string& libraryPath,
    const std::string& functionName
) {
    void* handle = getLibrary(libraryPath);

    dlerror();

    void* symbol = dlsym(
        handle,
        functionName.c_str()
    );

    const char* error = dlerror();

    if (error) {
        throw std::runtime_error(
            "KFFI: symbol '" +
            functionName +
            "' not found: " +
            error
        );
    }

    return symbol;
}