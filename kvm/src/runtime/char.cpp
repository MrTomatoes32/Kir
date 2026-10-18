#include "runtime.hpp"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

bool isContinuation(unsigned char value) {
    return (value & 0xC0) == 0x80;
}

bool decodeSingleCodePoint(
    const std::string& value,
    char32_t& result
) {
    if (value.empty()) {
        return false;
    }

    const auto c0 =
        static_cast<unsigned char>(value[0]);

    std::size_t length = 0;
    char32_t codePoint = 0;

    if (c0 <= 0x7F) {
        length = 1;
        codePoint = c0;
    }
    else if (c0 >= 0xC2 && c0 <= 0xDF) {
        length = 2;

        if (
            value.size() < length ||
            !isContinuation(
                static_cast<unsigned char>(value[1])
            )
        ) {
            return false;
        }

        codePoint =
            (static_cast<char32_t>(c0 & 0x1F) << 6) |
            static_cast<char32_t>(
                static_cast<unsigned char>(value[1]) & 0x3F
            );
    }
    else if (c0 >= 0xE0 && c0 <= 0xEF) {
        length = 3;

        if (value.size() < length) {
            return false;
        }

        const auto c1 =
            static_cast<unsigned char>(value[1]);

        const auto c2 =
            static_cast<unsigned char>(value[2]);

        if (
            !isContinuation(c1) ||
            !isContinuation(c2)
        ) {
            return false;
        }

        if (
            (c0 == 0xE0 && c1 < 0xA0) ||
            (c0 == 0xED && c1 >= 0xA0)
        ) {
            return false;
        }

        codePoint =
            (static_cast<char32_t>(c0 & 0x0F) << 12) |
            (static_cast<char32_t>(c1 & 0x3F) << 6) |
            static_cast<char32_t>(c2 & 0x3F);
    }
    else if (c0 >= 0xF0 && c0 <= 0xF4) {
        length = 4;

        if (value.size() < length) {
            return false;
        }

        const auto c1 =
            static_cast<unsigned char>(value[1]);

        const auto c2 =
            static_cast<unsigned char>(value[2]);

        const auto c3 =
            static_cast<unsigned char>(value[3]);

        if (
            !isContinuation(c1) ||
            !isContinuation(c2) ||
            !isContinuation(c3)
        ) {
            return false;
        }

        if (
            (c0 == 0xF0 && c1 < 0x90) ||
            (c0 == 0xF4 && c1 > 0x8F)
        ) {
            return false;
        }

        codePoint =
            (static_cast<char32_t>(c0 & 0x07) << 18) |
            (static_cast<char32_t>(c1 & 0x3F) << 12) |
            (static_cast<char32_t>(c2 & 0x3F) << 6) |
            static_cast<char32_t>(c3 & 0x3F);
    }
    else {
        return false;
    }

    if (value.size() != length) {
        return false;
    }

    result = codePoint;
    return true;
}

void validateCodePoint(char32_t value) {
    const auto codePoint =
        static_cast<std::uint32_t>(value);

    if (
        codePoint > 0x10FFFF ||
        (codePoint >= 0xD800 && codePoint <= 0xDFFF)
    ) {
        throw std::runtime_error(
            "Invalid Unicode code point"
        );
    }
}

std::string encodeCodePoint(char32_t value) {
    validateCodePoint(value);

    const auto codePoint =
        static_cast<std::uint32_t>(value);

    std::string result;

    if (codePoint <= 0x7F) {
        result.push_back(
            static_cast<char>(codePoint)
        );
    }
    else if (codePoint <= 0x7FF) {
        result.push_back(
            static_cast<char>(
                0xC0 | (codePoint >> 6)
            )
        );

        result.push_back(
            static_cast<char>(
                0x80 | (codePoint & 0x3F)
            )
        );
    }
    else if (codePoint <= 0xFFFF) {
        result.push_back(
            static_cast<char>(
                0xE0 | (codePoint >> 12)
            )
        );

        result.push_back(
            static_cast<char>(
                0x80 | ((codePoint >> 6) & 0x3F)
            )
        );

        result.push_back(
            static_cast<char>(
                0x80 | (codePoint & 0x3F)
            )
        );
    }
    else {
        result.push_back(
            static_cast<char>(
                0xF0 | (codePoint >> 18)
            )
        );

        result.push_back(
            static_cast<char>(
                0x80 | ((codePoint >> 12) & 0x3F)
            )
        );

        result.push_back(
            static_cast<char>(
                0x80 | ((codePoint >> 6) & 0x3F)
            )
        );

        result.push_back(
            static_cast<char>(
                0x80 | (codePoint & 0x3F)
            )
        );
    }

    return result;
}

void checkArgumentCount(
    const std::vector<RegisterValue>& arguments,
    std::size_t expected,
    const char* functionName
) {
    if (arguments.size() != expected) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects " +
            std::to_string(expected) +
            " argument(s)"
        );
    }
}

const std::string& getStringArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<std::string>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a string argument"
        );
    }

    return *value;
}

char32_t getCharArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<char32_t>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a char argument"
        );
    }

    validateCodePoint(*value);
    return *value;
}

std::int32_t getIntArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<std::int32_t>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects an int argument"
        );
    }

    return *value;
}

}

void registerRuntimeChar(Runtime& runtime) {
    runtime.registerFunction(
        "charParse",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "charParse");

            const auto& value =
                getStringArgument(arguments, 0, "charParse");

            char32_t result = 0;

            if (!decodeSingleCodePoint(value, result)) {
                throw std::runtime_error(
                    "Invalid char: expected exactly one Unicode code point"
                );
            }

            return result;
        }
    );

    runtime.registerFunction(
        "charIsValid",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "charIsValid");

            const auto& value =
                getStringArgument(arguments, 0, "charIsValid");

            char32_t result = 0;
            return decodeSingleCodePoint(value, result);
        }
    );

    runtime.registerFunction(
        "charToString",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "charToString");

            return encodeCodePoint(
                getCharArgument(arguments, 0, "charToString")
            );
        }
    );

    runtime.registerFunction(
        "charToCodePoint",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "charToCodePoint");

            return static_cast<std::int32_t>(
                getCharArgument(
                    arguments,
                    0,
                    "charToCodePoint"
                )
            );
        }
    );

    runtime.registerFunction(
        "charFromCodePoint",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "charFromCodePoint");

            const auto value =
                getIntArgument(
                    arguments,
                    0,
                    "charFromCodePoint"
                );

            if (value < 0) {
                throw std::runtime_error(
                    "Invalid Unicode code point"
                );
            }

            const auto result =
                static_cast<char32_t>(value);

            validateCodePoint(result);
            return result;
        }
    );
}