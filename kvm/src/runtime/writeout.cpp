#include "runtime.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

void registerRuntimeWriteOut(Runtime& runtime) {
    runtime.registerFunction(
        "writeChar",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeChar expects 1 argument"
                );
            }

            const auto* value = std::get_if<char32_t>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeChar expects char"
                );
            }

            std::cout << static_cast<char>(*value);

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeString",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeString expects 1 argument"
                );
            }

            const auto* value = std::get_if<std::string>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeString expects string"
                );
            }

            std::cout << *value;

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeInt",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeInt expects 1 argument"
                );
            }

            const auto* value = std::get_if<std::int32_t>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeInt expects int"
                );
            }

            std::cout << *value;

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeUInt",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeUInt expects 1 argument"
                );
            }

            const auto* value = std::get_if<std::uint32_t>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeUInt expects uint"
                );
            }

            std::cout << *value;

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeLong",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeLong expects 1 argument"
                );
            }

            const auto* value = std::get_if<std::int64_t>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeLong expects long"
                );
            }

            std::cout << *value;

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeULong",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeULong expects 1 argument"
                );
            }

            const auto* value = std::get_if<std::uint64_t>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeULong expects ulong"
                );
            }

            std::cout << *value;

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeSize",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeSize expects 1 argument"
                );
            }

            const auto* value = std::get_if<KirSize>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeSize expects size"
                );
            }

            std::cout << value->value;

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeUSize",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeUSize expects 1 argument"
                );
            }

            const auto* value = std::get_if<KirUSize>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeUSize expects usize"
                );
            }

            std::cout << value->value;

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeFloat",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeFloat expects 1 argument"
                );
            }

            const auto* value = std::get_if<double>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeFloat expects float"
                );
            }

            std::cout << *value;

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeBool",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeBool expects 1 argument"
                );
            }

            const auto* value = std::get_if<bool>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeBool expects bool"
                );
            }

            std::cout << (*value ? "true" : "false");

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeByte",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeByte expects 1 argument"
                );
            }

            const auto* value = std::get_if<std::int8_t>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeByte expects byte"
                );
            }

            std::cout << static_cast<int>(*value);

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeUByte",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeUByte expects 1 argument"
                );
            }

            const auto* value = std::get_if<std::uint8_t>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeUByte expects ubyte"
                );
            }

            std::cout << static_cast<unsigned int>(*value);

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeShort",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeShort expects 1 argument"
                );
            }

            const auto* value = std::get_if<std::int16_t>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeShort expects short"
                );
            }

            std::cout << static_cast<int>(*value);

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeUShort",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "writeUShort expects 1 argument"
                );
            }

            const auto* value = std::get_if<std::uint16_t>(&arguments[0]);

            if (!value) {
                throw std::runtime_error(
                    "writeUShort expects ushort"
                );
            }

            std::cout << static_cast<unsigned int>(*value);

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeLine",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            if (!arguments.empty()) {
                throw std::runtime_error(
                    "writeLine expects 0 arguments"
                );
            }

            std::cout << '\n' << std::flush;

            return NullValue{};
        }
    );
}