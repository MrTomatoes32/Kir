#include "runtime.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <mutex>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace {

struct RandomState {
    std::mutex mutex;
    std::mt19937_64 engine;
    std::normal_distribution<double> gaussian{0.0, 1.0};

    RandomState() {
        std::random_device device;
        std::seed_seq seed{
            device(),
            device(),
            device(),
            device()
        };

        engine.seed(seed);
    }
};

RandomState& getRandomState() {
    static RandomState state;
    return state;
}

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

template<typename T>
T getArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName,
    const char* typeName
) {
    if (index >= arguments.size()) {
        throw std::runtime_error(
            std::string(functionName) + " received too few arguments"
        );
    }

    const auto* value = std::get_if<T>(&arguments[index]);

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) + " expects a " + typeName + " argument"
        );
    }

    return *value;
}

template<typename T>
struct IntegerAdapter {
    using DrawType = std::conditional_t<
        (sizeof(T) < sizeof(int)),
        std::conditional_t<std::is_signed_v<T>, int, unsigned int>,
        T
    >;

    static DrawType minimum() {
        return static_cast<DrawType>(std::numeric_limits<T>::lowest());
    }

    static DrawType maximum() {
        return static_cast<DrawType>(std::numeric_limits<T>::max());
    }

    static DrawType read(
        const std::vector<RegisterValue>& arguments,
        std::size_t index,
        const char* functionName,
        const char* typeName
    ) {
        return static_cast<DrawType>(
            getArgument<T>(arguments, index, functionName, typeName)
        );
    }

    static RegisterValue write(DrawType value) {
        return static_cast<T>(value);
    }
};

template<>
struct IntegerAdapter<KirSize> {
    using DrawType = std::int64_t;

    static DrawType minimum() {
        return static_cast<DrawType>(
            std::numeric_limits<std::intptr_t>::lowest()
        );
    }

    static DrawType maximum() {
        return static_cast<DrawType>(
            std::numeric_limits<std::intptr_t>::max()
        );
    }

    static DrawType read(
        const std::vector<RegisterValue>& arguments,
        std::size_t index,
        const char* functionName,
        const char* typeName
    ) {
        return getArgument<KirSize>(
            arguments,
            index,
            functionName,
            typeName
        ).value;
    }

    static RegisterValue write(DrawType value) {
        return KirSize{value};
    }
};

template<>
struct IntegerAdapter<KirUSize> {
    using DrawType = std::uint64_t;

    static DrawType minimum() {
        return 0;
    }

    static DrawType maximum() {
        return static_cast<DrawType>(
            std::numeric_limits<std::uintptr_t>::max()
        );
    }

    static DrawType read(
        const std::vector<RegisterValue>& arguments,
        std::size_t index,
        const char* functionName,
        const char* typeName
    ) {
        return getArgument<KirUSize>(
            arguments,
            index,
            functionName,
            typeName
        ).value;
    }

    static RegisterValue write(DrawType value) {
        return KirUSize{value};
    }
};

template<typename T>
void registerIntegerFunctions(
    Runtime& runtime,
    const char* suffix,
    const char* typeName
) {
    using Adapter = IntegerAdapter<T>;
    using DrawType = typename Adapter::DrawType;

    const std::string baseName = "randomNext" + std::string(suffix);
    const std::string rangeName = baseName + "Range";

    runtime.registerFunction(
        baseName,
        [baseName](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 0, baseName.c_str());

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            std::uniform_int_distribution<DrawType> distribution(
                Adapter::minimum(),
                Adapter::maximum()
            );

            return Adapter::write(distribution(state.engine));
        }
    );

    runtime.registerFunction(
        rangeName,
        [rangeName, typeName](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, rangeName.c_str());

            const DrawType minimum = Adapter::read(
                arguments,
                0,
                rangeName.c_str(),
                typeName
            );

            const DrawType maximum = Adapter::read(
                arguments,
                1,
                rangeName.c_str(),
                typeName
            );

            if (minimum > maximum) {
                throw std::runtime_error(
                    rangeName + " minimum cannot be greater than maximum"
                );
            }

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            std::uniform_int_distribution<DrawType> distribution(
                minimum,
                maximum
            );

            return Adapter::write(distribution(state.engine));
        }
    );
}

bool isUnicodeScalar(std::uint32_t value) {
    return
        value <= 0x10FFFF &&
        !(value >= 0xD800 && value <= 0xDFFF);
}

