#include "runtime.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {

bool isValidRadix(std::int32_t radix) {
    return radix >= 2 && radix <= 36;
}

bool parseLongValue(
    const std::string& value,
    std::int32_t radix,
    std::int64_t& result
) {
    if (value.empty() || !isValidRadix(radix)) {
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

    return parsed.ec == std::errc{} &&
           parsed.ptr == end;
}

std::string longToRadixString(
    std::int64_t value,
    std::int32_t radix
) {
    if (!isValidRadix(radix)) {
        throw std::runtime_error(
            "Long radix must be between 2 and 36"
        );
    }

    constexpr char digits[] =
        "0123456789abcdefghijklmnopqrstuvwxyz";

    const bool negative = value < 0;

    const std::uint64_t magnitude = negative
        ? static_cast<std::uint64_t>(-(value + 1)) + 1ULL
        : static_cast<std::uint64_t>(value);

    std::uint64_t remaining = magnitude;
    std::string result;

    do {
        const auto digit = static_cast<std::size_t>(
            remaining % static_cast<std::uint64_t>(radix)
        );

        result.push_back(digits[digit]);

        remaining /= static_cast<std::uint64_t>(radix);
    } while (remaining != 0);

    if (negative) {
        result.push_back('-');
    }

    std::reverse(result.begin(), result.end());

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
        std::get_if<std::string>(&arguments[index]);

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a string argument"
        );
    }

    return *value;
}

std::int64_t getLongArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<std::int64_t>(&arguments[index]);

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a long argument"
        );
    }

    return *value;
}

std::int32_t getIntArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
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

}

void registerRuntimeLong(Runtime& runtime) {
    runtime.registerFunction(
        "longParse",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "longParse"
            );

            const auto& value = getStringArgument(
                arguments,
                0,
                "longParse"
            );

            std::int64_t result = 0;

            if (!parseLongValue(value, 10, result)) {
                throw std::runtime_error(
                    "Invalid or out-of-range long: " + value
                );
            }

            return result;
        }
    );

    runtime.registerFunction(
        "longIsValid",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "longIsValid"
            );

            const auto& value = getStringArgument(
                arguments,
                0,
                "longIsValid"
            );

            std::int64_t result = 0;

            return parseLongValue(value, 10, result);
        }
    );

    runtime.registerFunction(
        "longToString",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "longToString"
            );

            const auto value = getLongArgument(
                arguments,
                0,
                "longToString"
            );

            return std::to_string(value);
        }
    );

    runtime.registerFunction(
        "longParseRadix",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "longParseRadix"
            );

            const auto& value = getStringArgument(
                arguments,
                0,
                "longParseRadix"
            );

            const auto radix = getIntArgument(
                arguments,
                1,
                "longParseRadix"
            );

            if (!isValidRadix(radix)) {
                throw std::runtime_error(
                    "Long radix must be between 2 and 36"
                );
            }

            std::int64_t result = 0;

            if (!parseLongValue(value, radix, result)) {
                throw std::runtime_error(
                    "Invalid or out-of-range long: " + value
                );
            }

            return result;
        }
    );

    runtime.registerFunction(
        "longToRadixString",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "longToRadixString"
            );

            const auto value = getLongArgument(
                arguments,
                0,
                "longToRadixString"
            );

            const auto radix = getIntArgument(
                arguments,
                1,
                "longToRadixString"
            );

            return longToRadixString(value, radix);
        }
    );
}