#include "runtime.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

void registerRuntimeInput(Runtime& runtime) {
    runtime.registerFunction(
        "readInput",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    "readInput expects 1 argument"
                );
            }

            const auto* prompt =
                std::get_if<std::string>(&arguments[0]);

            if (prompt == nullptr) {
                throw std::runtime_error(
                    "readInput expects string"
                );
            }

            std::cout << *prompt << std::flush;

            std::string result;
            std::getline(std::cin, result);

            return result;
        }
    );
}