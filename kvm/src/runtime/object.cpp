#include "runtime.hpp"
#include "vm.hpp"

#include <cstdint>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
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

}

void registerRuntimeObject(Runtime& runtime) {
    runtime.registerFunction(
        "objectHashCode",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const RegisterValue& value =
                arguments.at(0);

            if (isNull(value)) {
                return std::int32_t{0};
            }

            const ObjectReference& reference =
                requireObjectReference(
                    value,
                    "objectHashCode"
                );

            return static_cast<std::int32_t>(
                reference.index & 0x7FFFFFFFU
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

            if (isNull(left) || isNull(right)) {
                return isNull(left) && isNull(right);
            }

            const ObjectReference& leftReference =
                requireObjectReference(
                    left,
                    "objectEquals"
                );

            const ObjectReference& rightReference =
                requireObjectReference(
                    right,
                    "objectEquals"
                );

            return leftReference == rightReference;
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