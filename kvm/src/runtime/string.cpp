#include "runtime.hpp"

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct Utf8CodePoint {
    char32_t value;
    std::size_t offset;
    std::size_t size;
};

bool isContinuation(unsigned char c) {
    return (c & 0xC0) == 0x80;
}

Utf8CodePoint decodeUtf8(
    const std::string& value,
    std::size_t offset
) {
    if (offset >= value.size()) {
        throw std::runtime_error(
            "Invalid UTF-8 string"
        );
    }

    const auto c0 =
        static_cast<unsigned char>(value[offset]);

    if (c0 <= 0x7F) {
        return {
            static_cast<char32_t>(c0),
            offset,
            1
        };
    }

    if (c0 >= 0xC2 && c0 <= 0xDF) {
        if (
            offset + 1 >= value.size() ||
            !isContinuation(
                static_cast<unsigned char>(
                    value[offset + 1]
                )
            )
        ) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        char32_t codePoint =
            static_cast<char32_t>(
                c0 & 0x1F
            ) << 6;

        codePoint |=
            static_cast<char32_t>(
                static_cast<unsigned char>(
                    value[offset + 1]
                ) & 0x3F
            );

        return {
            codePoint,
            offset,
            2
        };
    }

    if (c0 >= 0xE0 && c0 <= 0xEF) {
        if (offset + 2 >= value.size()) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        const auto c1 =
            static_cast<unsigned char>(
                value[offset + 1]
            );

        const auto c2 =
            static_cast<unsigned char>(
                value[offset + 2]
            );

        if (
            !isContinuation(c1) ||
            !isContinuation(c2)
        ) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        if (
            (c0 == 0xE0 && c1 < 0xA0) ||
            (c0 == 0xED && c1 >= 0xA0)
        ) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        char32_t codePoint =
            static_cast<char32_t>(
                c0 & 0x0F
            ) << 12;

        codePoint |=
            static_cast<char32_t>(
                c1 & 0x3F
            ) << 6;

        codePoint |=
            static_cast<char32_t>(
                c2 & 0x3F
            );

        return {
            codePoint,
            offset,
            3
        };
    }

    if (c0 >= 0xF0 && c0 <= 0xF4) {
        if (offset + 3 >= value.size()) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        const auto c1 =
            static_cast<unsigned char>(
                value[offset + 1]
            );

        const auto c2 =
            static_cast<unsigned char>(
                value[offset + 2]
            );

        const auto c3 =
            static_cast<unsigned char>(
                value[offset + 3]
            );

        if (
            !isContinuation(c1) ||
            !isContinuation(c2) ||
            !isContinuation(c3)
        ) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        if (
            (c0 == 0xF0 && c1 < 0x90) ||
            (c0 == 0xF4 && c1 > 0x8F)
        ) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        char32_t codePoint =
            static_cast<char32_t>(
                c0 & 0x07
            ) << 18;

        codePoint |=
            static_cast<char32_t>(
                c1 & 0x3F
            ) << 12;

        codePoint |=
            static_cast<char32_t>(
                c2 & 0x3F
            ) << 6;

        codePoint |=
            static_cast<char32_t>(
                c3 & 0x3F
            );

        return {
            codePoint,
            offset,
            4
        };
    }

    throw std::runtime_error(
        "Invalid UTF-8 string"
    );
}

std::vector<Utf8CodePoint> decodeAll(
    const std::string& value
) {
    std::vector<Utf8CodePoint> result;

    std::size_t offset = 0;

    while (offset < value.size()) {
        auto codePoint =
            decodeUtf8(value, offset);

        result.push_back(codePoint);
        offset += codePoint.size;
    }

    return result;
}

std::size_t utf8ByteOffset(
    const std::string& value,
    std::size_t index
) {
    if (index == 0) {
        return 0;
    }

    const auto codePoints =
        decodeAll(value);

    if (index >= codePoints.size()) {
        return value.size();
    }

    return codePoints[index].offset;
}

std::string utf8Substring(
    const std::string& value,
    std::size_t start,
    std::size_t length
) {
    const std::size_t byteStart =
        utf8ByteOffset(value, start);

    const std::size_t byteEnd =
        utf8ByteOffset(
            value,
            start + length
        );

    if (byteStart >= value.size()) {
        return {};
    }

    return value.substr(
        byteStart,
        byteEnd - byteStart
    );
}

