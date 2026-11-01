#include "runtime.hpp"
#include "vm.hpp"

#include <cstdint>
#include <functional>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace {

const ObjectReference& requireObjectReference(
    const RegisterValue& value,
    const char* operation
) {
    const auto* reference =
        std::get_if<ObjectReference>(&value);

    if (reference == nullptr) {
        throw std::runtime_error(
            std::string(operation) +
            ": expected an object reference"
        );
    }

    return *reference;
}

bool isNull(const RegisterValue& value) {
    return std::holds_alternative<NullValue>(value);
}

std::int32_t hashRegisterValue(
    const RegisterValue& value
) {
    return std::visit(
        [](const auto& item) -> std::int32_t {
            using T = std::decay_t<decltype(item)>;

            std::size_t hash = 0;

            if constexpr (
                std::is_same_v<T, NullValue>
            ) {
                hash = 0;
            }
            else if constexpr (
                std::is_same_v<T, ObjectReference> ||
                std::is_same_v<T, ArrayReference>
            ) {
                hash = item.index;
            }
            else if constexpr (
                std::is_same_v<T, KirSize>
            ) {
                hash = std::hash<std::int64_t>{}(
                    item.value
                );
            }
            else if constexpr (
                std::is_same_v<T, KirUSize>
            ) {
                hash = std::hash<std::uint64_t>{}(
                    item.value
                );
            }
            else {
                hash = std::hash<T>{}(item);
            }

            return static_cast<std::int32_t>(
                hash & 0x7FFFFFFFU
            );
        },
        value
    );
}

}

void registerRuntimeObject(Runtime& runtime) {
    runtime.registerFunction(
        "objectHashCode",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            return hashRegisterValue(
                arguments.at(0)
            );
        }
    );

    runtime.registerFunction(
        "objectEquals",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const RegisterValue& left =
                arguments.at(0);

            const RegisterValue& right =
                arguments.at(1);

            return left == right;
        }
    );

    runtime.registerFunction(
        "objectToString",
        [](VM& vm, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const RegisterValue& value =
                arguments.at(0);

            if (isNull(value)) {
                return std::string("null");
            }

            const ObjectReference& reference =
                requireObjectReference(
                    value,
                    "objectToString"
                );

            std::ostringstream result;

            result
                << vm.getObjectClassName(reference)
                << '@'
                << std::hex
                << reference.index;

            return result.str();
        }
    );
}