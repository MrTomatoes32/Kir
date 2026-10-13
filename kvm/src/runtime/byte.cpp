#include "runtime.hpp"

#include <charconv>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>
#include <algorithm>
#include <cstddef>

namespace {

bool isValidRadix(std::int32_t radix) {
    return radix >= 2 && radix <= 36;
}

bool parseByteValue(
    const std::string& value,
    std::int32_t radix,
    std::int8_t& result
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
        parsedValue < -128 ||
        parsedValue > 127
    ) {
        return false;
    }

    result = static_cast<std::int8_t>(parsedValue);
    return true;
}

std::string toRadixString(
    std::int64_t value,
    std::int32_t radix
) {
    if (!isValidRadix(radix)) {
        throw std::runtime_error(
            "Byte radix must be between 2 and 36"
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

std::int8_t getByteArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<std::int8_t>(&arguments[index]);

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a byte argument"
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

void registerRuntimeByte(Runtime& runtime) {
    runtime.registerFunction(
        "byteParse",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "byteParse");

            const auto& value =
                getStringArgument(arguments, 0, "byteParse");

            std::int8_t result = 0;

            if (!parseByteValue(value, 10, result)) {
                throw std::runtime_error(
                    "Invalid or out-of-range byte: " + value
                );
            }

            return result;
        }
    );

    runtime.registerFunction(
        "byteIsValid",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "byteIsValid");

            const auto& value =
                getStringArgument(arguments, 0, "byteIsValid");

            std::int8_t result = 0;
            return parseByteValue(value, 10, result);
        }
    );

    runtime.registerFunction(
        "byteToString",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "byteToString");

            return std::to_string(
                static_cast<int>(
                    getByteArgument(arguments, 0, "byteToString")
                )
            );
        }
    );

    runtime.registerFunction(
        "byteParseRadix",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "byteParseRadix");

            const auto& value =
                getStringArgument(arguments, 0, "byteParseRadix");

            const auto radix =
                getIntArgument(arguments, 1, "byteParseRadix");

            if (!isValidRadix(radix)) {
                throw std::runtime_error(
                    "Byte radix must be between 2 and 36"
                );
            }

            std::int8_t result = 0;

            if (!parseByteValue(value, radix, result)) {
                throw std::runtime_error(
                    "Invalid or out-of-range byte: " + value
                );
            }

            return result;
        }
    );

    runtime.registerFunction(
        "byteToRadixString",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "byteToRadixString");

            const auto value =
                getByteArgument(arguments, 0, "byteToRadixString");

            const auto radix =
                getIntArgument(arguments, 1, "byteToRadixString");

            return toRadixString(value, radix);
        }
    );
}