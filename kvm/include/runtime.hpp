#pragma once

#include "bytecode.hpp"

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

class VM;

using RuntimeFunction = std::function<
    RegisterValue(
        VM&,
        const std::vector<RegisterValue>&
    )
>;

class Runtime {
public:
    Runtime();

    RegisterValue invoke(
        VM& vm,
        const std::string& name,
        const std::vector<RegisterValue>& arguments
    ) const;

    void registerFunction(
        const std::string& name,
        RuntimeFunction function
    );

private:
    std::unordered_map<
        std::string,
        RuntimeFunction
    > functions;
};