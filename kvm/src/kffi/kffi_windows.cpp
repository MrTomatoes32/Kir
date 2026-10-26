#include "kffi.hpp"

#include <windows.h>

#include <stdexcept>
#include <string>

namespace {

std::string getWindowsError(DWORD errorCode) {
    LPSTR buffer = nullptr;

    const DWORD length = FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER |
        FORMAT_MESSAGE_FROM_SYSTEM |
        FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        errorCode,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPSTR>(&buffer),
        0,
        nullptr
    );

    if (length == 0 || buffer == nullptr) {
        return "Windows error code: " +
            std::to_string(errorCode);
    }

    std::string message(buffer, length);
    LocalFree(buffer);

    while (
        !message.empty() &&
        (
            message.back() == '\r' ||
            message.back() == '\n' ||
            message.back() == ' '
        )
    ) {
        message.pop_back();
    }

    return message;
}

}

KFFI::KFFI() = default;

KFFI::~KFFI() {
    for (auto& [path, handle] : libraries) {
        if (handle != nullptr) {
            FreeLibrary(
                reinterpret_cast<HMODULE>(handle)
            );
        }
    }
}

KFFI::LibraryHandle KFFI::getLibrary(
    const std::string& path
) {
    if (path.empty()) {
        throw std::invalid_argument(
            "KFFI: library path cannot be empty"
        );
    }

    auto it = libraries.find(path);

    if (it != libraries.end()) {
        return it->second;
    }

    HMODULE module = LoadLibraryA(
        path.c_str()
    );

    if (module == nullptr) {
        const DWORD errorCode = GetLastError();

        throw std::runtime_error(
            "KFFI: failed to load library '" +
            path +
            "': " +
            getWindowsError(errorCode)
        );
    }

    LibraryHandle handle =
        reinterpret_cast<LibraryHandle>(module);

    libraries.emplace(path, handle);

    return handle;
}

void* KFFI::getSymbol(
    const std::string& libraryPath,
    const std::string& functionName
) {
    LibraryHandle handle = getLibrary(
        libraryPath
    );

    FARPROC symbol = GetProcAddress(
        reinterpret_cast<HMODULE>(handle),
        functionName.c_str()
    );

    if (symbol == nullptr) {
        const DWORD errorCode = GetLastError();

        throw std::runtime_error(
            "KFFI: symbol '" +
            functionName +
            "' not found in '" +
            libraryPath +
            "': " +
            getWindowsError(errorCode)
        );
    }

    return reinterpret_cast<void*>(symbol);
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
        if (!FreeLibrary(
            reinterpret_cast<HMODULE>(it->second)
        )) {
            const DWORD errorCode = GetLastError();

            throw std::runtime_error(
                "KFFI: failed to unload library '" +
                path +
                "': " +
                getWindowsError(errorCode)
            );
        }
    }

    libraries.erase(it);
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