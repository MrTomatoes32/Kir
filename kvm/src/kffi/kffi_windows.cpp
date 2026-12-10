#include "kffi.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <algorithm>
#include <cwctype>
#include <limits>
#include <stdexcept>
#include <string>
#include <filesystem>
#include <vector>

namespace {

std::wstring utf8ToWide(
    const std::string& value
) {
    if (value.empty()) {
        return {};
    }

    if (
        value.find('\0') !=
        std::string::npos
    ) {
        throw std::invalid_argument(
            "KFFI: string contains an embedded null character"
        );
    }

    const int required = MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        value.data(),
        static_cast<int>(value.size()),
        nullptr,
        0
    );

    if (required <= 0) {
        const DWORD errorCode = GetLastError();

        throw std::runtime_error(
            "KFFI: invalid UTF-8 string, Windows error code: " +
            std::to_string(errorCode)
        );
    }

    std::wstring result(
        static_cast<std::size_t>(required),
        L'\0'
    );

    const int converted = MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        value.data(),
        static_cast<int>(value.size()),
        result.data(),
        required
    );

    if (converted != required) {
        throw std::runtime_error(
            "KFFI: failed to convert UTF-8 to UTF-16"
        );
    }

    return result;
}

std::string wideToUtf8(
    const std::wstring& value
) {
    if (value.empty()) {
        return {};
    }

    const int required = WideCharToMultiByte(
        CP_UTF8,
        WC_ERR_INVALID_CHARS,
        value.data(),
        static_cast<int>(value.size()),
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (required <= 0) {
        return {};
    }

    std::string result(
        static_cast<std::size_t>(required),
        '\0'
    );

    const int converted = WideCharToMultiByte(
        CP_UTF8,
        WC_ERR_INVALID_CHARS,
        value.data(),
        static_cast<int>(value.size()),
        result.data(),
        required,
        nullptr,
        nullptr
    );

    if (converted != required) {
        return {};
    }

    return result;
}

std::string getWindowsError(
    DWORD errorCode
) {
    LPWSTR buffer = nullptr;

    const DWORD length = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER |
        FORMAT_MESSAGE_FROM_SYSTEM |
        FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        errorCode,
        MAKELANGID(
            LANG_NEUTRAL,
            SUBLANG_DEFAULT
        ),
        reinterpret_cast<LPWSTR>(&buffer),
        0,
        nullptr
    );

    if (
        length == 0 ||
        buffer == nullptr
    ) {
        return
            "Windows error code: " +
            std::to_string(errorCode);
    }

    std::wstring wideMessage(
        buffer,
        length
    );

    LocalFree(buffer);

    while (
        !wideMessage.empty() &&
        std::iswspace(
            wideMessage.back()
        )
    ) {
        wideMessage.pop_back();
    }

    const std::string message =
        wideToUtf8(wideMessage);

    if (message.empty()) {
        return
            "Windows error code: " +
            std::to_string(errorCode);
    }

    return message;
}

bool hasPathSeparator(
    const std::wstring& path
) {
    return
        path.find(L'\\') != std::wstring::npos ||
        path.find(L'/') != std::wstring::npos;
}

std::wstring getAbsolutePath(
    const std::wstring& path
) {
    DWORD required = GetFullPathNameW(
        path.c_str(),
        0,
        nullptr,
        nullptr
    );

    if (required == 0) {
        const DWORD errorCode = GetLastError();

        throw std::runtime_error(
            "KFFI: failed to resolve library path '" +
            wideToUtf8(path) +
            "': " +
            getWindowsError(errorCode)
        );
    }

    std::vector<wchar_t> buffer(
        static_cast<std::size_t>(required)
    );

    DWORD length = GetFullPathNameW(
        path.c_str(),
        static_cast<DWORD>(buffer.size()),
        buffer.data(),
        nullptr
    );

    if (length == 0) {
        const DWORD errorCode = GetLastError();

        throw std::runtime_error(
            "KFFI: failed to resolve absolute library path: " +
            getWindowsError(errorCode)
        );
    }

    if (length >= buffer.size()) {
        buffer.resize(
            static_cast<std::size_t>(length) + 1
        );

        length = GetFullPathNameW(
            path.c_str(),
            static_cast<DWORD>(buffer.size()),
            buffer.data(),
            nullptr
        );

        if (
            length == 0 ||
            length >= buffer.size()
        ) {
            const DWORD errorCode = GetLastError();

            throw std::runtime_error(
                "KFFI: failed to resolve absolute library path: " +
                getWindowsError(errorCode)
            );
        }
    }

    return std::wstring(
        buffer.data(),
        length
    );
}

