#include "runtime.hpp"

#include <stdexcept>
#include <utility>

void registerRuntimeWriteOut(Runtime& runtime);
void registerRuntimeString(Runtime& runtime);

Runtime::Runtime() {
    registerRuntimeWriteOut(*this);
    registerRuntimeString(*this);
}

RegisterValue Runtime::invoke(
    VM& vm,
    const std::string& name,
    const std::vector<RegisterValue>& arguments
) const {
    auto it = functions.find(name);

    if (it == functions.end()) {
        throw std::runtime_error(
            "Unknown runtime function: " + name
        );
    }

    return it->second(vm, arguments);
}

void Runtime::registerFunction(
    const std::string& name,
    RuntimeFunction function
) {
    if (name.empty()) {
        throw std::runtime_error(
            "Runtime function name cannot be empty"
        );
    }

    if (!function) {
        throw std::runtime_error(
            "Runtime function cannot be empty"
        );
    }

    auto [it, inserted] =
        functions.emplace(name, std::move(function));

    if (!inserted) {
        throw std::runtime_error(
            "Runtime function already registered: " + name
        );
    }
}