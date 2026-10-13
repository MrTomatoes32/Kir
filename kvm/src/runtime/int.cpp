#include "runtime.hpp"

#include <charconv>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {

constexpr std::int32_t INT_MIN_VALUE =
    std::numeric_limits<std::int32_t>::min();

constexpr std::int32_t INT_MAX_VALUE =
    std::numeric_limits<std::int32_t>::max();

bool isValidRadix(std::int32_t radix) {
    return radix >= 2 && radix <= 36;
}

bool parseInteger(
    const std::string& value,
    std::int32_t radix,
    std::int32_t& result
) {
    if (
        value.empty() ||
        !isValidRadix(radix)
    ) {
        return false;
    }

    const char* begin = value.data();
    const char* end = begin + value.size();

    if (*begin == '+') {
        ++begin;

        if (begin == end) {
            return false;
        }
    }

    const auto parsed = std::from_chars(
        begin,
        end,
        result,
        radix
    );

    return
        parsed.ec == std::errc{} &&
        parsed.ptr == end;
}

std::string integerToString(
    std::int32_t value,
    std::int32_t radix
) {
    if (!isValidRadix(radix)) {
        throw std::runtime_error(
            "Integer radix must be between 2 and 36"
        );
    }

    constexpr char digits[] =
        "0123456789abcdefghijklmnopqrstuvwxyz";

    const bool negative = value < 0;

    std::uint64_t magnitude =
        negative
            ? static_cast<std::uint64_t>(
                -static_cast<std::int64_t>(value)
            )
            : static_cast<std::uint64_t>(value);

    std::string result;

    do {
        result.push_back(
            digits[magnitude % static_cast<std::uint32_t>(radix)]
        );

        magnitude /=
            static_cast<std::uint32_t>(radix);
    } while (magnitude != 0);

    if (negative) {
        result.push_back('-');
    }

    for (
        std::size_t left = 0,
        right = result.size() - 1;
        left < right;
        ++left, --right
    ) {
        const char temp = result[left];
        result[left] = result[right];
        result[right] = temp;
    }

    return result;
}

const std::string& getStringArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    if (arguments.size() <= index) {
        throw std::runtime_error(
            std::string(functionName) +
            " received too few arguments"
        );
    }

    const auto* value =
        std::get_if<std::string>(&arguments[index]);

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a string argument"
        );
    }

    return *value;
}

std::int32_t getIntArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    if (arguments.size() <= index) {
        throw std::runtime_error(
            std::string(functionName) +
            " received too few arguments"
        );
    }

    const auto* value =
        std::get_if<std::int32_t>(&arguments[index]);

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects an int argument"
        );
    }

    return *value;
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

}

void registerRuntimeInt(Runtime& runtime) {
    runtime.registerFunction(
        "intParse",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "intParse"
            );

            const auto& value =
                getStringArgument(
                    arguments,
                    0,
                    "intParse"
                );

            std::int32_t result = 0;

            if (
                !parseInteger(
                    value,
                    10,
                    result
                )
            ) {
                throw std::runtime_error(
                    "Invalid or out-of-range int: " + value
                );
            }

            return result;
        }
    );

    runtime.registerFunction(
        "intIsValid",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "intIsValid"
            );

            const auto& value =
                getStringArgument(
                    arguments,
                    0,
                    "intIsValid"
                );

            std::int32_t result = 0;

            return parseInteger(
                value,
                10,
                result
            );
        }
    );

    runtime.registerFunction(
        "intToString",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "intToString"
            );

            const auto value =
                getIntArgument(
                    arguments,
                    0,
                    "intToString"
                );

            return std::to_string(value);
        }
    );

    runtime.registerFunction(
        "intParseRadix",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "intParseRadix"
            );

            const auto& value =
                getStringArgument(
                    arguments,
                    0,
                    "intParseRadix"
                );

            const auto radix =
                getIntArgument(
                    arguments,
                    1,
                    "intParseRadix"
                );

            if (!isValidRadix(radix)) {
                throw std::runtime_error(
                    "Integer radix must be between 2 and 36"
                );
            }

            std::int32_t result = 0;

            if (
                !parseInteger(
                    value,
                    radix,
                    result
                )
            ) {
                throw std::runtime_error(
                    "Invalid or out-of-range integer: " + value
                );
            }

            return result;
        }
    );

    runtime.registerFunction(
        "intToRadixString",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "intToRadixString"
            );

            const auto value =
                getIntArgument(
                    arguments,
                    0,
                    "intToRadixString"
                );

            const auto radix =
                getIntArgument(
                    arguments,
                    1,
                    "intToRadixString"
                );

            return integerToString(
                value,
                radix
            );
        }
    );
}