HMODULE loadWindowsLibrary(
    const std::wstring& originalPath
) {
    std::wstring path = originalPath;

    DWORD flags = LOAD_LIBRARY_SEARCH_DEFAULT_DIRS;

    if (hasPathSeparator(path)) {
        path = getAbsolutePath(path);

        flags |= LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR;
    }

    HMODULE module = LoadLibraryExW(
        path.c_str(),
        nullptr,
        flags
    );

    if (module == nullptr) {
        const DWORD errorCode = GetLastError();

        throw std::runtime_error(
            "KFFI: failed to load library '" +
            wideToUtf8(originalPath) +
            "': " +
            getWindowsError(errorCode)
        );
    }

    return module;
}

void validateFFIArguments(
    ffi_type* returnType,
    const std::vector<ffi_type*>& argumentTypes,
    void** arguments,
    void* result
) {
    if (returnType == nullptr) {
        throw std::invalid_argument(
            "KFFI: return type cannot be null"
        );
    }

    if (
        argumentTypes.size() >
        std::numeric_limits<unsigned int>::max()
    ) {
        throw std::runtime_error(
            "KFFI: too many arguments"
        );
    }

    if (
        !argumentTypes.empty() &&
        arguments == nullptr
    ) {
        throw std::invalid_argument(
            "KFFI: argument array cannot be null"
        );
    }

    if (
        returnType != &ffi_type_void &&
        result == nullptr
    ) {
        throw std::invalid_argument(
            "KFFI: non-void function requires a result buffer"
        );
    }

    for (
        std::size_t i = 0;
        i < argumentTypes.size();
        ++i
    ) {
        if (argumentTypes[i] == nullptr) {
            throw std::invalid_argument(
                "KFFI: argument type at index " +
                std::to_string(i) +
                " is null"
            );
        }

        if (arguments[i] == nullptr) {
            throw std::invalid_argument(
                "KFFI: argument at index " +
                std::to_string(i) +
                " is null"
            );
        }
    }
}

void validateVariadicArguments(
    ffi_type* returnType,
    const std::vector<ffi_type*>& fixedArgumentTypes,
    const std::vector<ffi_type*>& variadicArgumentTypes,
    void** arguments,
    std::size_t fixedArgumentCount,
    void* result
) {
    if (
        fixedArgumentCount !=
        fixedArgumentTypes.size()
    ) {
        throw std::runtime_error(
            "KFFI: fixed argument type count mismatch"
        );
    }

    if (fixedArgumentTypes.empty()) {
        throw std::runtime_error(
            "KFFI: variadic function requires at least one fixed argument"
        );
    }

    if (
        variadicArgumentTypes.size() >
        std::numeric_limits<std::size_t>::max() -
        fixedArgumentTypes.size()
    ) {
        throw std::runtime_error(
            "KFFI: argument count overflow"
        );
    }

    const std::size_t totalCount =
        fixedArgumentTypes.size() +
        variadicArgumentTypes.size();

    if (
        totalCount >
        std::numeric_limits<unsigned int>::max()
    ) {
        throw std::runtime_error(
            "KFFI: too many variadic arguments"
        );
    }

    std::vector<ffi_type*> argumentTypes;

    argumentTypes.reserve(totalCount);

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

    validateFFIArguments(
        returnType,
        argumentTypes,
        arguments,
        result
    );
}

