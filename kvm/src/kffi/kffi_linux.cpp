#include "kffi.hpp"

#include <dlfcn.h>

#include <stdexcept>
#include <string>
#include <filesystem>
#include <vector>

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
    namespace fs = std::filesystem;

    if (path.empty()) {
        throw std::invalid_argument(
            "KFFI: library path cannot be empty"
        );
    }

    auto it = libraries.find(path);

    if (it != libraries.end()) {
        return it->second;
    }

    const fs::path requestedPath(path);

    std::string lastError;

    auto tryLoad = [&lastError](
        const std::string& candidate
    ) -> LibraryHandle {
        dlerror();

        LibraryHandle handle = dlopen(
            candidate.c_str(),
            RTLD_LAZY
        );

        if (handle != nullptr) {
            return handle;
        }

        const char* error = dlerror();

        lastError =
            error != nullptr
                ? error
                : "unknown error";

        return nullptr;
    };

    if (!requestedPath.is_absolute()) {
        for (const std::string& searchPath : librarySearchPaths) {
            const fs::path candidate =
                fs::path(searchPath) / requestedPath;

            const std::string candidateString =
                candidate.string();

            LibraryHandle handle =
                tryLoad(candidateString);

            if (handle == nullptr) {
                continue;
            }

            try {
                libraries.emplace(
                    path,
                    handle
                );
            }
            catch (...) {
                dlclose(handle);
                throw;
            }

            return handle;
        }
    }

    LibraryHandle handle = tryLoad(path);

    if (handle == nullptr) {
        throw std::runtime_error(
            "KFFI: failed to load library '" +
            path +
            "': " +
            lastError
        );
    }

    try {
        libraries.emplace(
            path,
            handle
        );
    }
    catch (...) {
        dlclose(handle);
        throw;
    }

    return handle;
}

void* KFFI::getSymbol(
    const std::string& libraryPath,
    const std::string& functionName
) {
    LibraryHandle handle = getLibrary(libraryPath);

    dlerror();

    void* symbol = dlsym(
        handle,
        functionName.c_str()
    );

    const char* error = dlerror();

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
    return getLibrary(path);
}

void KFFI::unloadLibrary(
    const std::string& path
) {
    if (path.empty()) {
        throw std::invalid_argument(
            "KFFI: library path cannot be empty"
        );
    }

    auto it = libraries.find(path);

    if (it == libraries.end()) {
        return;
    }

    if (it->second != nullptr) {
        dlclose(it->second);
    }

    libraries.erase(it);
}

void* KFFI::resolveSymbol(
    const std::string& libraryPath,
    const std::string& functionName
) {
    return getSymbol(libraryPath, functionName);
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

    void* symbol = getSymbol(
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

    void* symbol = getSymbol(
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

    const ffi_status status = ffi_prep_cif(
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
        reinterpret_cast<void (*)()>(function),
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

    if (fixedArgumentTypes.empty()) {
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

    const ffi_status status = ffi_prep_cif_var(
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
        reinterpret_cast<void (*)()>(function),
        result,
        arguments
    );
}