std::size_t utf8Find(
    const std::string& value,
    const std::string& search
) {
    const std::size_t byteOffset =
        value.find(search);

    if (byteOffset == std::string::npos) {
        return std::string::npos;
    }

    const auto codePoints =
        decodeAll(value);

    std::size_t index = 0;

    for (const auto& codePoint : codePoints) {
        if (codePoint.offset >= byteOffset) {
            break;
        }

        ++index;
    }

    return index;
}

}

void registerRuntimeString(Runtime& runtime) {
    runtime.registerFunction(
        "stringEquals",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            return
                std::get<std::string>(
                    arguments.at(0)
                ) ==
                std::get<std::string>(
                    arguments.at(1)
                );
        }
    );

    runtime.registerFunction(
        "stringContains",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            return
                std::get<std::string>(
                    arguments.at(0)
                ).find(
                    std::get<std::string>(
                        arguments.at(1)
                    )
                ) != std::string::npos;
        }
    );

    runtime.registerFunction(
        "stringStartsWith",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const auto& value =
                std::get<std::string>(
                    arguments.at(0)
                );

            const auto& prefix =
                std::get<std::string>(
                    arguments.at(1)
                );

            return
                value.size() >= prefix.size() &&
                value.compare(
                    0,
                    prefix.size(),
                    prefix
                ) == 0;
        }
    );

    runtime.registerFunction(
        "stringEndsWith",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const auto& value =
                std::get<std::string>(
                    arguments.at(0)
                );

            const auto& suffix =
                std::get<std::string>(
                    arguments.at(1)
                );

            return
                value.size() >= suffix.size() &&
                value.compare(
                    value.size() - suffix.size(),
                    suffix.size(),
                    suffix
                ) == 0;
        }
    );

    runtime.registerFunction(
        "stringIndexOf",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const auto index =
                utf8Find(
                    std::get<std::string>(
                        arguments.at(0)
                    ),
                    std::get<std::string>(
                        arguments.at(1)
                    )
                );

            if (index == std::string::npos) {
                return std::int32_t{-1};
            }

            if (
                index > static_cast<std::size_t>(
                    std::numeric_limits<std::int32_t>::max()
                )
            ) {
                throw std::runtime_error(
                    "stringIndexOf result exceeds int range"
                );
            }

            return static_cast<std::int32_t>(index);
        }
    );

    runtime.registerFunction(
        "stringSubstring",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const auto start =
                std::get<std::int32_t>(
                    arguments.at(1)
                );

            const auto length =
                std::get<std::int32_t>(
                    arguments.at(2)
                );

            if (start < 0 || length < 0) {
                throw std::runtime_error(
                    "String substring indices cannot be negative"
                );
            }

            return utf8Substring(
                std::get<std::string>(
                    arguments.at(0)
                ),
                static_cast<std::size_t>(start),
                static_cast<std::size_t>(length)
            );
        }
    );

    runtime.registerFunction(
        "stringConcat",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            return
                std::get<std::string>(
                    arguments.at(0)
                ) +
                std::get<std::string>(
                    arguments.at(1)
                );
        }
    );

    runtime.registerFunction(
        "stringToUpper",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            std::string result =
                std::get<std::string>(
                    arguments.at(0)
                );

            for (char& c : result) {
                if (c >= 'a' && c <= 'z') {
                    c = static_cast<char>(
                        c - 'a' + 'A'
                    );
                }
            }

            return result;
        }
    );

    runtime.registerFunction(
        "stringToLower",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            std::string result =
                std::get<std::string>(
                    arguments.at(0)
                );

            for (char& c : result) {
                if (c >= 'A' && c <= 'Z') {
                    c = static_cast<char>(
                        c - 'A' + 'a'
                    );
                }
            }

            return result;
        }
    );

    runtime.registerFunction(
        "stringTrim",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const auto& value =
                std::get<std::string>(
                    arguments.at(0)
                );

            const auto begin =
                value.find_first_not_of(
                    " \t\n\r"
                );

            if (begin == std::string::npos) {
                return std::string{};
            }

            const auto end =
                value.find_last_not_of(
                    " \t\n\r"
                );

            return value.substr(
                begin,
                end - begin + 1
            );
        }
    );
}