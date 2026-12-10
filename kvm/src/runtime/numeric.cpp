#include "runtime.hpp"

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void checkArgumentCount(
    const std::vector<RegisterValue>& arguments,
    const char* functionName
) {
    if (arguments.size() != 1) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects 1 argument"
        );
    }
}

template<typename T>
T getArgument(
    const std::vector<RegisterValue>& arguments,
    const char* functionName,
    const char* typeName
) {
    const auto* value =
        std::get_if<T>(&arguments[0]);

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a " +
            typeName +
            " argument"
        );
    }

    return *value;
}

}

void registerRuntimeNumericConversion(Runtime& runtime) {
    runtime.registerFunction(
        "byteToInt",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, "byteToInt");

            return static_cast<std::int32_t>(
                getArgument<std::int8_t>(
                    arguments,
                    "byteToInt",
                    "byte"
                )
            );
        }
    );

    runtime.registerFunction(
        "intToByte",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, "intToByte");

            const auto value =
                getArgument<std::int32_t>(
                    arguments,
                    "intToByte",
                    "int"
                );

            if (
                value < std::numeric_limits<std::int8_t>::min() ||
                value > std::numeric_limits<std::int8_t>::max()
            ) {
                throw std::runtime_error(
                    "intToByte: value is outside the byte range"
                );
            }

            return static_cast<std::int8_t>(value);
        }
    );

    runtime.registerFunction(
        "shortToInt",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, "shortToInt");

            return static_cast<std::int32_t>(
                getArgument<std::int16_t>(
                    arguments,
                    "shortToInt",
                    "short"
                )
            );
        }
    );

    runtime.registerFunction(
        "intToShort",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, "intToShort");

            const auto value =
                getArgument<std::int32_t>(
                    arguments,
                    "intToShort",
                    "int"
                );

            if (
                value < std::numeric_limits<std::int16_t>::min() ||
                value > std::numeric_limits<std::int16_t>::max()
            ) {
                throw std::runtime_error(
                    "intToShort: value is outside the short range"
                );
            }

            return static_cast<std::int16_t>(value);
        }
    );

    runtime.registerFunction(
        "longToInt",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, "longToInt");

            const auto value =
                getArgument<std::int64_t>(
                    arguments,
                    "longToInt",
                    "long"
                );

            if (
                value < std::numeric_limits<std::int32_t>::min() ||
                value > std::numeric_limits<std::int32_t>::max()
            ) {
                throw std::runtime_error(
                    "longToInt: value is outside the int range"
                );
            }

            return static_cast<std::int32_t>(value);
        }
    );

    runtime.registerFunction(
        "intToLong",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, "intToLong");

            return static_cast<std::int64_t>(
                getArgument<std::int32_t>(
                    arguments,
                    "intToLong",
                    "int"
                )
            );
        }
    );

    runtime.registerFunction(
        "sizeToInt",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, "sizeToInt");

            const auto value =
                getArgument<KirSize>(
                    arguments,
                    "sizeToInt",
                    "size"
                ).value;

            if (
                value < std::numeric_limits<std::int32_t>::min() ||
                value > std::numeric_limits<std::int32_t>::max()
            ) {
                throw std::runtime_error(
                    "sizeToInt: value is outside the int range"
                );
            }

            return static_cast<std::int32_t>(value);
        }
    );

    runtime.registerFunction(
        "intToSize",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, "intToSize");

            return KirSize{
                static_cast<std::int64_t>(
                    getArgument<std::int32_t>(
                        arguments,
                        "intToSize",
                        "int"
                    )
                )
            };
        }
    );

    runtime.registerFunction(
        "sizeToLong",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, "sizeToLong");

            return getArgument<KirSize>(
                arguments,
                "sizeToLong",
                "size"
            ).value;
        }
    );

    runtime.registerFunction(
        "longToSize",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, "longToSize");

            return KirSize{
                getArgument<std::int64_t>(
                    arguments,
                    "longToSize",
                    "long"
                )
            };
        }
    );
}