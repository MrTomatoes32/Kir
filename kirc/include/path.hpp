#pragma once

#include <filesystem>
#include <string>

namespace KirPath {

inline std::string toUtf8(
    const std::filesystem::path& path
) {
    const std::u8string value = path.u8string();

    std::string result;
    result.reserve(value.size());

    for (const char8_t character : value) {
        result.push_back(static_cast<char>(character));
    }

    return result;
}

inline std::string toGenericUtf8(
    const std::filesystem::path& path
) {
    const std::u8string value = path.generic_u8string();

    std::string result;
    result.reserve(value.size());

    for (const char8_t character : value) {
        result.push_back(static_cast<char>(character));
    }

    return result;
}

inline std::filesystem::path fromUtf8(
    const std::string& value
) {
    std::u8string utf8;
    utf8.reserve(value.size());

    for (const unsigned char character : value) {
        utf8.push_back(static_cast<char8_t>(character));
    }

    return std::filesystem::path(utf8);
}

}