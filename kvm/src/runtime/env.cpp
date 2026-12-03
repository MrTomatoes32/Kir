#include "runtime.hpp"
#include "path.hpp"

#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#include <stdlib.h>
#else
#include <unistd.h>
#endif

namespace {

namespace fs = std::filesystem;

std::string lastEnvError;

void clearEnvError() {
    lastEnvError.clear();
}

void setEnvError(
    const std::string& functionName,
    const std::string& message
) {
    lastEnvError = functionName + ": " + message;
}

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

const std::string& getStringArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<std::string>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a string argument"
        );
    }

    return *value;
}

bool validEnvName(const std::string& name) {
    return !name.empty() &&
           name.find('=') == std::string::npos &&
           name.find('\0') == std::string::npos;
}

template <typename T, typename Action>
T safeEnvOperation(
    const char* functionName,
    const T& fallback,
    Action&& action
) {
    try {
        T result = action();
        clearEnvError();
        return result;
    } catch (const std::exception& error) {
        setEnvError(functionName, error.what());
        return fallback;
    }
}

}

void registerRuntimeEnv(Runtime& runtime) {
    runtime.registerFunction(
        "envHas",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "envHas");

            const auto& name =
                getStringArgument(arguments, 0, "envHas");

            return safeEnvOperation<bool>(
                "envHas",
                false,
                [&]() {
                    if (!validEnvName(name)) {
                        throw std::runtime_error(
                            "invalid environment variable name"
                        );
                    }

                    return std::getenv(name.c_str()) != nullptr;
                }
            );
        }
    );

    runtime.registerFunction(
        "envGet",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "envGet");

            const auto& name =
                getStringArgument(arguments, 0, "envGet");

            return safeEnvOperation<std::string>(
                "envGet",
                "",
                [&]() {
                    if (!validEnvName(name)) {
                        throw std::runtime_error(
                            "invalid environment variable name"
                        );
                    }

                    const char* value = std::getenv(name.c_str());

                    if (value == nullptr) {
                        throw std::runtime_error(
                            "environment variable does not exist"
                        );
                    }

                    return std::string(value);
                }
            );
        }
    );

    runtime.registerFunction(
        "envSet",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "envSet");

            const auto& name =
                getStringArgument(arguments, 0, "envSet");
            const auto& value =
                getStringArgument(arguments, 1, "envSet");

            return safeEnvOperation<bool>(
                "envSet",
                false,
                [&]() {
                    if (!validEnvName(name)) {
                        throw std::runtime_error(
                            "invalid environment variable name"
                        );
                    }

#ifdef _WIN32
                    if (_putenv_s(name.c_str(), value.c_str()) != 0) {
                        throw std::runtime_error(
                            "failed to set environment variable"
                        );
                    }
#else
                    if (setenv(
                            name.c_str(),
                            value.c_str(),
                            1
                        ) != 0) {
                        throw std::runtime_error(
                            "failed to set environment variable"
                        );
                    }
#endif

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "envRemove",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "envRemove");

            const auto& name =
                getStringArgument(arguments, 0, "envRemove");

            return safeEnvOperation<bool>(
                "envRemove",
                false,
                [&]() {
                    if (!validEnvName(name)) {
                        throw std::runtime_error(
                            "invalid environment variable name"
                        );
                    }

#ifdef _WIN32
                    if (_putenv_s(name.c_str(), "") != 0) {
                        throw std::runtime_error(
                            "failed to remove environment variable"
                        );
                    }
#else
                    if (unsetenv(name.c_str()) != 0) {
                        throw std::runtime_error(
                            "failed to remove environment variable"
                        );
                    }
#endif

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "envCurrentDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments, 0, "envCurrentDirectory"
            );

            return safeEnvOperation<std::string>(
                "envCurrentDirectory",
                "",
                []() {
                    return KirPath::toUtf8(fs::current_path());
                }
            );
        }
    );

    runtime.registerFunction(
        "envChangeDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments, 1, "envChangeDirectory"
            );

            const auto& path =
                getStringArgument(
                    arguments, 0, "envChangeDirectory"
                );

            return safeEnvOperation<bool>(
                "envChangeDirectory",
                false,
                [&]() {
                    fs::current_path(KirPath::fromUtf8(path));
                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "envLastError",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 0, "envLastError");
            return lastEnvError;
        }
    );
}