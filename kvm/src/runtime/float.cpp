#include "runtime.hpp"

#include <charconv>
#include <cmath>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {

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
    if (index >= arguments.size()) {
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

double getFloatArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    if (index >= arguments.size()) {
        throw std::runtime_error(
            std::string(functionName) +
            " received too few arguments"
        );
    }

    const auto* value =
        std::get_if<double>(&arguments[index]);

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a float argument"
        );
    }

    return *value;
}

bool parseFloat(
    const std::string& value,
    double& result
) {
    if (value.empty()) {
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
        std::chars_format::general
    );

    return
        parsed.ec == std::errc{} &&
        parsed.ptr == end &&
        std::isfinite(result);
}

}

void registerRuntimeFloat(Runtime& runtime) {
    runtime.registerFunction(
        "floatParse",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "floatParse"
            );

            const auto& value =
                getStringArgument(
                    arguments,
                    0,
                    "floatParse"
                );

            double result = 0.0;

            if (!parseFloat(value, result)) {
                throw std::runtime_error(
                    "Invalid or out-of-range float: " + value
                );
            }

            return result;
        }
    );

    runtime.registerFunction(
        "floatIsValid",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "floatIsValid"
            );

            const auto& value =
                getStringArgument(
                    arguments,
                    0,
                    "floatIsValid"
                );

            double result = 0.0;

            return parseFloat(value, result);
        }
    );

    runtime.registerFunction(
        "floatToString",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "floatToString"
            );

            const double value =
                getFloatArgument(
                    arguments,
                    0,
                    "floatToString"
                );

            if (!std::isfinite(value)) {
                throw std::runtime_error(
                    "Cannot convert a non-finite float to string"
                );
            }

            char buffer[128];

            const auto result = std::to_chars(
                buffer,
                buffer + sizeof(buffer),
                value,
                std::chars_format::general
            );

            if (result.ec != std::errc{}) {
                throw std::runtime_error(
                    "Failed to convert float to string"
                );
            }

            return std::string(
                buffer,
                result.ptr
            );
        }
    );
}
