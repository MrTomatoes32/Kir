#include "runtime.hpp"

#include <array>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <string>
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

std::string generateUUID() {
    static std::random_device device;

    std::array<std::uint8_t, 16> bytes{};

    for (auto& value : bytes) {
        value = static_cast<std::uint8_t>(
            device() & 0xFFU
        );
    }

    // UUID version 4.
    bytes[6] = static_cast<std::uint8_t>(
        (bytes[6] & 0x0FU) | 0x40U
    );

    // RFC 9562 variant.
    bytes[8] = static_cast<std::uint8_t>(
        (bytes[8] & 0x3FU) | 0x80U
    );

    constexpr char HEX[] =
        "0123456789abcdef";

    std::string result;
    result.reserve(36);

    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (
            i == 4 ||
            i == 6 ||
            i == 8 ||
            i == 10
        ) {
            result.push_back('-');
        }

        result.push_back(
            HEX[bytes[i] >> 4]
        );

        result.push_back(
            HEX[bytes[i] & 0x0FU]
        );
    }

    return result;
}

int hexValue(char value) {
    if (value >= '0' && value <= '9') {
        return value - '0';
    }

    if (value >= 'a' && value <= 'f') {
        return value - 'a' + 10;
    }

    if (value >= 'A' && value <= 'F') {
        return value - 'A' + 10;
    }

    return -1;
}

bool isValidUUID(const std::string& value) {
    if (value.size() != 36) {
        return false;
    }

    constexpr std::array<std::size_t, 4> DASHES = {
        8, 13, 18, 23
    };

    for (const auto position : DASHES) {
        if (value[position] != '-') {
            return false;
        }
    }

    for (std::size_t i = 0; i < value.size(); ++i) {
        if (
            i == 8 ||
            i == 13 ||
            i == 18 ||
            i == 23
        ) {
            continue;
        }

        if (hexValue(value[i]) < 0) {
            return false;
        }
    }

    const int version = hexValue(value[14]);
    const int variant = hexValue(value[19]);

    if (version < 1 || version > 8) {
        return false;
    }

    if ((variant & 0x0C) != 0x08) {
        return false;
    }

    return true;
}

}

void registerRuntimeUUID(Runtime& runtime) {
    runtime.registerFunction(
        "uuidGenerate",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "uuidGenerate"
            );

            return generateUUID();
        }
    );

    runtime.registerFunction(
        "uuidIsValid",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "uuidIsValid"
            );

            return isValidUUID(
                getStringArgument(
                    arguments,
                    0,
                    "uuidIsValid"
                )
            );
        }
    );
}