#include "runtime.hpp"
#include "vm.hpp"

#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

void checkArgumentCount(
    const std::vector<RegisterValue>& arguments,
    std::size_t expected,
    const char* functionName
) {
    if (arguments.size() != expected) {
        throw std::runtime_error(
            std::string(functionName) + " expects " +
            std::to_string(expected) + " argument(s)"
        );
    }
}

template<typename T>
T getArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const T* value = std::get_if<T>(
        &arguments.at(index)
    );

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " received an argument with an invalid type"
        );
    }

    return *value;
}

std::uint16_t getFunctionIndex(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    return getArgument<std::uint16_t>(
        arguments,
        index,
        functionName
    );
}

template<typename... Args>
RegisterValue startThread(
    VM& vm,
    const std::vector<RegisterValue>& arguments,
    const char* functionName,
    Args&&... threadArguments
) {
    checkArgumentCount(
        arguments,
        sizeof...(Args) + 1,
        functionName
    );

    return vm.startThread(
        getFunctionIndex(
            arguments,
            0,
            functionName
        ),
        {
            std::forward<Args>(threadArguments)...
        }
    );
}

void registerThreadStartFunctions(Runtime& runtime) {
    runtime.registerFunction(
        "kvmThreadStart",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "kvmThreadStart");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStart"),
                {}
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadStartInt",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "kvmThreadStartInt");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStartInt"),
                {
                    getArgument<std::int32_t>(
                        arguments,
                        1,
                        "kvmThreadStartInt"
                    )
                }
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadStartLong",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "kvmThreadStartLong");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStartLong"),
                {
                    getArgument<std::int64_t>(
                        arguments,
                        1,
                        "kvmThreadStartLong"
                    )
                }
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadStartUInt",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "kvmThreadStartUInt");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStartUInt"),
                {
                    getArgument<std::uint32_t>(
                        arguments,
                        1,
                        "kvmThreadStartUInt"
                    )
                }
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadStartULong",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "kvmThreadStartULong");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStartULong"),
                {
                    getArgument<std::uint64_t>(
                        arguments,
                        1,
                        "kvmThreadStartULong"
                    )
                }
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadStartFloat",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "kvmThreadStartFloat");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStartFloat"),
                {
                    getArgument<double>(
                        arguments,
                        1,
                        "kvmThreadStartFloat"
                    )
                }
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadStartBool",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "kvmThreadStartBool");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStartBool"),
                {
                    getArgument<bool>(
                        arguments,
                        1,
                        "kvmThreadStartBool"
                    )
                }
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadStartChar",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "kvmThreadStartChar");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStartChar"),
                {
                    getArgument<char32_t>(
                        arguments,
                        1,
                        "kvmThreadStartChar"
                    )
                }
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadStartString",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "kvmThreadStartString");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStartString"),
                {
                    getArgument<std::string>(
                        arguments,
                        1,
                        "kvmThreadStartString"
                    )
                }
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadStartObject",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "kvmThreadStartObject");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStartObject"),
                {
                    getArgument<ObjectReference>(
                        arguments,
                        1,
                        "kvmThreadStartObject"
                    )
                }
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadStartInt2",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 3, "kvmThreadStartInt2");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStartInt2"),
                {
                    getArgument<std::int32_t>(
                        arguments,
                        1,
                        "kvmThreadStartInt2"
                    ),
                    getArgument<std::int32_t>(
                        arguments,
                        2,
                        "kvmThreadStartInt2"
                    )
                }
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadStartInt3",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 4, "kvmThreadStartInt3");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStartInt3"),
                {
                    getArgument<std::int32_t>(
                        arguments,
                        1,
                        "kvmThreadStartInt3"
                    ),
                    getArgument<std::int32_t>(
                        arguments,
                        2,
                        "kvmThreadStartInt3"
                    ),
                    getArgument<std::int32_t>(
                        arguments,
                        3,
                        "kvmThreadStartInt3"
                    )
                }
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadStartInt4",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 5, "kvmThreadStartInt4");

            return vm.startThread(
                getFunctionIndex(arguments, 0, "kvmThreadStartInt4"),
                {
                    getArgument<std::int32_t>(
                        arguments,
                        1,
                        "kvmThreadStartInt4"
                    ),
                    getArgument<std::int32_t>(
                        arguments,
                        2,
                        "kvmThreadStartInt4"
                    ),
                    getArgument<std::int32_t>(
                        arguments,
                        3,
                        "kvmThreadStartInt4"
                    ),
                    getArgument<std::int32_t>(
                        arguments,
                        4,
                        "kvmThreadStartInt4"
                    )
                }
            );
        }
    );
}

}

void registerRuntimeThread(Runtime& runtime) {
    registerThreadStartFunctions(runtime);

    runtime.registerFunction(
        "kvmThreadJoin",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "kvmThreadJoin");

            vm.joinThread(
                getArgument<std::uint32_t>(
                    arguments,
                    0,
                    "kvmThreadJoin"
                )
            );

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "kvmThreadDetach",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "kvmThreadDetach");

            vm.detachThread(
                getArgument<std::uint32_t>(
                    arguments,
                    0,
                    "kvmThreadDetach"
                )
            );

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "kvmThreadIsAlive",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "kvmThreadIsAlive");

            return vm.isThreadAlive(
                getArgument<std::uint32_t>(
                    arguments,
                    0,
                    "kvmThreadIsAlive"
                )
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadIsFinished",
        [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "kvmThreadIsFinished");

            return vm.isThreadFinished(
                getArgument<std::uint32_t>(
                    arguments,
                    0,
                    "kvmThreadIsFinished"
                )
            );
        }
    );

    runtime.registerFunction(
        "kvmThreadSleep",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "kvmThreadSleep");

            const std::int32_t milliseconds =
                getArgument<std::int32_t>(
                    arguments,
                    0,
                    "kvmThreadSleep"
                );

            if (milliseconds < 0) {
                throw std::runtime_error(
                    "kvmThreadSleep does not accept negative durations"
                );
            }

            std::this_thread::sleep_for(
                std::chrono::milliseconds(milliseconds)
            );

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "kvmThreadSleepMicros",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "kvmThreadSleepMicros");

            const std::int64_t microseconds =
                getArgument<std::int64_t>(
                    arguments,
                    0,
                    "kvmThreadSleepMicros"
                );

            if (microseconds < 0) {
                throw std::runtime_error(
                    "kvmThreadSleepMicros does not accept negative durations"
                );
            }

            std::this_thread::sleep_for(
                std::chrono::microseconds(microseconds)
            );

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "kvmThreadYield",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 0, "kvmThreadYield");

            std::this_thread::yield();

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "kvmThreadHardwareConcurrency",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "kvmThreadHardwareConcurrency"
            );

            const unsigned int count =
                std::thread::hardware_concurrency();

            return static_cast<std::uint32_t>(
                count == 0 ? 1 : count
            );
        }
    );
}