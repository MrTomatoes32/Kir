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

KFFI::LibraryHandle KFFI::getLibrary(
    const std::string& path
) {
    std::string libraryPath = path;

    if (libraryPath.empty()) {
        const char* kirHome =
            std::getenv("KIR_HOME");

        if (
            kirHome == nullptr ||
            *kirHome == '\0'
        ) {
            throw std::runtime_error(
                "KFFI: KIR_HOME is not set"
            );
        }

        libraryPath =
            std::string(kirHome) +
            "/lib/libkir.so";
    }

    auto it =
        libraries.find(
            libraryPath
        );

    if (
        it != libraries.end()
    ) {
        return it->second;
    }

    LibraryHandle handle =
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
    LibraryHandle handle =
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

    if (symbol == nullptr) {
        throw std::runtime_error(
            "KFFI: symbol '" +
            functionName +
            "' resolved to null"
        );
    }

    return symbol;
}

void* KFFI::loadLibrary(
    const std::string& path
) {
    return getLibrary(
        path
    );
}

void KFFI::unloadLibrary(
    const std::string& path
) {
    std::string libraryPath = path;

    if (libraryPath.empty()) {
        const char* kirHome =
            std::getenv("KIR_HOME");

        if (
            kirHome == nullptr ||
            *kirHome == '\0'
        ) {
            throw std::runtime_error(
                "KFFI: KIR_HOME is not set"
            );
        }

        libraryPath =
            std::string(kirHome) +
            "/lib/libkir.so";
    }

    auto it =
        libraries.find(
            libraryPath
        );

    if (
        it == libraries.end()
    ) {
        return;
    }

    if (it->second != nullptr) {
        dlclose(
            it->second
        );
    }

    libraries.erase(
        it
    );
}

void* KFFI::resolveSymbol(
    const std::string& libraryPath,
    const std::string& functionName
) {
    return getSymbol(
        libraryPath,
        functionName
    );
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

    invokeCif(
        symbol,
        returnType,
        argumentTypes,
        arguments,
        result
    );
}

void KFFI::invokeVariadic(
    const FunctionInfo& function,
    ffi_type* returnType,
    std::vector<ffi_type*>& fixedArgumentTypes,
    std::vector<ffi_type*>& variadicArgumentTypes,
    void** arguments,
    std::size_t fixedArgumentCount,
    void* result
) {
    if (!function.isExtern) {
        throw std::runtime_error(
            "KFFI: function is not extern"
        );
    }

    if (
        fixedArgumentCount !=
        fixedArgumentTypes.size()
    ) {
        throw std::runtime_error(
            "KFFI: fixed argument type count mismatch"
        );
    }

    if (
        function.parameterCount !=
        fixedArgumentCount
    ) {
        throw std::runtime_error(
            "KFFI: fixed argument count mismatch"
        );
    }

    if (
        function.parameterTypes.size() <
        fixedArgumentCount
    ) {
        throw std::runtime_error(
            "KFFI: function parameter metadata mismatch"
        );
    }

    std::vector<ffi_type*> argumentTypes;

    argumentTypes.reserve(
        fixedArgumentTypes.size() +
        variadicArgumentTypes.size()
    );

    argumentTypes.insert(
        argumentTypes.end(),
        fixedArgumentTypes.begin(),
        fixedArgumentTypes.end()
    );

    argumentTypes.insert(
        argumentTypes.end(),
        variadicArgumentTypes.begin(),
        variadicArgumentTypes.end()
    );

    if (argumentTypes.empty()) {
        throw std::runtime_error(
            "KFFI: variadic call requires at least one argument"
        );
    }

    void* symbol =
        getSymbol(
            function.externLibraryPath,
            function.name
        );

    invokeVariadicCif(
        symbol,
        returnType,
        fixedArgumentTypes,
        variadicArgumentTypes,
        arguments,
        fixedArgumentCount,
        result
    );
}

void KFFI::invokeCif(
    void* function,
    ffi_type* returnType,
    std::vector<ffi_type*>& argumentTypes,
    void** arguments,
    void* result
) {
    if (function == nullptr) {
        throw std::runtime_error(
            "KFFI: function symbol is null"
        );
    }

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
            "KFFI: ffi_prep_cif failed"
        );
    }

    ffi_call(
        &cif,
        reinterpret_cast<void (*)()>(
            function
        ),
        result,
        arguments
    );
}

void KFFI::invokeVariadicCif(
    void* function,
    ffi_type* returnType,
    std::vector<ffi_type*>& fixedArgumentTypes,
    std::vector<ffi_type*>& variadicArgumentTypes,
    void** arguments,
    std::size_t fixedArgumentCount,
    void* result
) {
    if (function == nullptr) {
        throw std::runtime_error(
            "KFFI: function symbol is null"
        );
    }

    if (
        fixedArgumentCount !=
        fixedArgumentTypes.size()
    ) {
        throw std::runtime_error(
            "KFFI: fixed argument count mismatch"
        );
    }

    if (
        fixedArgumentTypes.empty()
    ) {
        throw std::runtime_error(
            "KFFI: variadic function requires at least one fixed argument"
        );
    }

    std::vector<ffi_type*> argumentTypes;

    argumentTypes.reserve(
        fixedArgumentTypes.size() +
        variadicArgumentTypes.size()
    );

    argumentTypes.insert(
        argumentTypes.end(),
        fixedArgumentTypes.begin(),
        fixedArgumentTypes.end()
    );

    argumentTypes.insert(
        argumentTypes.end(),
        variadicArgumentTypes.begin(),
        variadicArgumentTypes.end()
    );

    ffi_cif cif;

    const ffi_status status =
        ffi_prep_cif_var(
            &cif,
            FFI_DEFAULT_ABI,
            static_cast<unsigned int>(
                fixedArgumentCount
            ),
            static_cast<unsigned int>(
                argumentTypes.size()
            ),
            returnType,
            argumentTypes.data()
        );

    if (status != FFI_OK) {
        throw std::runtime_error(
            "KFFI: ffi_prep_cif_var failed"
        );
    }

    ffi_call(
        &cif,
        reinterpret_cast<void (*)()>(
            function
        ),
        result,
        arguments
    );
}