char32_t getCharArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const char32_t value = getArgument<char32_t>(
        arguments,
        index,
        functionName,
        "char"
    );

    if (!isUnicodeScalar(static_cast<std::uint32_t>(value))) {
        throw std::runtime_error(
            std::string(functionName) + " received an invalid Unicode code point"
        );
    }

    return value;
}

char32_t drawChar(
    std::uint32_t minimum,
    std::uint32_t maximum,
    std::mt19937_64& engine,
    const char* functionName
) {
    if (!isUnicodeScalar(minimum) || !isUnicodeScalar(maximum)) {
        throw std::runtime_error(
            std::string(functionName) + " expects valid Unicode scalar values"
        );
    }

    if (minimum > maximum) {
        throw std::runtime_error(
            std::string(functionName) + " minimum cannot be greater than maximum"
        );
    }

    std::uint32_t leftCount = 0;
    std::uint32_t rightCount = 0;
    std::uint32_t rightStart = 0;

    if (minimum <= 0xD7FF) {
        const std::uint32_t leftEnd =
            maximum < 0xD7FF ? maximum : 0xD7FF;

        leftCount = leftEnd - minimum + 1;
    }

    if (maximum >= 0xE000) {
        rightStart = minimum > 0xE000 ? minimum : 0xE000;
        rightCount = maximum - rightStart + 1;
    }

    const std::uint32_t count = leftCount + rightCount;

    if (count == 0) {
        throw std::runtime_error(
            std::string(functionName) + " range contains no Unicode scalar values"
        );
    }

    std::uniform_int_distribution<std::uint32_t> distribution(0, count - 1);
    const std::uint32_t selected = distribution(engine);

    if (selected < leftCount) {
        return static_cast<char32_t>(minimum + selected);
    }

    return static_cast<char32_t>(rightStart + selected - leftCount);
}

std::string encodeUtf8(char32_t value) {
    const auto codePoint = static_cast<std::uint32_t>(value);

    if (!isUnicodeScalar(codePoint)) {
        throw std::runtime_error("Invalid Unicode code point");
    }

    std::string result;

    if (codePoint <= 0x7F) {
        result.push_back(static_cast<char>(codePoint));
    }
    else if (codePoint <= 0x7FF) {
        result.push_back(static_cast<char>(0xC0 | (codePoint >> 6)));
        result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    }
    else if (codePoint <= 0xFFFF) {
        result.push_back(static_cast<char>(0xE0 | (codePoint >> 12)));
        result.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
        result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    }
    else {
        result.push_back(static_cast<char>(0xF0 | (codePoint >> 18)));
        result.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
        result.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
        result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    }

    return result;
}

bool isContinuation(unsigned char value) {
    return (value & 0xC0) == 0x80;
}

std::vector<char32_t> decodeUtf8(const std::string& value) {
    std::vector<char32_t> result;
    result.reserve(value.size());

    std::size_t offset = 0;

    while (offset < value.size()) {
        const auto c0 = static_cast<unsigned char>(value[offset]);
        char32_t codePoint = 0;
        std::size_t length = 0;

        if (c0 <= 0x7F) {
            codePoint = c0;
            length = 1;
        }
        else if (c0 >= 0xC2 && c0 <= 0xDF) {
            if (offset + 1 >= value.size()) {
                throw std::runtime_error("Character set contains invalid UTF-8");
            }

            const auto c1 = static_cast<unsigned char>(value[offset + 1]);

            if (!isContinuation(c1)) {
                throw std::runtime_error("Character set contains invalid UTF-8");
            }

            codePoint =
                (static_cast<char32_t>(c0 & 0x1F) << 6) |
                static_cast<char32_t>(c1 & 0x3F);
            length = 2;
        }
        else if (c0 >= 0xE0 && c0 <= 0xEF) {
            if (offset + 2 >= value.size()) {
                throw std::runtime_error("Character set contains invalid UTF-8");
            }

            const auto c1 = static_cast<unsigned char>(value[offset + 1]);
            const auto c2 = static_cast<unsigned char>(value[offset + 2]);

            if (
                !isContinuation(c1) ||
                !isContinuation(c2) ||
                (c0 == 0xE0 && c1 < 0xA0) ||
                (c0 == 0xED && c1 >= 0xA0)
            ) {
                throw std::runtime_error("Character set contains invalid UTF-8");
            }

            codePoint =
                (static_cast<char32_t>(c0 & 0x0F) << 12) |
                (static_cast<char32_t>(c1 & 0x3F) << 6) |
                static_cast<char32_t>(c2 & 0x3F);
            length = 3;
        }
        else if (c0 >= 0xF0 && c0 <= 0xF4) {
            if (offset + 3 >= value.size()) {
                throw std::runtime_error("Character set contains invalid UTF-8");
            }

            const auto c1 = static_cast<unsigned char>(value[offset + 1]);
            const auto c2 = static_cast<unsigned char>(value[offset + 2]);
            const auto c3 = static_cast<unsigned char>(value[offset + 3]);

            if (
                !isContinuation(c1) ||
                !isContinuation(c2) ||
                !isContinuation(c3) ||
                (c0 == 0xF0 && c1 < 0x90) ||
                (c0 == 0xF4 && c1 > 0x8F)
            ) {
                throw std::runtime_error("Character set contains invalid UTF-8");
            }

            codePoint =
                (static_cast<char32_t>(c0 & 0x07) << 18) |
                (static_cast<char32_t>(c1 & 0x3F) << 12) |
                (static_cast<char32_t>(c2 & 0x3F) << 6) |
                static_cast<char32_t>(c3 & 0x3F);
            length = 4;
        }
        else {
            throw std::runtime_error("Character set contains invalid UTF-8");
        }

        if (!isUnicodeScalar(static_cast<std::uint32_t>(codePoint))) {
            throw std::runtime_error("Character set contains an invalid Unicode code point");
        }

        result.push_back(codePoint);
        offset += length;
    }

    return result;
}