void checkFFIStatus(
    ffi_status status,
    const char* operation
) {
    if (status == FFI_OK) {
        return;
    }

    throw std::runtime_error(
        std::string("KFFI: ") +
        operation +
        " failed with libffi status " +
        std::to_string(
            static_cast<int>(status)
        )
    );
}

}

KFFI::KFFI() = default;

KFFI::~KFFI() {
    for (auto& entry : libraries) {
        if (entry.second != nullptr) {
            FreeLibrary(
                reinterpret_cast<HMODULE>(
                    entry.second
                )
            );

            entry.second = nullptr;
        }
    }

    libraries.clear();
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

    const std::wstring widePath =
        utf8ToWide(path);

    const fs::path requestedPath(widePath);

    std::string lastError;

    auto tryLoad = [&lastError](
        const fs::path& candidate
    ) -> HMODULE {
        try {
            return loadWindowsLibrary(
                candidate.wstring()
            );
        }
        catch (const std::exception& error) {
            lastError = error.what();
            return nullptr;
        }
    };

    if (!requestedPath.is_absolute()) {
        for (const std::string& searchPath : librarySearchPaths) {
            const fs::path candidate =
                fs::path(
                    utf8ToWide(searchPath)
                ) / requestedPath;

            HMODULE module = tryLoad(candidate);

            if (module == nullptr) {
                continue;
            }

            LibraryHandle handle =
                reinterpret_cast<LibraryHandle>(
                    module
                );

            try {
                libraries.emplace(
                    path,
                    handle
                );
            }
            catch (...) {
                FreeLibrary(module);
                throw;
            }

            return handle;
        }
    }

    HMODULE module = tryLoad(requestedPath);

    if (module == nullptr) {
        throw std::runtime_error(
            "KFFI: failed to load library '" +
            path +
            "': " +
            (
                lastError.empty()
                    ? "unknown error"
                    : lastError
            )
        );
    }

    LibraryHandle handle =
        reinterpret_cast<LibraryHandle>(
            module
        );

    try {
        libraries.emplace(
            path,
            handle
        );
    }
    catch (...) {
        FreeLibrary(module);
        throw;
    }

    return handle;
}

void* KFFI::getSymbol(
    const std::string& libraryPath,
    const std::string& functionName
) {
    if (functionName.empty()) {
        throw std::invalid_argument(
            "KFFI: function name cannot be empty"
        );
    }

    if (
        functionName.find('\0') !=
        std::string::npos
    ) {
        throw std::invalid_argument(
            "KFFI: function name contains an embedded null character"
        );
    }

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
            reinterpret_cast<HMODULE>(
                it->second
            )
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

    validateFFIArguments(
        returnType,
        argumentTypes,
        arguments,
        result
    );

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
        function.parameterCount !=
        fixedArgumentCount
    ) {
        throw std::runtime_error(
            "KFFI: fixed argument count mismatch"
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

    validateVariadicArguments(
        returnType,
        fixedArgumentTypes,
        variadicArgumentTypes,
        arguments,
        fixedArgumentCount,
        result
    );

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

    validateFFIArguments(
        returnType,
        argumentTypes,
        arguments,
        result
    );

    ffi_cif cif{};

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

    checkFFIStatus(
        status,
        "ffi_prep_cif"
    );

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

    validateVariadicArguments(
        returnType,
        fixedArgumentTypes,
        variadicArgumentTypes,
        arguments,
        fixedArgumentCount,
        result
    );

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

    ffi_cif cif{};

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

    checkFFIStatus(
        status,
        "ffi_prep_cif_var"
    );

    ffi_call(
        &cif,
        reinterpret_cast<void (*)()>(
            function
        ),
        result,
        arguments
    );
}