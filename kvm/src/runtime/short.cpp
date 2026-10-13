#include "runtime.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {

bool isValidRadix(std::int32_t radix) {
    return radix >= 2 && radix <= 36;
}

bool parseShortValue(
    const std::string& value,
    std::int32_t radix,
    std::int16_t& result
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

    std::int64_t parsedValue = 0;

    const auto parsed = std::from_chars(
        begin,
        end,
        parsedValue,
        radix
    );

    if (
        parsed.ec != std::errc{} ||
        parsed.ptr != end ||
        parsedValue < -32768 ||
        parsedValue > 32767
    ) {
        return false;
    }

    result = static_cast<std::int16_t>(parsedValue);
    return true;
}

std::string toRadixString(
    std::int64_t value,
    std::int32_t radix
) {
    if (!isValidRadix(radix)) {
        throw std::runtime_error(
            "Short radix must be between 2 and 36"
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

std::int16_t getShortArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<std::int16_t>(&arguments[index]);

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a short argument"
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

void registerRuntimeShort(Runtime& runtime) {
    runtime.registerFunction(
        "shortParse",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "shortParse");

            const auto& value =
                getStringArgument(arguments, 0, "shortParse");

            std::int16_t result = 0;

            if (!parseShortValue(value, 10, result)) {
                throw std::runtime_error(
                    "Invalid or out-of-range short: " + value
                );
            }

            return result;
        }
    );

    runtime.registerFunction(
        "shortIsValid",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "shortIsValid");

            const auto& value =
                getStringArgument(arguments, 0, "shortIsValid");

            std::int16_t result = 0;
            return parseShortValue(value, 10, result);
        }
    );

    runtime.registerFunction(
        "shortToString",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "shortToString");

            return std::to_string(
                static_cast<int>(
                    getShortArgument(arguments, 0, "shortToString")
                )
            );
        }
    );

    runtime.registerFunction(
        "shortParseRadix",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "shortParseRadix");

            const auto& value =
                getStringArgument(arguments, 0, "shortParseRadix");

            const auto radix =
                getIntArgument(arguments, 1, "shortParseRadix");

            if (!isValidRadix(radix)) {
                throw std::runtime_error(
                    "Short radix must be between 2 and 36"
                );
            }

            std::int16_t result = 0;

            if (!parseShortValue(value, radix, result)) {
                throw std::runtime_error(
                    "Invalid or out-of-range short: " + value
                );
            }

            return result;
        }
    );

    runtime.registerFunction(
        "shortToRadixString",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "shortToRadixString");

            const auto value =
                getShortArgument(arguments, 0, "shortToRadixString");

            const auto radix =
                getIntArgument(arguments, 1, "shortToRadixString");

            return toRadixString(value, radix);
        }
    );
}