std::size_t getStringLength(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const KirSize size = getArgument<KirSize>(
        arguments,
        index,
        functionName,
        "size"
    );

    if (size.value < 0) {
        throw std::runtime_error(
            std::string(functionName) + " length cannot be negative"
        );
    }

    const auto unsignedLength = static_cast<std::uint64_t>(size.value);

    if (
        unsignedLength >
        static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())
    ) {
        throw std::runtime_error(
            std::string(functionName) + " length exceeds the platform limit"
        );
    }

    const auto length = static_cast<std::size_t>(unsignedLength);

    if (length > std::string{}.max_size() / 4) {
        throw std::runtime_error(
            std::string(functionName) + " requested string is too large"
        );
    }

    return length;
}

std::string generateString(
    std::size_t length,
    const std::vector<char32_t>& characters,
    std::mt19937_64& engine,
    const char* functionName
) {
    if (characters.empty()) {
        throw std::runtime_error(
            std::string(functionName) + " character set cannot be empty"
        );
    }

    std::uniform_int_distribution<std::size_t> distribution(
        0,
        characters.size() - 1
    );

    std::string result;
    result.reserve(length);

    for (std::size_t i = 0; i < length; ++i) {
        result += encodeUtf8(characters[distribution(engine)]);
    }

    return result;
}

}

