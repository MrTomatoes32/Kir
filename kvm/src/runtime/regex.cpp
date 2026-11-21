#include "runtime.hpp"

#include <cstdint>
#include <limits>
#include <regex>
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
            " argument(s), received " +
            std::to_string(arguments.size())
        );
    }
}

const std::string& getStringArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<std::string>(
            &arguments.at(index)
        );

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a string argument at index " +
            std::to_string(index)
        );
    }

    return *value;
}

std::int32_t getIntArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<std::int32_t>(
            &arguments.at(index)
        );

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects an int argument"
        );
    }

    return *value;
}

std::regex compileRegex(
    const std::string& pattern,
    bool ignoreCase = false
) {
    auto flags =
        std::regex_constants::ECMAScript;

    if (ignoreCase) {
        flags |= std::regex_constants::icase;
    }

    try {
        return std::regex(pattern, flags);
    }
    catch (const std::regex_error& error) {
        throw std::runtime_error(
            "Invalid regular expression: " +
            std::string(error.what())
        );
    }
}

std::string regexFindImpl(
    const std::string& pattern,
    const std::string& input,
    bool ignoreCase
) {
    const auto expression =
        compileRegex(pattern, ignoreCase);

    std::smatch match;

    if (!std::regex_search(
            input,
            match,
            expression
        )) {
        return "";
    }

    return match.str(0);
}

std::int64_t regexFindPosition(
    const std::string& pattern,
    const std::string& input,
    bool findEnd
) {
    const auto expression =
        compileRegex(pattern);

    std::smatch match;

    if (!std::regex_search(
            input,
            match,
            expression
        )) {
        return -1;
    }

    const auto position =
        match.position(0);

    const auto length =
        match.length(0);

    const auto result =
        findEnd
            ? position + length
            : position;

    if (
        result >
        std::numeric_limits<std::int64_t>::max()
    ) {
        throw std::runtime_error(
            "Regex match position is too large"
        );
    }

    return static_cast<std::int64_t>(result);
}

std::string regexReplaceImpl(
    const std::string& pattern,
    const std::string& input,
    const std::string& replacement,
    bool replaceAll,
    bool ignoreCase
) {
    const auto expression =
        compileRegex(pattern, ignoreCase);

    auto flags =
        std::regex_constants::format_default;

    if (!replaceAll) {
        flags |= std::regex_constants::format_first_only;
    }

    return std::regex_replace(
        input,
        expression,
        replacement,
        flags
    );
}

std::string regexEscapeImpl(
    const std::string& value
) {
    static constexpr char SPECIAL[] =
        "\\.^$|()[]{}*+?";

    std::string result;
    result.reserve(value.size() * 2);

    for (char character : value) {
        bool isSpecial = false;

        for (char special : SPECIAL) {
            if (character == special) {
                isSpecial = true;
                break;
            }
        }

        if (isSpecial) {
            result.push_back('\\');
        }

        result.push_back(character);
    }

    return result;
}

}