void registerRuntimeRandom(Runtime& runtime) {
    registerIntegerFunctions<std::int8_t>(runtime, "Byte", "byte");
    registerIntegerFunctions<std::uint8_t>(runtime, "UByte", "ubyte");
    registerIntegerFunctions<std::int16_t>(runtime, "Short", "short");
    registerIntegerFunctions<std::uint16_t>(runtime, "UShort", "ushort");
    registerIntegerFunctions<std::int32_t>(runtime, "Int", "int");
    registerIntegerFunctions<std::uint32_t>(runtime, "UInt", "uint");
    registerIntegerFunctions<std::int64_t>(runtime, "Long", "long");
    registerIntegerFunctions<std::uint64_t>(runtime, "ULong", "ulong");
    registerIntegerFunctions<KirSize>(runtime, "Size", "size");
    registerIntegerFunctions<KirUSize>(runtime, "USize", "usize");

    runtime.registerFunction(
        "randomNextFloat",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 0, "randomNextFloat");

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            std::uniform_real_distribution<double> distribution(0.0, 1.0);
            return distribution(state.engine);
        }
    );

    runtime.registerFunction(
        "randomNextFloatRange",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "randomNextFloatRange");

            const double minimum = getArgument<double>(
                arguments,
                0,
                "randomNextFloatRange",
                "float"
            );

            const double maximum = getArgument<double>(
                arguments,
                1,
                "randomNextFloatRange",
                "float"
            );

            if (!std::isfinite(minimum) || !std::isfinite(maximum)) {
                throw std::runtime_error(
                    "randomNextFloatRange bounds must be finite"
                );
            }

            if (minimum > maximum) {
                throw std::runtime_error(
                    "randomNextFloatRange minimum cannot be greater than maximum"
                );
            }

            if (minimum == maximum) {
                return minimum;
            }

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            std::uniform_real_distribution<double> distribution(0.0, 1.0);
            return std::lerp(
                minimum,
                maximum,
                distribution(state.engine)
            );
        }
    );

    runtime.registerFunction(
        "randomNextBool",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 0, "randomNextBool");

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            std::bernoulli_distribution distribution(0.5);
            return distribution(state.engine);
        }
    );

    runtime.registerFunction(
        "randomSetSeed",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "randomSetSeed");

            const std::int64_t seed = getArgument<std::int64_t>(
                arguments,
                0,
                "randomSetSeed",
                "long"
            );

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            state.engine.seed(static_cast<std::uint64_t>(seed));
            state.gaussian.reset();
            return NullValue{};
        }
    );

    runtime.registerFunction(
        "randomSetSeedInt",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "randomSetSeedInt");

            const std::int32_t seed = getArgument<std::int32_t>(
                arguments,
                0,
                "randomSetSeedInt",
                "int"
            );

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            state.engine.seed(static_cast<std::uint64_t>(
                static_cast<std::int64_t>(seed)
            ));

            state.gaussian.reset();
            return NullValue{};
        }
    );

    runtime.registerFunction(
        "randomSetUnsignedSeed",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "randomSetUnsignedSeed");

            const std::uint64_t seed = getArgument<std::uint64_t>(
                arguments,
                0,
                "randomSetUnsignedSeed",
                "ulong"
            );

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            state.engine.seed(seed);
            state.gaussian.reset();
            return NullValue{};
        }
    );

    runtime.registerFunction(
        "randomNextGaussian",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 0, "randomNextGaussian");

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            return state.gaussian(state.engine);
        }
    );

    runtime.registerFunction(
        "randomNextGaussianWithParameters",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "randomNextGaussianWithParameters"
            );

            const double mean = getArgument<double>(
                arguments,
                0,
                "randomNextGaussianWithParameters",
                "float"
            );

            const double standardDeviation = getArgument<double>(
                arguments,
                1,
                "randomNextGaussianWithParameters",
                "float"
            );

            if (!std::isfinite(mean) || !std::isfinite(standardDeviation)) {
                throw std::runtime_error(
                    "randomNextGaussianWithParameters arguments must be finite"
                );
            }

            if (standardDeviation < 0.0) {
                throw std::runtime_error(
                    "randomNextGaussianWithParameters standard deviation cannot be negative"
                );
            }

            if (standardDeviation == 0.0) {
                return mean;
            }

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            std::normal_distribution<double> distribution(
                mean,
                standardDeviation
            );

            const double result = distribution(state.engine);

            if (!std::isfinite(result)) {
                throw std::runtime_error(
                    "randomNextGaussianWithParameters generated a non-finite value"
                );
            }

            return result;
        }
    );

    runtime.registerFunction(
        "randomNextChar",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 0, "randomNextChar");

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            return drawChar(0, 0x10FFFF, state.engine, "randomNextChar");
        }
    );

    runtime.registerFunction(
        "randomNextCharRange",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "randomNextCharRange");

            const auto minimum = static_cast<std::uint32_t>(
                getCharArgument(arguments, 0, "randomNextCharRange")
            );

            const auto maximum = static_cast<std::uint32_t>(
                getCharArgument(arguments, 1, "randomNextCharRange")
            );

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            return drawChar(
                minimum,
                maximum,
                state.engine,
                "randomNextCharRange"
            );
        }
    );

    runtime.registerFunction(
        "randomNextString",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "randomNextString");

            const std::size_t length = getStringLength(
                arguments,
                0,
                "randomNextString"
            );

            static const std::vector<char32_t> defaultCharacters = decodeUtf8(
                "abcdefghijklmnopqrstuvwxyz"
                "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                "0123456789"
            );

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            return generateString(
                length,
                defaultCharacters,
                state.engine,
                "randomNextString"
            );
        }
    );

    runtime.registerFunction(
        "randomNextStringFrom",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "randomNextStringFrom");

            const std::size_t length = getStringLength(
                arguments,
                0,
                "randomNextStringFrom"
            );

            const std::string characters = getArgument<std::string>(
                arguments,
                1,
                "randomNextStringFrom",
                "string"
            );

            const auto codePoints = decodeUtf8(characters);

            auto& state = getRandomState();
            std::lock_guard<std::mutex> lock(state.mutex);

            return generateString(
                length,
                codePoints,
                state.engine,
                "randomNextStringFrom"
            );
        }
    );
}