void registerRuntimeRegex(Runtime& runtime) {
    runtime.registerFunction(
        "regexIsMatch",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "regexIsMatch"
            );

            const auto& pattern =
                getStringArgument(
                    arguments,
                    0,
                    "regexIsMatch"
                );

            const auto& input =
                getStringArgument(
                    arguments,
                    1,
                    "regexIsMatch"
                );

            const auto expression =
                compileRegex(pattern);

            return std::regex_search(
                input,
                expression
            );
        }
    );

    runtime.registerFunction(
        "regexIsMatchIgnoreCase",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "regexIsMatchIgnoreCase"
            );

            const auto& pattern =
                getStringArgument(
                    arguments,
                    0,
                    "regexIsMatchIgnoreCase"
                );

            const auto& input =
                getStringArgument(
                    arguments,
                    1,
                    "regexIsMatchIgnoreCase"
                );

            const auto expression =
                compileRegex(pattern, true);

            return std::regex_search(
                input,
                expression
            );
        }
    );

    runtime.registerFunction(
        "regexFind",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "regexFind"
            );

            return regexFindImpl(
                getStringArgument(
                    arguments, 0, "regexFind"
                ),
                getStringArgument(
                    arguments, 1, "regexFind"
                ),
                false
            );
        }
    );

    runtime.registerFunction(
        "regexFindIgnoreCase",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "regexFindIgnoreCase"
            );

            return regexFindImpl(
                getStringArgument(
                    arguments, 0, "regexFindIgnoreCase"
                ),
                getStringArgument(
                    arguments, 1, "regexFindIgnoreCase"
                ),
                true
            );
        }
    );

    runtime.registerFunction(
        "regexFindGroup",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                3,
                "regexFindGroup"
            );

            const auto& pattern =
                getStringArgument(
                    arguments, 0, "regexFindGroup"
                );

            const auto& input =
                getStringArgument(
                    arguments, 1, "regexFindGroup"
                );

            const auto groupIndex =
                getIntArgument(
                    arguments, 2, "regexFindGroup"
                );

            if (groupIndex < 0) {
                throw std::runtime_error(
                    "Regex group index cannot be negative"
                );
            }

            const auto expression =
                compileRegex(pattern);

            std::smatch match;

            if (!std::regex_search(
                    input,
                    match,
                    expression
                )) {
                return std::string{};
            }

            const auto index =
                static_cast<std::size_t>(groupIndex);

            if (index >= match.size()) {
                throw std::runtime_error(
                    "Regex group index is out of range"
                );
            }

            if (!match[index].matched) {
                return std::string{};
            }

            return match.str(index);
        }
    );

    runtime.registerFunction(
        "regexFindStart",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "regexFindStart"
            );

            return regexFindPosition(
                getStringArgument(
                    arguments, 0, "regexFindStart"
                ),
                getStringArgument(
                    arguments, 1, "regexFindStart"
                ),
                false
            );
        }
    );

    runtime.registerFunction(
        "regexFindEnd",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "regexFindEnd"
            );

            return regexFindPosition(
                getStringArgument(
                    arguments, 0, "regexFindEnd"
                ),
                getStringArgument(
                    arguments, 1, "regexFindEnd"
                ),
                true
            );
        }
    );

    runtime.registerFunction(
        "regexCount",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "regexCount"
            );

            const auto& pattern =
                getStringArgument(
                    arguments, 0, "regexCount"
                );

            const auto& input =
                getStringArgument(
                    arguments, 1, "regexCount"
                );

            const auto expression =
                compileRegex(pattern);

            std::size_t count = 0;

            for (
                auto it = std::sregex_iterator(
                    input.begin(),
                    input.end(),
                    expression
                );
                it != std::sregex_iterator();
                ++it
            ) {
                ++count;
            }

            if (
                count >
                static_cast<std::size_t>(
                    std::numeric_limits<std::int64_t>::max()
                )
            ) {
                throw std::runtime_error(
                    "Regex match count is too large"
                );
            }

            return KirSize{
                static_cast<std::int64_t>(count)
            };
        }
    );

    runtime.registerFunction(
        "regexReplace",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                3,
                "regexReplace"
            );

            return regexReplaceImpl(
                getStringArgument(
                    arguments, 0, "regexReplace"
                ),
                getStringArgument(
                    arguments, 1, "regexReplace"
                ),
                getStringArgument(
                    arguments, 2, "regexReplace"
                ),
                false,
                false
            );
        }
    );

    runtime.registerFunction(
        "regexReplaceAll",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                3,
                "regexReplaceAll"
            );

            return regexReplaceImpl(
                getStringArgument(
                    arguments, 0, "regexReplaceAll"
                ),
                getStringArgument(
                    arguments, 1, "regexReplaceAll"
                ),
                getStringArgument(
                    arguments, 2, "regexReplaceAll"
                ),
                true,
                false
            );
        }
    );

    runtime.registerFunction(
        "regexReplaceAllIgnoreCase",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                3,
                "regexReplaceAllIgnoreCase"
            );

            return regexReplaceImpl(
                getStringArgument(
                    arguments, 0, "regexReplaceAllIgnoreCase"
                ),
                getStringArgument(
                    arguments, 1, "regexReplaceAllIgnoreCase"
                ),
                getStringArgument(
                    arguments, 2, "regexReplaceAllIgnoreCase"
                ),
                true,
                true
            );
        }
    );

    runtime.registerFunction(
        "regexEscape",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "regexEscape"
            );

            return regexEscapeImpl(
                getStringArgument(
                    arguments, 0, "regexEscape"
                )
            );
        }
    );
}