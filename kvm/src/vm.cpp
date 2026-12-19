#include "vm.hpp"

#include <ffi.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

void writeUtf8(
    std::ostream& output,
    char32_t value
) {
    const std::uint32_t codePoint =
        static_cast<std::uint32_t>(value);

    if (codePoint <= 0x7F) {
        output.put(
            static_cast<char>(codePoint)
        );
    }
    else if (codePoint <= 0x7FF) {
        output.put(
            static_cast<char>(
                0xC0 | (codePoint >> 6)
            )
        );

        output.put(
            static_cast<char>(
                0x80 | (codePoint & 0x3F)
            )
        );
    }
    else if (codePoint <= 0xFFFF) {
        if (
            codePoint >= 0xD800 &&
            codePoint <= 0xDFFF
        ) {
            throw std::runtime_error(
                "Invalid Unicode code point"
            );
        }

        output.put(
            static_cast<char>(
                0xE0 | (codePoint >> 12)
            )
        );

        output.put(
            static_cast<char>(
                0x80 | ((codePoint >> 6) & 0x3F)
            )
        );

        output.put(
            static_cast<char>(
                0x80 | (codePoint & 0x3F)
            )
        );
    }
    else if (codePoint <= 0x10FFFF) {
        output.put(
            static_cast<char>(
                0xF0 | (codePoint >> 18)
            )
        );

        output.put(
            static_cast<char>(
                0x80 | ((codePoint >> 12) & 0x3F)
            )
        );

        output.put(
            static_cast<char>(
                0x80 | ((codePoint >> 6) & 0x3F)
            )
        );

        output.put(
            static_cast<char>(
                0x80 | (codePoint & 0x3F)
            )
        );
    }
    else {
        throw std::runtime_error(
            "Invalid Unicode code point"
        );
    }
}

template <typename T>
std::string registerValueToString(
    const T& value
) {
    if constexpr (
        std::is_same_v<T, std::string>
    ) {
        return value;
    }
    else if constexpr (
        std::is_same_v<T, bool>
    ) {
        return value ? "true" : "false";
    }
    else if constexpr (
        std::is_same_v<T, char32_t>
    ) {
        std::ostringstream output;
        writeUtf8(output, value);
        return output.str();
    }
    else if constexpr (
        std::is_same_v<T, KirSize> ||
        std::is_same_v<T, KirUSize>
    ) {
        return std::to_string(value.value);
    }
    else if constexpr (
        std::is_integral_v<T>
    ) {
        return std::to_string(value);
    }
    else if constexpr (
        std::is_same_v<T, double>
    ) {
        std::ostringstream output;
        output << std::setprecision(
            std::numeric_limits<double>::max_digits10
        ) << value;
        return output.str();
    }
    else if constexpr (
        std::is_same_v<T, NullValue>
    ) {
        return "null";
    }
    else {
        throw std::runtime_error(
            "Value cannot be converted to a string"
        );
    }
}

template <typename T>
struct VmIntegerTraits {
    static constexpr bool supported =
        std::is_integral<T>::value &&
        !std::is_same<T, bool>::value;

    using raw_type = T;
};

template <>
struct VmIntegerTraits<KirSize> {
    static constexpr bool supported = true;

    using raw_type =
        std::int64_t;
};

template <>
struct VmIntegerTraits<KirUSize> {
    static constexpr bool supported = true;

    using raw_type =
        std::uint64_t;
};

template <typename T>
using VmIntegerRaw =
    typename VmIntegerTraits<T>::raw_type;

template <typename T>
VmIntegerRaw<T> integerRaw(
    const T& value
) {
    if constexpr (
        std::is_same_v<T, KirSize>
    ) {
        return value.value;
    }
    else if constexpr (
        std::is_same_v<T, KirUSize>
    ) {
        return value.value;
    }
    else {
        return value;
    }
}

template <typename T>
T integerFromRaw(
    VmIntegerRaw<T> value
) {
    if constexpr (
        std::is_same_v<T, KirSize>
    ) {
        return KirSize{
            value
        };
    }
    else if constexpr (
        std::is_same_v<T, KirUSize>
    ) {
        return KirUSize{
            value
        };
    }
    else {
        return static_cast<T>(
            value
        );
    }
}

template <typename T>
T integerAdd(
    T left,
    T right
) {
    using Raw =
        VmIntegerRaw<T>;

    if constexpr (
        std::is_same_v<T, std::uint8_t>
    ) {
        const std::uint16_t result =
            static_cast<std::uint16_t>(
                left
            ) +
            static_cast<std::uint16_t>(
                right
            );

        if (result > 255) {
            throw std::runtime_error(
                "ADD byte overflow"
            );
        }

        return static_cast<std::uint8_t>(
            result
        );
    }
    else {
        using Unsigned =
            std::make_unsigned_t<Raw>;

        const Unsigned result =
            static_cast<Unsigned>(
                integerRaw(left)
            ) +
            static_cast<Unsigned>(
                integerRaw(right)
            );

        return integerFromRaw<T>(
            static_cast<Raw>(
                result
            )
        );
    }
}

template <typename T>
T integerSubtract(
    T left,
    T right
) {
    using Raw =
        VmIntegerRaw<T>;

    if constexpr (
        std::is_same_v<T, std::uint8_t>
    ) {
        const std::int64_t result =
            static_cast<std::int64_t>(
                left
            ) -
            static_cast<std::int64_t>(
                right
            );

        if (result < 0) {
            throw std::runtime_error(
                "SUB byte overflow"
            );
        }

        return static_cast<std::uint8_t>(
            result
        );
    }
    else {
        using Unsigned =
            std::make_unsigned_t<Raw>;

        const Unsigned result =
            static_cast<Unsigned>(
                integerRaw(left)
            ) -
            static_cast<Unsigned>(
                integerRaw(right)
            );

        return integerFromRaw<T>(
            static_cast<Raw>(
                result
            )
        );
    }
}

template <typename T>
T integerMultiply(
    T left,
    T right
) {
    using Raw =
        VmIntegerRaw<T>;

    if constexpr (
        std::is_same_v<T, std::uint8_t>
    ) {
        const std::uint32_t result =
            static_cast<std::uint32_t>(
                left
            ) *
            static_cast<std::uint32_t>(
                right
            );

        if (result > 255) {
            throw std::runtime_error(
                "MUL byte overflow"
            );
        }

        return static_cast<std::uint8_t>(
            result
        );
    }
    else {
        using Unsigned =
            std::make_unsigned_t<Raw>;

        const Unsigned result =
            static_cast<Unsigned>(
                integerRaw(left)
            ) *
            static_cast<Unsigned>(
                integerRaw(right)
            );

        return integerFromRaw<T>(
            static_cast<Raw>(
                result
            )
        );
    }
}

template <typename T>
T integerDivide(
    T left,
    T right
) {
    using Raw =
        VmIntegerRaw<T>;

    const Raw leftValue =
        integerRaw(left);

    const Raw rightValue =
        integerRaw(right);

    if (rightValue == 0) {
        throw std::runtime_error(
            "Division by zero"
        );
    }

    if constexpr (
        std::is_signed_v<Raw>
    ) {
        if (
            leftValue ==
                std::numeric_limits<
                    Raw
                >::min() &&
            rightValue == -1
        ) {
            return integerFromRaw<T>(
                std::numeric_limits<
                    Raw
                >::min()
            );
        }

        return integerFromRaw<T>(
            static_cast<Raw>(
                leftValue /
                rightValue
            )
        );
    }
    else {
        return integerFromRaw<T>(
            static_cast<Raw>(
                leftValue /
                rightValue
            )
        );
    }
}

template <typename T>
T integerModulo(
    T left,
    T right
) {
    using Raw =
        VmIntegerRaw<T>;

    const Raw leftValue =
        integerRaw(left);

    const Raw rightValue =
        integerRaw(right);

    if (rightValue == 0) {
        throw std::runtime_error(
            "Modulo by zero"
        );
    }

    if constexpr (
        std::is_signed_v<Raw>
    ) {
        if (
            leftValue ==
                std::numeric_limits<
                    Raw
                >::min() &&
            rightValue == -1
        ) {
            return integerFromRaw<T>(
                static_cast<Raw>(0)
            );
        }

        return integerFromRaw<T>(
            static_cast<Raw>(
                leftValue %
                rightValue
            )
        );
    }
    else {
        return integerFromRaw<T>(
            static_cast<Raw>(
                leftValue %
                rightValue
            )
        );
    }
}

template <typename T>
T integerBitAnd(
    T left,
    T right
) {
    using Raw =
        VmIntegerRaw<T>;

    using Unsigned =
        std::make_unsigned_t<Raw>;

    const Unsigned result =
        static_cast<Unsigned>(
            integerRaw(left)
        ) &
        static_cast<Unsigned>(
            integerRaw(right)
        );

    return integerFromRaw<T>(
        static_cast<Raw>(
            result
        )
    );
}

template <typename T>
T integerBitOr(
    T left,
    T right
) {
    using Raw =
        VmIntegerRaw<T>;

    using Unsigned =
        std::make_unsigned_t<Raw>;

    const Unsigned result =
        static_cast<Unsigned>(
            integerRaw(left)
        ) |
        static_cast<Unsigned>(
            integerRaw(right)
        );

    return integerFromRaw<T>(
        static_cast<Raw>(
            result
        )
    );
}

template <typename T>
T integerBitXor(
    T left,
    T right
) {
    using Raw =
        VmIntegerRaw<T>;

    using Unsigned =
        std::make_unsigned_t<Raw>;

    const Unsigned result =
        static_cast<Unsigned>(
            integerRaw(left)
        ) ^
        static_cast<Unsigned>(
            integerRaw(right)
        );

    return integerFromRaw<T>(
        static_cast<Raw>(
            result
        )
    );
}

template <typename T>
T integerBitNot(
    T value
) {
    using Raw =
        VmIntegerRaw<T>;

    using Unsigned =
        std::make_unsigned_t<Raw>;

    const Unsigned result =
        ~static_cast<Unsigned>(
            integerRaw(value)
        );

    return integerFromRaw<T>(
        static_cast<Raw>(
            result
        )
    );
}

template <typename T>
T integerNegate(
    T value
) {
    using Raw =
        VmIntegerRaw<T>;

    static_assert(
        std::is_signed_v<Raw>,
        "integerNegate requires signed integer"
    );

    using Unsigned =
        std::make_unsigned_t<Raw>;

    const Unsigned result =
        static_cast<Unsigned>(0) -
        static_cast<Unsigned>(
            integerRaw(value)
        );

    return integerFromRaw<T>(
        static_cast<Raw>(
            result
        )
    );
}

template <typename T>
std::size_t checkedArrayIndex(
    T value,
    const char* operation
) {
    using Raw =
        VmIntegerRaw<T>;

    const Raw raw =
        integerRaw(value);

    if constexpr (
        std::is_signed_v<Raw>
    ) {
        if (raw < 0) {
            throw std::runtime_error(
                std::string(operation) +
                " index cannot be negative"
            );
        }
    }

    using Unsigned =
        std::make_unsigned_t<Raw>;

    const Unsigned unsignedValue =
        static_cast<Unsigned>(
            raw
        );

    if constexpr (
        sizeof(Unsigned) >
        sizeof(std::size_t)
    ) {
        if (
            unsignedValue >
            static_cast<Unsigned>(
                std::numeric_limits<
                    std::size_t
                >::max()
            )
        ) {
            throw std::runtime_error(
                std::string(operation) +
                " index out of range"
            );
        }
    }

    return static_cast<std::size_t>(
        unsignedValue
    );
}

ValueType decodeValueType(
    std::uint16_t code
) {
    switch (code) {
        case 0:
            return ValueType::Int;

        case 1:
            return ValueType::Float;

        case 2:
            return ValueType::Byte;

        case 3:
            return ValueType::String;

        case 4:
            return ValueType::Bool;

        case 5:
            return ValueType::Char;

        case 6:
            return ValueType::Object;

        case 7:
            return ValueType::Array;

        default:
            throw std::runtime_error(
                "Invalid value type code: " +
                std::to_string(code)
            );
    }
}

static RegisterValue defaultGlobalValue(
    ValueType type
) {
    switch (type) {
        case ValueType::Byte:
            return std::int8_t{0};

        case ValueType::UByte:
            return std::uint8_t{0};

        case ValueType::Short:
            return std::int16_t{0};

        case ValueType::UShort:
            return std::uint16_t{0};

        case ValueType::Int:
            return std::int32_t{0};

        case ValueType::UInt:
            return std::uint32_t{0};

        case ValueType::Long:
            return std::int64_t{0};

        case ValueType::ULong:
            return std::uint64_t{0};

        case ValueType::Size:
            return KirSize{0};

        case ValueType::USize:
            return KirUSize{0};

        case ValueType::Float:
            return 0.0;

        case ValueType::String:
            return std::string{};

        case ValueType::Bool:
            return false;

        case ValueType::Char:
            return char32_t{0};

        case ValueType::Object:
        case ValueType::Array:
            return NullValue{};
    }

    throw std::runtime_error(
        "Unknown global variable type"
    );
}

static bool matchesValueType(
    const RegisterValue& value,
    ValueType type
) {
    switch (type) {
        case ValueType::Byte:
            return std::holds_alternative<
                std::int8_t
            >(value);

        case ValueType::UByte:
            return std::holds_alternative<
                std::uint8_t
            >(value);

        case ValueType::Short:
            return std::holds_alternative<
                std::int16_t
            >(value);

        case ValueType::UShort:
            return std::holds_alternative<
                std::uint16_t
            >(value);

        case ValueType::Int:
            return std::holds_alternative<
                std::int32_t
            >(value);

        case ValueType::UInt:
            return std::holds_alternative<
                std::uint32_t
            >(value);

        case ValueType::Long:
            return std::holds_alternative<
                std::int64_t
            >(value);

        case ValueType::ULong:
            return std::holds_alternative<
                std::uint64_t
            >(value);

        case ValueType::Size:
            return std::holds_alternative<
                KirSize
            >(value);

        case ValueType::USize:
            return std::holds_alternative<
                KirUSize
            >(value);

        case ValueType::Float:
            return std::holds_alternative<
                double
            >(value);

        case ValueType::String:
            return std::holds_alternative<
                std::string
            >(value);

        case ValueType::Bool:
            return std::holds_alternative<
                bool
            >(value);

        case ValueType::Char:
            return std::holds_alternative<
                char32_t
            >(value);

        case ValueType::Object:
            return std::holds_alternative<
                ObjectReference
            >(value);

        case ValueType::Array:
            return std::holds_alternative<
                ArrayReference
            >(value);
    }

    return false;
}

ffi_type* getFFIType(
    ValueType type
) {
    switch (type) {
        case ValueType::Int:
            return &ffi_type_sint32;

        case ValueType::Float:
            return &ffi_type_double;

        case ValueType::Byte:
            return &ffi_type_uint8;

        case ValueType::UByte:
            return &ffi_type_uint8;

        case ValueType::Short:
            return &ffi_type_sint16;

        case ValueType::UShort:
            return &ffi_type_uint16;

        case ValueType::UInt:
            return &ffi_type_uint32;

        case ValueType::Long:
            return &ffi_type_sint64;

        case ValueType::ULong:
            return &ffi_type_uint64;

        case ValueType::Size:
            if constexpr (
                sizeof(std::intptr_t) == 4
            ) {
                return &ffi_type_sint32;
            }
            else {
                return &ffi_type_sint64;
            }

        case ValueType::USize:
            if constexpr (
                sizeof(std::uintptr_t) == 4
            ) {
                return &ffi_type_uint32;
            }
            else {
                return &ffi_type_uint64;
            }

        case ValueType::String:
            return &ffi_type_pointer;

        case ValueType::Bool:
            return &ffi_type_uint8;

        case ValueType::Char:
            return &ffi_type_uint32;

        case ValueType::Object:
        case ValueType::Array:
            throw std::runtime_error(
                "KFFI: object and array types are not supported"
            );
    }

    throw std::runtime_error(
        "KFFI: unknown value type"
    );
}

struct FFIArgumentStorage {
    std::vector<std::int8_t> int8Values;
    std::vector<std::uint8_t> uint8Values;

    std::vector<std::int16_t> int16Values;
    std::vector<std::uint16_t> uint16Values;

    std::vector<std::int32_t> int32Values;
    std::vector<std::uint32_t> uint32Values;

    std::vector<std::int64_t> int64Values;
    std::vector<std::uint64_t> uint64Values;

    std::vector<KirSize> sizeValues;
    std::vector<KirUSize> uSizeValues;

    std::vector<double> floatValues;

    std::vector<char32_t> charValues;

    std::vector<const char*> stringValues;

    void reserve(
        std::size_t count
    ) {
        int8Values.reserve(count);
        uint8Values.reserve(count);

        int16Values.reserve(count);
        uint16Values.reserve(count);

        int32Values.reserve(count);
        uint32Values.reserve(count);

        int64Values.reserve(count);
        uint64Values.reserve(count);

        sizeValues.reserve(count);
        uSizeValues.reserve(count);

        floatValues.reserve(count);

        charValues.reserve(count);

        stringValues.reserve(count);
    }
};

void appendFFIArgument(
    ValueType type,
    RegisterValue& value,
    std::vector<ffi_type*>& argumentTypes,
    std::vector<void*>& arguments,
    FFIArgumentStorage& storage
) {
    argumentTypes.push_back(
        getFFIType(type)
    );

    switch (type) {
        case ValueType::Int: {
            const auto* argument =
                std::get_if<std::int32_t>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Int argument type mismatch"
                );
            }

            storage.int32Values.push_back(
                *argument
            );

            arguments.push_back(
                &storage.int32Values.back()
            );

            return;
        }

        case ValueType::Float: {
            const auto* argument =
                std::get_if<double>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Float argument type mismatch"
                );
            }

            storage.floatValues.push_back(
                *argument
            );

            arguments.push_back(
                &storage.floatValues.back()
            );

            return;
        }

        case ValueType::Byte: {
            const auto* argument =
                std::get_if<std::uint8_t>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Byte argument type mismatch"
                );
            }

            storage.uint8Values.push_back(
                *argument
            );

            arguments.push_back(
                &storage.uint8Values.back()
            );

            return;
        }

        case ValueType::UByte: {
            const auto* argument =
                std::get_if<std::uint8_t>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern UByte argument type mismatch"
                );
            }

            storage.uint8Values.push_back(
                *argument
            );

            arguments.push_back(
                &storage.uint8Values.back()
            );

            return;
        }

        case ValueType::Short: {
            const auto* argument =
                std::get_if<std::int16_t>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Short argument type mismatch"
                );
            }

            storage.int16Values.push_back(
                *argument
            );

            arguments.push_back(
                &storage.int16Values.back()
            );

            return;
        }

        case ValueType::UShort: {
            const auto* argument =
                std::get_if<std::uint16_t>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern UShort argument type mismatch"
                );
            }

            storage.uint16Values.push_back(
                *argument
            );

            arguments.push_back(
                &storage.uint16Values.back()
            );

            return;
        }

        case ValueType::UInt: {
            const auto* argument =
                std::get_if<std::uint32_t>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern UInt argument type mismatch"
                );
            }

            storage.uint32Values.push_back(
                *argument
            );

            arguments.push_back(
                &storage.uint32Values.back()
            );

            return;
        }

        case ValueType::Long: {
            const auto* argument =
                std::get_if<std::int64_t>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Long argument type mismatch"
                );
            }

            storage.int64Values.push_back(
                *argument
            );

            arguments.push_back(
                &storage.int64Values.back()
            );

            return;
        }

        case ValueType::ULong: {
            const auto* argument =
                std::get_if<std::uint64_t>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern ULong argument type mismatch"
                );
            }

            storage.uint64Values.push_back(
                *argument
            );

            arguments.push_back(
                &storage.uint64Values.back()
            );

            return;
        }

        case ValueType::Size: {
            const auto* argument =
                std::get_if<KirSize>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Size argument type mismatch"
                );
            }

            storage.sizeValues.push_back(
                *argument
            );

            arguments.push_back(
                &storage.sizeValues.back().value
            );

            return;
        }

        case ValueType::USize: {
            const auto* argument =
                std::get_if<KirUSize>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern USize argument type mismatch"
                );
            }

            storage.uSizeValues.push_back(
                *argument
            );

            arguments.push_back(
                &storage.uSizeValues.back().value
            );

            return;
        }

        case ValueType::String: {
            const auto* argument =
                std::get_if<std::string>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern String argument type mismatch"
                );
            }

            storage.stringValues.push_back(
                argument->c_str()
            );

            arguments.push_back(
                &storage.stringValues.back()
            );

            return;
        }

        case ValueType::Bool: {
            const auto* argument =
                std::get_if<bool>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Bool argument type mismatch"
                );
            }

            storage.uint8Values.push_back(
                *argument
                    ? static_cast<std::uint8_t>(1)
                    : static_cast<std::uint8_t>(0)
            );

            arguments.push_back(
                &storage.uint8Values.back()
            );

            return;
        }

        case ValueType::Char: {
            const auto* argument =
                std::get_if<char32_t>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Char argument type mismatch"
                );
            }

            const std::uint32_t codePoint =
                static_cast<std::uint32_t>(
                    *argument
                );

            if (
                codePoint >
                0x10FFFF
            ) {
                throw std::runtime_error(
                    "KFFI: invalid Char value"
                );
            }

            storage.charValues.push_back(
                static_cast<char32_t>(
                    codePoint
                )
            );

            arguments.push_back(
                &storage.charValues.back()
            );

            return;
        }

        case ValueType::Object:
        case ValueType::Array:
            throw std::runtime_error(
                "KFFI: object and array arguments are not supported"
            );
    }

    throw std::runtime_error(
        "KFFI: unknown argument type"
    );
}

void appendFFIVariadicArgument(
    RegisterValue& value,
    std::vector<ffi_type*>& argumentTypes,
    std::vector<void*>& arguments,
    FFIArgumentStorage& storage
) {
    std::visit(
        [&argumentTypes, &arguments, &storage](const auto& value) {
            using T =
                std::decay_t<
                    decltype(value)
                >;

            if constexpr (
                std::is_same_v<T, std::int8_t> ||
                std::is_same_v<T, std::uint8_t> ||
                std::is_same_v<T, std::int16_t> ||
                std::is_same_v<T, std::uint16_t> ||
                std::is_same_v<T, bool>
            ) {
                storage.int32Values.push_back(
                    static_cast<std::int32_t>(
                        value
                    )
                );

                argumentTypes.push_back(
                    &ffi_type_sint32
                );

                arguments.push_back(
                    &storage.int32Values.back()
                );
            }
            else if constexpr (
                std::is_same_v<T, std::int32_t>
            ) {
                storage.int32Values.push_back(
                    value
                );

                argumentTypes.push_back(
                    &ffi_type_sint32
                );

                arguments.push_back(
                    &storage.int32Values.back()
                );
            }
            else if constexpr (
                std::is_same_v<T, std::uint32_t>
            ) {
                storage.uint32Values.push_back(
                    value
                );

                argumentTypes.push_back(
                    &ffi_type_uint32
                );

                arguments.push_back(
                    &storage.uint32Values.back()
                );
            }
            else if constexpr (
                std::is_same_v<T, std::int64_t>
            ) {
                storage.int64Values.push_back(
                    value
                );

                argumentTypes.push_back(
                    &ffi_type_sint64
                );

                arguments.push_back(
                    &storage.int64Values.back()
                );
            }
            else if constexpr (
                std::is_same_v<T, std::uint64_t>
            ) {
                storage.uint64Values.push_back(
                    value
                );

                argumentTypes.push_back(
                    &ffi_type_uint64
                );

                arguments.push_back(
                    &storage.uint64Values.back()
                );
            }
            else if constexpr (
                std::is_same_v<T, KirSize>
            ) {
                storage.sizeValues.push_back(
                    value
                );

                if constexpr (
                    sizeof(std::intptr_t) == 4
                ) {
                    argumentTypes.push_back(
                        &ffi_type_sint32
                    );
                }
                else {
                    argumentTypes.push_back(
                        &ffi_type_sint64
                    );
                }

                arguments.push_back(
                    &storage.sizeValues.back().value
                );
            }
            else if constexpr (
                std::is_same_v<T, KirUSize>
            ) {
                storage.uSizeValues.push_back(
                    value
                );

                if constexpr (
                    sizeof(std::uintptr_t) == 4
                ) {
                    argumentTypes.push_back(
                        &ffi_type_uint32
                    );
                }
                else {
                    argumentTypes.push_back(
                        &ffi_type_uint64
                    );
                }

                arguments.push_back(
                    &storage.uSizeValues.back().value
                );
            }
            else if constexpr (
                std::is_same_v<T, double>
            ) {
                storage.floatValues.push_back(
                    value
                );

                argumentTypes.push_back(
                    &ffi_type_double
                );

                arguments.push_back(
                    &storage.floatValues.back()
                );
            }
            else if constexpr (
                std::is_same_v<T, char32_t>
            ) {
                const std::uint32_t codePoint =
                    static_cast<std::uint32_t>(
                        value
                    );

                if (
                    codePoint >
                    0x10FFFF
                ) {
                    throw std::runtime_error(
                        "KFFI: invalid variadic Char value"
                    );
                }

                storage.charValues.push_back(
                    static_cast<char32_t>(
                        codePoint
                    )
                );

                argumentTypes.push_back(
                    &ffi_type_uint32
                );

                arguments.push_back(
                    &storage.charValues.back()
                );
            }
            else if constexpr (
                std::is_same_v<T, std::string>
            ) {
                storage.stringValues.push_back(
                    value.c_str()
                );

                argumentTypes.push_back(
                    &ffi_type_pointer
                );

                arguments.push_back(
                    &storage.stringValues.back()
                );
            }
            else if constexpr (
                std::is_same_v<T, NullValue>
            ) {
                throw std::runtime_error(
                    "KFFI: null is not supported as a variadic argument"
                );
            }
            else if constexpr (
                std::is_same_v<T, ObjectReference>
            ) {
                throw std::runtime_error(
                    "KFFI: object is not supported as a variadic argument"
                );
            }
            else if constexpr (
                std::is_same_v<T, ArrayReference>
            ) {
                throw std::runtime_error(
                    "KFFI: array is not supported as a variadic argument"
                );
            }
            else {
                throw std::runtime_error(
                    "KFFI: unsupported variadic argument type"
                );
            }
        },
        value
    );
}

struct FFIReturnStorage {
    std::int8_t int8Result = 0;
    std::uint8_t uint8Result = 0;

    std::int16_t int16Result = 0;
    std::uint16_t uint16Result = 0;

    std::int32_t int32Result = 0;
    std::uint32_t uint32Result = 0;

    std::int64_t int64Result = 0;
    std::uint64_t uint64Result = 0;

    std::intptr_t sizeResult = 0;
    std::uintptr_t uSizeResult = 0;

    double floatResult = 0.0;

    std::uint32_t charResult = 0;

    const char* stringResult = nullptr;
};

void prepareFFIReturn(
    ValueType type,
    ffi_type*& returnType,
    FFIReturnStorage& storage,
    void*& result
) {
    returnType =
        getFFIType(type);

    switch (type) {
        case ValueType::Int:
            result =
                &storage.int32Result;
            return;

        case ValueType::Float:
            result =
                &storage.floatResult;
            return;

        case ValueType::Byte:
            result =
                &storage.uint8Result;
            return;

        case ValueType::UByte:
            result =
                &storage.uint8Result;
            return;

        case ValueType::Short:
            result =
                &storage.int16Result;
            return;

        case ValueType::UShort:
            result =
                &storage.uint16Result;
            return;

        case ValueType::UInt:
            result =
                &storage.uint32Result;
            return;

        case ValueType::Long:
            result =
                &storage.int64Result;
            return;

        case ValueType::ULong:
            result =
                &storage.uint64Result;
            return;

        case ValueType::Size:
            result =
                &storage.sizeResult;
            return;

        case ValueType::USize:
            result =
                &storage.uSizeResult;
            return;

        case ValueType::Bool:
            result =
                &storage.uint8Result;
            return;

        case ValueType::Char:
            result =
                &storage.charResult;
            return;

        case ValueType::String:
            result =
                &storage.stringResult;
            return;

        case ValueType::Object:
        case ValueType::Array:
            throw std::runtime_error(
                "KFFI: object and array return types are not supported"
            );
    }

    throw std::runtime_error(
        "KFFI: unknown return type"
    );
}

template <typename FrameType>
void storeFFIReturn(
    ValueType type,
    FrameType& frame,
    RegisterIndex destination,
    const FFIReturnStorage& storage
) {
    switch (type) {
        case ValueType::Int:
            frame.registers[
                destination
            ] =
                storage.int32Result;
            return;

        case ValueType::Float:
            frame.registers[
                destination
            ] =
                storage.floatResult;
            return;

        case ValueType::Byte:
            frame.registers[
                destination
            ] =
                storage.uint8Result;
            return;

        case ValueType::UByte:
            frame.registers[
                destination
            ] =
                storage.uint8Result;
            return;

        case ValueType::Short:
            frame.registers[
                destination
            ] =
                storage.int16Result;
            return;

        case ValueType::UShort:
            frame.registers[
                destination
            ] =
                storage.uint16Result;
            return;

        case ValueType::UInt:
            frame.registers[
                destination
            ] =
                storage.uint32Result;
            return;

        case ValueType::Long:
            frame.registers[
                destination
            ] =
                storage.int64Result;
            return;

        case ValueType::ULong:
            frame.registers[
                destination
            ] =
                storage.uint64Result;
            return;

        case ValueType::Size:
            frame.registers[
                destination
            ] =
                KirSize{
                    storage.sizeResult
                };
            return;

        case ValueType::USize:
            frame.registers[
                destination
            ] =
                KirUSize{
                    storage.uSizeResult
                };
            return;

        case ValueType::Bool:
            frame.registers[
                destination
            ] =
                storage.uint8Result != 0;
            return;

        case ValueType::Char:
            frame.registers[
                destination
            ] =
                static_cast<char32_t>(
                    storage.charResult
                );
            return;

        case ValueType::String:
            if (
                storage.stringResult ==
                nullptr
            ) {
                throw std::runtime_error(
                    "KFFI: extern String function returned null"
                );
            }

            frame.registers[
                destination
            ] =
                std::string(
                    storage.stringResult
                );

            return;

        case ValueType::Object:
        case ValueType::Array:
            throw std::runtime_error(
                "KFFI: object and array return types are not supported"
            );
    }

    throw std::runtime_error(
        "KFFI: unknown return type"
    );
}

}


VM::VM(
    unsigned int wordSizeBits,
    std::size_t gcThreshold,
    bool gcStress,
    std::shared_ptr<HeapState> sharedHeap
)
    : heap(
          sharedHeap
              ? std::move(sharedHeap)
              : std::make_shared<HeapState>()
      ),
      wordSizeBits(wordSizeBits),
      gcThreshold(gcThreshold),
      gcStress(gcStress),
      gc(*this) {
    gc.setThreshold(gcThreshold);
    gc.setStressMode(gcStress);

    std::lock_guard<std::recursive_mutex> lock(
        heap->mutex
    );

    if (
        heap->vmCount ==
        std::numeric_limits<std::size_t>::max()
    ) {
        throw std::runtime_error(
            "VM heap participant limit exceeded"
        );
    }

    ++heap->vmCount;
}


void VM::checkRegister(
    const Frame& frame,
    RegisterIndex index,
    const char* operation
) const {
    if (
        index >=
        frame.registers.size()
    ) {
        throw std::runtime_error(
            std::string(operation) +
            " register out of range"
        );
    }
}

const FunctionInfo& VM::getFunction(
    std::uint16_t functionIndex
) const {
    if (
        functionIndex >=
        functions.size()
    ) {
        throw std::runtime_error(
            "Function index out of range"
        );
    }

    const FunctionInfo& function =
        functions[functionIndex];

    if (
        !function.isExtern &&
        function.registerCount <
        function.parameterCount
    ) {
        throw std::runtime_error(
                "Function '" +
                function.name +
                "': registerCount=" +
                std::to_string(function.registerCount) +
                ", parameterCount=" +
                std::to_string(function.parameterCount)
            );
    }

    return function;
}

const FunctionInfo& VM::resolveVirtualMethod(
    const FunctionInfo& declaredFunction,
    const ObjectReference& receiver
) const {
    if (
        declaredFunction.isCustomPrimitiveMethod ||
        declaredFunction.ownerClass.empty() ||
        declaredFunction.isConstructor
    ) {
        return declaredFunction;
    }

    if (!declaredFunction.hasOwnerClassId) {
        throw std::runtime_error(
            "Method '" +
            declaredFunction.name +
            "' has no linked owner class"
        );
    }

    std::uint16_t classId = 0;

    {
        std::lock_guard<std::recursive_mutex> lock(
            heap->mutex
        );

        const ObjectInstance& object =
            getObject(receiver);

        classId = object.classId;
    }

    bool declaredOwnerFound = false;

    while (true) {
        const ClassInfo& classInfo =
            getClass(classId);

        if (
            classInfo.id ==
            declaredFunction.ownerClassId
        ) {
            declaredOwnerFound = true;
        }

        const FunctionInfo* resolvedFunction =
            nullptr;

        for (
            const FunctionInfo& candidate :
            functions
        ) {
            if (
                !candidate.hasOwnerClassId ||
                candidate.ownerClassId != classInfo.id
            ) {
                continue;
            }

            if (
                candidate.name !=
                declaredFunction.name
            ) {
                continue;
            }

            if (candidate.isConstructor) {
                continue;
            }

            if (
                candidate.parameterCount !=
                declaredFunction.parameterCount
            ) {
                continue;
            }

            if (
                candidate.parameterTypes.size() !=
                    declaredFunction.parameterTypes.size() ||
                candidate.parameterTypes.empty() ||
                !std::equal(
                    candidate.parameterTypes.begin() + 1,
                    candidate.parameterTypes.end(),
                    declaredFunction.parameterTypes.begin() + 1
                )
            ) {
                continue;
            }

            if (
                candidate.isVariadic !=
                declaredFunction.isVariadic
            ) {
                continue;
            }

            if (
                candidate.hasReturnType !=
                declaredFunction.hasReturnType
            ) {
                continue;
            }

            if (
                candidate.hasReturnType &&
                candidate.returnType !=
                declaredFunction.returnType
            ) {
                continue;
            }

            if (resolvedFunction != nullptr) {
                throw std::runtime_error(
                    "Ambiguous virtual method '" +
                    declaredFunction.name +
                    "' in class '" +
                    classInfo.name +
                    "'"
                );
            }

            resolvedFunction = &candidate;
        }

        if (resolvedFunction != nullptr) {
            return *resolvedFunction;
        }

        if (!classInfo.hasBaseClass) {
            break;
        }

        classId =
            classInfo.baseClassId;
    }

    if (!declaredOwnerFound) {
        throw std::runtime_error(
            "Method '" +
            declaredFunction.name +
            "' does not belong to the object's class hierarchy"
        );
    }

    return declaredFunction;
}

const ClassInfo& VM::getClass(
    std::uint16_t classId
) const {
    if (
        classId >=
        classes.size()
    ) {
        throw std::runtime_error(
            "Class index out of range"
        );
    }

    const ClassInfo& classInfo =
        classes[classId];

    if (
        classInfo.id != classId
    ) {
        throw std::runtime_error(
            "Invalid class id"
        );
    }

    return classInfo;
}

ObjectInstance& VM::getObject(
    const ObjectReference& reference
) {
    if (
        reference.index >= heap->objects.size() ||
        reference.index >= heap->objectAlive.size() ||
        !heap->objectAlive[reference.index]
    ) {
        throw std::runtime_error(
            "Invalid or released object reference"
        );
    }

    return heap->objects[
        reference.index
    ];
}

const ObjectInstance& VM::getObject(
    const ObjectReference& reference
) const {
    if (
        reference.index >= heap->objects.size() ||
        reference.index >= heap->objectAlive.size() ||
        !heap->objectAlive[reference.index]
    ) {
        throw std::runtime_error(
            "Invalid or released object reference"
        );
    }

    return heap->objects[
        reference.index
    ];
}

ArrayInstance& VM::getArray(
    const ArrayReference& reference
) {
    if (
        reference.index >= heap->arrays.size() ||
        reference.index >= heap->arrayAlive.size() ||
        !heap->arrayAlive[reference.index]
    ) {
        throw std::runtime_error(
            "Invalid or released array reference"
        );
    }

    return heap->arrays[
        reference.index
    ];
}

const ArrayInstance& VM::getArray(
    const ArrayReference& reference
) const {
    if (
        reference.index >= heap->arrays.size() ||
        reference.index >= heap->arrayAlive.size() ||
        !heap->arrayAlive[reference.index]
    ) {
        throw std::runtime_error(
            "Invalid or released array reference"
        );
    }

    return heap->arrays[
        reference.index
    ];
}

const std::vector<RegisterValue>& VM::getArrayElements(
    const ArrayReference& reference
) const {
    return getArray(reference).elements;
}

std::string VM::getObjectClassName(
    const ObjectReference& reference
) const {
    std::lock_guard<std::recursive_mutex> lock(
        heap->mutex
    );

    const ObjectInstance& object =
        getObject(reference);

    return getClass(object.classId).name;
}

std::size_t VM::getArrayIndex(
    const RegisterValue& value,
    const char* operation
) const {
    return std::visit(
        [operation](const auto& value) -> std::size_t {
            using T =
                std::decay_t<
                    decltype(value)
                >;

            if constexpr (
                VmIntegerTraits<T>::supported
            ) {
                return checkedArrayIndex(
                    value,
                    operation
                );
            }
            else {
                throw std::runtime_error(
                    std::string(operation) +
                    " index must be an integer"
                );
            }
        },
        value
    );
}

void VM::invokeExtern(
    Frame& frame,
    const Instruction& instruction,
    const FunctionInfo& function
) {
    if (!function.isExtern) {
        throw std::runtime_error(
            "KFFI: function is not extern"
        );
    }

    if (function.externLibraryPath.empty()) {
        invokeRuntime(
            frame,
            instruction,
            function
        );
        return;
    }

    if (
        function.parameterTypes.size() !=
        function.parameterCount
    ) {
        throw std::runtime_error(
            "KFFI: function parameter metadata mismatch"
        );
    }

    checkRegister(
        frame,
        instruction.dst,
        "CALL destination"
    );

    if (
        instruction.src2 > 0 &&
        static_cast<std::size_t>(
            instruction.src1
        ) +
        instruction.src2 >
        frame.registers.size()
    ) {
        throw std::runtime_error(
            "Function argument register out of range"
        );
    }

    if (function.isVariadic) {
        if (
            instruction.src2 <
            function.parameterCount
        ) {
            throw std::runtime_error(
                "KFFI: extern variadic argument count mismatch"
            );
        }
    }
    else if (
        instruction.src2 !=
        function.parameterCount
    ) {
        throw std::runtime_error(
            "KFFI: extern argument count mismatch"
        );
    }

    std::vector<ffi_type*> argumentTypes;

    std::vector<ffi_type*> fixedArgumentTypes;

    std::vector<ffi_type*> variadicArgumentTypes;

    std::vector<void*> arguments;

    FFIArgumentStorage storage;

    argumentTypes.reserve(
        function.parameterCount
    );

    fixedArgumentTypes.reserve(
        function.parameterCount
    );

    variadicArgumentTypes.reserve(
        instruction.src2 >=
        function.parameterCount
            ? instruction.src2 -
              function.parameterCount
            : 0
    );

    arguments.reserve(
        instruction.src2
    );

    storage.reserve(
        instruction.src2
    );

    for (
        std::size_t i = 0;
        i < instruction.src2;
        ++i
    ) {
        if (
            i <
            function.parameterCount
        ) {
            appendFFIArgument(
                function.parameterTypes[i],
                frame.registers[
                    instruction.src1 + i
                ],
                argumentTypes,
                arguments,
                storage
            );
        }
        else {
            appendFFIVariadicArgument(
                frame.registers[
                    instruction.src1 + i
                ],
                variadicArgumentTypes,
                arguments,
                storage
            );
        }
    }

    fixedArgumentTypes.assign(
        argumentTypes.begin(),
        argumentTypes.end()
    );

    ffi_type* returnType =
        &ffi_type_void;

    FFIReturnStorage returnStorage;

    void* result =
        nullptr;

    if (function.hasReturnType) {
        prepareFFIReturn(
            function.returnType,
            returnType,
            returnStorage,
            result
        );
    }

    if (function.isVariadic) {
        kffi.invokeVariadic(
            function,
            returnType,
            fixedArgumentTypes,
            variadicArgumentTypes,
            arguments.empty()
                ? nullptr
                : arguments.data(),
            function.parameterCount,
            result
        );
    }
    else {
        kffi.invoke(
            function,
            returnType,
            argumentTypes,
            arguments.empty()
                ? nullptr
                : arguments.data(),
            result
        );
    }

    if (!function.hasReturnType) {
        return;
    }

    storeFFIReturn(
        function.returnType,
        frame,
        instruction.dst,
        returnStorage
    );
}

void VM::invokeRuntime(
    Frame& frame,
    const Instruction& instruction,
    const FunctionInfo& function
) {
    if (!function.isExtern) {
        throw std::runtime_error(
            "Runtime: function is not extern"
        );
    }

    checkRegister(
        frame,
        instruction.dst,
        "CALL destination"
    );

    if (
        instruction.src2 > 0 &&
        static_cast<std::size_t>(
            instruction.src1
        ) +
        instruction.src2 >
        frame.registers.size()
    ) {
        throw std::runtime_error(
            "Runtime argument register out of range"
        );
    }

    if (function.isVariadic) {
        if (
            instruction.src2 <
            function.parameterCount
        ) {
            throw std::runtime_error(
                "Runtime variadic argument count mismatch"
            );
        }
    }
    else if (
        instruction.src2 !=
        function.parameterCount
    ) {
        throw std::runtime_error(
            "Runtime argument count mismatch"
        );
    }

    std::vector<RegisterValue> arguments;

    arguments.reserve(
        instruction.src2
    );

    for (
        std::size_t i = 0;
        i < instruction.src2;
        ++i
    ) {
        checkRegister(
            frame,
            static_cast<RegisterIndex>(
                instruction.src1 + i
            ),
            "Runtime argument"
        );

        arguments.push_back(
            frame.registers[
                instruction.src1 + i
            ]
        );
    }

    RegisterValue result =
        runtime.invoke(
            *this,
            function.name,
            arguments
        );

    if (function.hasReturnType) {
        frame.registers[
            instruction.dst
        ] =
            std::move(result);
    }
}

bool VM::executeExceptionInstruction(
    const Bytecode& bytecode,
    const Instruction& instruction
) {
    if (callStack.empty()) {
        throw std::runtime_error(
            "Exception instruction executed without an active frame"
        );
    }

    Frame& frame = callStack.back();

    switch (instruction.opcode) {
        case OpCode::PUSH_HANDLER: {
            checkRegister(
                frame,
                instruction.dst,
                "PUSH_HANDLER exception"
            );

            if (
                instruction.operand >=
                bytecode.instructions.size()
            ) {
                throw std::runtime_error(
                    "PUSH_HANDLER target out of range"
                );
            }

            frame.exceptionHandlers.push_back({
                instruction.operand,
                instruction.dst
            });

            ++frame.instructionPointer;

            return true;
        }

        case OpCode::POP_HANDLER: {
            if (frame.exceptionHandlers.empty()) {
                throw std::runtime_error(
                    "POP_HANDLER without an active handler"
                );
            }

            frame.exceptionHandlers.pop_back();

            ++frame.instructionPointer;

            return true;
        }

        case OpCode::THROW: {
            std::lock_guard<std::recursive_mutex> heapLock(
                heap->mutex
            );

            checkRegister(
                frame,
                instruction.src1,
                "THROW exception"
            );

            const RegisterValue exceptionValue =
                frame.registers[instruction.src1];

            const ObjectReference* exceptionReference =
                std::get_if<ObjectReference>(
                    &exceptionValue
                );

            if (exceptionReference == nullptr) {
                throw std::runtime_error(
                    "THROW requires a non-null exception object"
                );
            }

            const ObjectInstance& exceptionObject =
                getObject(*exceptionReference);

            const std::string exceptionClassName =
                getClass(
                    exceptionObject.classId
                ).name;

            std::uint16_t classId =
                exceptionObject.classId;

            bool isException = false;
            bool inheritanceResolved = false;

            for (
                std::size_t depth = 0;
                depth < classes.size();
                ++depth
            ) {
                const ClassInfo& classInfo =
                    getClass(classId);

                if (classInfo.name == "Exception") {
                    isException = true;
                    inheritanceResolved = true;
                    break;
                }

                if (!classInfo.hasBaseClass) {
                    inheritanceResolved = true;
                    break;
                }

                classId =
                    classInfo.baseClassId;
            }

            if (!inheritanceResolved) {
                throw std::runtime_error(
                    "Cyclic class inheritance metadata while validating exception"
                );
            }

            if (!isException) {
                throw std::runtime_error(
                    "THROW requires an instance of Exception or its subclass"
                );
            }

            while (!callStack.empty()) {
                Frame& handlerFrame =
                    callStack.back();

                if (
                    !handlerFrame.exceptionHandlers.empty()
                ) {
                    const ExceptionHandler handler =
                        handlerFrame.exceptionHandlers.back();

                    handlerFrame.exceptionHandlers.pop_back();

                    if (
                        handler.targetInstruction >=
                        bytecode.instructions.size()
                    ) {
                        throw std::runtime_error(
                            "Exception handler target out of range"
                        );
                    }

                    checkRegister(
                        handlerFrame,
                        handler.exceptionRegister,
                        "Exception handler destination"
                    );

                    handlerFrame.registers[
                        handler.exceptionRegister
                    ] = exceptionValue;

                    handlerFrame.instructionPointer =
                        handler.targetInstruction;

                    return true;
                }

                callStack.pop_back();
            }

            throw std::runtime_error(
                "Uncaught exception of type '" +
                exceptionClassName +
                "'"
            );
        }

        default:
            return false;
    }
}

VM::~VM() {
    std::vector<std::shared_ptr<ThreadState>> activeThreads;

    {
        std::lock_guard<std::mutex> lock(
            threadsMutex
        );

        for (const auto& entry : threads) {
            activeThreads.push_back(
                entry.second
            );
        }

        threads.clear();
    }

    for (
        const std::shared_ptr<ThreadState>& state :
        activeThreads
    ) {
        if (!state) {
            continue;
        }

        std::lock_guard<std::mutex> lock(
            state->mutex
        );

        if (state->worker.joinable()) {
            try {
                state->worker.join();
            }
            catch (...) {
                try {
                    state->worker.detach();
                }
                catch (...) {
                }
            }
        }
    }

    if (heap) {
        std::lock_guard<std::recursive_mutex> lock(
            heap->mutex
        );

        if (heap->vmCount > 0) {
            --heap->vmCount;
        }
    }
}

std::uint32_t VM::startThread(
    std::uint16_t functionIndex,
    const std::vector<RegisterValue>& arguments
) {
    if (activeBytecode == nullptr) {
        throw std::runtime_error(
            "Cannot start a thread outside VM execution"
        );
    }

    const std::shared_ptr<const Bytecode> bytecodeOwner =
        activeBytecodeOwner;

    if (
        !bytecodeOwner ||
        bytecodeOwner.get() != activeBytecode
    ) {
        throw std::runtime_error(
            "Active bytecode ownership is unavailable"
        );
    }

    if (
        functionIndex >=
        activeBytecode->functions.size()
    ) {
        throw std::runtime_error(
            "Thread function index out of range"
        );
    }

    const FunctionInfo& function =
        activeBytecode->functions[functionIndex];

    if (function.isExtern) {
        throw std::runtime_error(
            "Cannot start an extern function as a thread"
        );
    }

    if (
        arguments.size() !=
        function.parameterCount
    ) {
        throw std::runtime_error(
            "Thread function argument count mismatch"
        );
    }

    if (function.registerCount == 0) {
        throw std::runtime_error(
            "Thread function has zero registers"
        );
    }

    if (
        function.parameterCount >
        function.registerCount
    ) {
        throw std::runtime_error(
            "Thread function parameter count exceeds register count"
        );
    }

    if (
        function.address >=
        activeBytecode->instructions.size()
    ) {
        throw std::runtime_error(
            "Thread function address out of range"
        );
    }

    {
        std::lock_guard<std::recursive_mutex> lock(
            heap->mutex
        );

        for (const RegisterValue& argument : arguments) {
            if (
                const auto* reference =
                    std::get_if<ObjectReference>(&argument)
            ) {
                if (
                    reference->index >= heap->objects.size() ||
                    reference->index >= heap->objectAlive.size() ||
                    !heap->objectAlive[reference->index]
                ) {
                    throw std::runtime_error(
                        "Thread argument contains an invalid object reference"
                    );
                }
            }
            else if (
                const auto* arrayReference =
                    std::get_if<ArrayReference>(&argument)
            ) {
                if (
                    arrayReference->index >= heap->arrays.size() ||
                    arrayReference->index >= heap->arrayAlive.size() ||
                    !heap->arrayAlive[arrayReference->index]
                ) {
                    throw std::runtime_error(
                        "Thread argument contains an invalid array reference"
                    );
                }
            }
        }
    }

    auto state =
        std::make_shared<ThreadState>();

    std::uint32_t threadId = 0;

    {
        std::lock_guard<std::mutex> lock(
            threadsMutex
        );

        if (
            threads.size() >=
            static_cast<std::size_t>(
                std::numeric_limits<std::uint32_t>::max()
            )
        ) {
            throw std::runtime_error(
                "VM thread handle limit exceeded"
            );
        }

        do {
            threadId = nextThreadId++;

            if (nextThreadId == 0) {
                nextThreadId = 1;
            }
        } while (
            threadId == 0 ||
            threads.find(threadId) != threads.end()
        );

        threads.emplace(
            threadId,
            state
        );
    }

    try {
        const unsigned int workerWordSizeBits =
            wordSizeBits;

        const std::size_t workerGcThreshold =
            gcThreshold;

        const bool workerGcStress =
            gcStress;

        const std::shared_ptr<HeapState> sharedHeap =
            heap;

        // The worker constructor registers itself in the shared heap.
        // Keep the lock until the worker thread has been created so
        // another VM cannot collect between creation and registration.
        std::lock_guard<std::recursive_mutex> heapLock(
            heap->mutex
        );

        state->worker = std::thread(
            [
                state,
                bytecodeOwner,
                functionIndex,
                arguments,
                workerWordSizeBits,
                workerGcThreshold,
                workerGcStress,
                sharedHeap
            ]() {
                try {
                    VM worker(
                        workerWordSizeBits,
                        workerGcThreshold,
                        workerGcStress,
                        sharedHeap
                    );

                    state->result = worker.runFunctionOwned(
                        bytecodeOwner,
                        functionIndex,
                        arguments
                    );
                }
                catch (...) {
                    state->error =
                        std::current_exception();
                }

                state->finished.store(
                    true,
                    std::memory_order_release
                );
            }
        );
    }
    catch (...) {
        std::lock_guard<std::mutex> lock(
            threadsMutex
        );

        threads.erase(threadId);

        throw;
    }

    return threadId;
}

void VM::joinThread(
    std::uint32_t threadId
) {
    std::shared_ptr<ThreadState> state;

    {
        std::lock_guard<std::mutex> lock(threadsMutex);

        const auto iterator = threads.find(threadId);

        if (iterator == threads.end()) {
            throw std::runtime_error(
                "Unknown VM thread handle"
            );
        }

        state = iterator->second;
    }

    std::lock_guard<std::mutex> lock(state->mutex);

    if (state->detached) {
        throw std::runtime_error(
            "Cannot join a detached VM thread"
        );
    }

    if (!state->joined) {
        if (state->worker.joinable()) {
            state->worker.join();
        }

        state->joined = true;
    }

    if (state->error) {
        std::rethrow_exception(state->error);
    }
}

void VM::joinThreads() {
    std::vector<std::pair<
        std::uint32_t,
        std::shared_ptr<ThreadState>
    >> activeThreads;

    {
        std::lock_guard<std::mutex> lock(threadsMutex);
        activeThreads.reserve(threads.size());

        for (const auto& entry : threads) {
            activeThreads.push_back(entry);
        }
    }

    std::exception_ptr firstError;

    for (const auto& [threadId, state] : activeThreads) {
        bool detached = false;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            detached = state->detached;
        }

        if (detached) {
            continue;
        }

        try {
            joinThread(threadId);
        }
        catch (...) {
            if (firstError == nullptr) {
                firstError = std::current_exception();
            }
        }
    }

    if (firstError != nullptr) {
        std::rethrow_exception(firstError);
    }
}

RegisterValue VM::awaitThread(
    std::uint32_t threadId
) {
    joinThread(threadId);

    std::shared_ptr<ThreadState> state;
    {
        std::lock_guard<std::mutex> lock(threadsMutex);
        const auto iterator = threads.find(threadId);
        if (iterator == threads.end()) {
            throw std::runtime_error(
                "Unknown VM thread handle"
            );
        }

        state = iterator->second;
    }

    return state->result;
}

void VM::detachThread(
    std::uint32_t threadId
) {
    std::shared_ptr<ThreadState> state;

    {
        std::lock_guard<std::mutex> lock(threadsMutex);

        const auto iterator = threads.find(threadId);

        if (iterator == threads.end()) {
            throw std::runtime_error(
                "Unknown VM thread handle"
            );
        }

        state = iterator->second;

        std::lock_guard<std::mutex> stateLock(state->mutex);

        if (state->joined) {
            throw std::runtime_error(
                "Cannot detach an already joined VM thread"
            );
        }

        if (state->detached) {
            throw std::runtime_error(
                "VM thread is already detached"
            );
        }

        if (state->worker.joinable()) {
            state->worker.detach();
        }

        state->detached = true;
        threads.erase(iterator);
    }
}

bool VM::isThreadAlive(
    std::uint32_t threadId
) const {
    std::shared_ptr<ThreadState> state;

    {
        std::lock_guard<std::mutex> lock(threadsMutex);

        const auto iterator = threads.find(threadId);

        if (iterator == threads.end()) {
            throw std::runtime_error(
                "Unknown VM thread handle"
            );
        }

        state = iterator->second;
    }

    return !state->finished.load(
        std::memory_order_acquire
    );
}

bool VM::isThreadFinished(
    std::uint32_t threadId
) const {
    std::shared_ptr<ThreadState> state;

    {
        std::lock_guard<std::mutex> lock(threadsMutex);

        const auto iterator = threads.find(threadId);

        if (iterator == threads.end()) {
            throw std::runtime_error(
                "Unknown VM thread handle"
            );
        }

        state = iterator->second;
    }

    return state->finished.load(
        std::memory_order_acquire
    );
}

void VM::run(
    const Bytecode& bytecode,
    const std::vector<std::string>& arguments
) {
    auto bytecodeOwner =
        std::make_shared<const Bytecode>(
            bytecode
        );

    struct ActiveBytecodeOwnerGuard {
        std::shared_ptr<const Bytecode>& owner;
        std::shared_ptr<const Bytecode> previous;

        ActiveBytecodeOwnerGuard(
            std::shared_ptr<const Bytecode>& target,
            std::shared_ptr<const Bytecode> current
        )
            : owner(target),
              previous(std::move(target)) {
            owner = std::move(current);
        }

        ~ActiveBytecodeOwnerGuard() {
            owner = std::move(previous);
        }
    };

    ActiveBytecodeOwnerGuard ownerGuard(
        activeBytecodeOwner,
        bytecodeOwner
    );

    (void)runInternal(
        *bytecodeOwner,
        arguments,
        false,
        0,
        {}
    );

    joinThreads();
}

RegisterValue VM::runFunction(
    const Bytecode& bytecode,
    std::uint16_t functionIndex,
    const std::vector<RegisterValue>& arguments
) {
    return runFunctionOwned(
        std::make_shared<const Bytecode>(
            bytecode
        ),
        functionIndex,
        arguments
    );
}

RegisterValue VM::runFunctionOwned(
    std::shared_ptr<const Bytecode> bytecodeOwner,
    std::uint16_t functionIndex,
    const std::vector<RegisterValue>& arguments
) {
    if (!bytecodeOwner) {
        throw std::runtime_error(
            "Cannot execute without owned bytecode"
        );
    }

    struct ActiveBytecodeOwnerGuard {
        std::shared_ptr<const Bytecode>& owner;
        std::shared_ptr<const Bytecode> previous;

        ActiveBytecodeOwnerGuard(
            std::shared_ptr<const Bytecode>& target,
            std::shared_ptr<const Bytecode> current
        )
            : owner(target),
              previous(std::move(target)) {
            owner = std::move(current);
        }

        ~ActiveBytecodeOwnerGuard() {
            owner = std::move(previous);
        }
    };

    ActiveBytecodeOwnerGuard ownerGuard(
        activeBytecodeOwner,
        bytecodeOwner
    );

    RegisterValue result =
        runInternal(
            *bytecodeOwner,
            {},
            true,
            functionIndex,
            arguments
        );

    joinThreads();

    return result;
}

RegisterValue VM::runInternal(
    const Bytecode& bytecode,
    const std::vector<std::string>& arguments,
    bool functionEntry,
    std::uint16_t functionIndex,
    const std::vector<RegisterValue>& functionArguments
) {
    struct ActiveBytecodeGuard {
        VM& vm;
        const Bytecode* previous;

        ActiveBytecodeGuard(
            VM& target,
            const Bytecode* current
        )
            : vm(target),
              previous(target.activeBytecode) {
            vm.activeBytecode = current;
        }

        ~ActiveBytecodeGuard() {
            vm.activeBytecode = previous;
        }
    };

    ActiveBytecodeGuard activeBytecodeGuard(
        *this,
        &bytecode
    );

    constantPool =
        bytecode.constantPool;

    functions =
        bytecode.functions;

    classes =
        bytecode.classes;

    globalValues.clear();
    callStack.clear();

    RegisterValue runResult = NullValue{};

    globalValues.reserve(
        bytecode.globals.size()
    );

    for (
        const GlobalVariableInfo& global :
        bytecode.globals
    ) {
        globalValues.push_back(
            defaultGlobalValue(
                global.type
            )
        );
    }

    const FunctionInfo* mainFunction =
        nullptr;

    if (functionEntry) {
        if (functionIndex >= functions.size()) {
            throw std::runtime_error(
                "Thread function index out of range"
            );
        }

        mainFunction = &functions[functionIndex];

        if (mainFunction->isExtern) {
            throw std::runtime_error(
                "Cannot execute an extern function as a VM entry point"
            );
        }

        if (mainFunction->parameterCount != functionArguments.size()) {
            throw std::runtime_error(
                "Thread function argument count mismatch"
            );
        }
    }
    else {
        for (
            const FunctionInfo& function :
            functions
        ) {
            if (
                function.name == "main"
            ) {
                if (
                    mainFunction != nullptr
                ) {
                    throw std::runtime_error(
                        "Multiple entry points named 'main'"
                    );
                }

                mainFunction =
                    &function;
            }
        }

        if (mainFunction == nullptr) {
            throw std::runtime_error(
                "RuntimeError: entry point 'main' not found"
            );
        }

        if (
            mainFunction->parameterCount > 1
        ) {
            throw std::runtime_error(
                "RuntimeError: entry point 'main' accepts at most one parameter"
            );
        }
    }

    if (
        mainFunction->registerCount == 0
    ) {
        throw std::runtime_error(
            "RuntimeError: entry point 'main' has zero registers"
        );
    }

    if (
        mainFunction->address >=
        bytecode.instructions.size()
    ) {
        throw std::runtime_error(
            "RuntimeError: entry point 'main' address out of range"
        );
    }

    Frame mainFrame;

    mainFrame.registers.resize(
        mainFunction->registerCount
    );

    if (functionEntry) {
        for (
            std::size_t i = 0;
            i < functionArguments.size();
            ++i
        ) {
            mainFrame.registers[i] =
                functionArguments[i];
        }
    }
    else if (
        mainFunction->parameterCount == 1
    ) {
        std::uint32_t arrayIndex = 0;

        try {
            arrayIndex =
                gc.allocateArray(
                    static_cast<std::uint8_t>(
                        ValueType::String
                    ),
                    arguments.size()
                );

            std::lock_guard<std::recursive_mutex> lock(
                heap->mutex
            );

            std::vector<RegisterValue>& elements =
                heap->arrays[arrayIndex].elements;

            for (
                std::size_t i = 0;
                i < arguments.size();
                ++i
            ) {
                elements[i] = arguments[i];
            }
        }
        catch (const std::length_error&) {
            throw std::runtime_error(
                "main arguments exceed VM limit"
            );
        }
        catch (const std::bad_alloc&) {
            throw std::runtime_error(
                "Failed to allocate main arguments"
            );
        }

        mainFrame.registers[0] =
            ArrayReference{
                arrayIndex
            };
    }

    mainFrame.instructionPointer =
        mainFunction->address;

    mainFrame.returnInstructionPointer = 0;

    mainFrame.returnRegister = 0;

    mainFrame.hasCaller = false;
    mainFrame.returnsValue =
        mainFunction->hasReturnType;

    callStack.push_back(
        std::move(mainFrame)
    );

    while (!callStack.empty()) {
        Frame& frame =
            callStack.back();

        if (
            frame.instructionPointer >=
            bytecode.instructions.size()
        ) {
            if (!frame.hasCaller) {
                break;
            }

            throw std::runtime_error(
                "Function reached invalid instruction address"
            );
        }

        const Instruction& instruction =
            bytecode.instructions[
                frame.instructionPointer
            ];

        if (
            instruction.opcode == OpCode::PUSH_HANDLER ||
            instruction.opcode == OpCode::POP_HANDLER ||
            instruction.opcode == OpCode::THROW
        ) {
            if (
                executeExceptionInstruction(
                    bytecode,
                    instruction
                )
            ) {
                continue;
            }
        }

        if (
            instruction.opcode ==
            OpCode::JUMP
        ) {
            if (
                instruction.operand >=
                bytecode.instructions.size()
            ) {
                throw std::runtime_error(
                    "JUMP target out of range"
                );
            }

            frame.instructionPointer =
                instruction.operand;

            continue;
        }

        if (
            instruction.opcode ==
            OpCode::JUMP_IF_FALSE
        ) {
            checkRegister(
                frame,
                instruction.src1,
                "JUMP_IF_FALSE"
            );

            const RegisterValue& value =
                frame.registers[
                    instruction.src1
                ];

            const bool* condition =
                std::get_if<bool>(
                    &value
                );

            if (!condition) {
                throw std::runtime_error(
                    "JUMP_IF_FALSE requires a boolean register"
                );
            }

            if (*condition) {
                ++frame.instructionPointer;
                continue;
            }

            if (
                instruction.operand >=
                bytecode.instructions.size()
            ) {
                throw std::runtime_error(
                    "JUMP_IF_FALSE target out of range"
                );
            }

            frame.instructionPointer =
                instruction.operand;

            continue;
        }

        if (
            instruction.opcode ==
            OpCode::AWAIT
        ) {
            checkRegister(
                frame,
                instruction.src1,
                "AWAIT task"
            );

            const auto* threadId =
                std::get_if<std::uint32_t>(
                    &frame.registers[instruction.src1]
                );

            if (threadId == nullptr) {
                throw std::runtime_error(
                    "AWAIT requires a task handle"
                );
            }

            checkRegister(
                frame,
                instruction.dst,
                "AWAIT destination"
            );

            frame.registers[instruction.dst] =
                awaitThread(*threadId);

            ++frame.instructionPointer;
            continue;
        }

        if (
            instruction.opcode ==
            OpCode::CALL
        ) {
            const FunctionInfo& declaredFunction =
                getFunction(
                    instruction.operand
                );

            if (
                instruction.src2 > 0 &&
                static_cast<std::size_t>(
                    instruction.src1
                ) +
                instruction.src2 >
                frame.registers.size()
            ) {
                throw std::runtime_error(
                    "Function argument register out of range"
                );
            }

            const FunctionInfo* selectedFunction =
                &declaredFunction;

            if (
                !declaredFunction.isCustomPrimitiveMethod &&
                !declaredFunction.ownerClass.empty() &&
                !declaredFunction.isConstructor &&
                instruction.src2 > 0
            ) {
                const RegisterValue& receiverValue =
                    frame.registers[
                        instruction.src1
                    ];

                const ObjectReference* receiver =
                    std::get_if<ObjectReference>(
                        &receiverValue
                    );

                if (receiver != nullptr) {
                    selectedFunction =
                        &resolveVirtualMethod(
                            declaredFunction,
                            *receiver
                        );
                }
            }

            const FunctionInfo& function =
                *selectedFunction;

            if (
                function.isExtern
            ) {
                if (function.isVariadic) {
                    if (
                        instruction.src2 <
                        function.parameterCount
                    ) {
                        throw std::runtime_error(
                            "Function variadic argument count mismatch"
                        );
                    }
                }
                else if (
                    instruction.src2 !=
                    function.parameterCount
                ) {
                    throw std::runtime_error(
                        "Function argument count mismatch"
                    );
                }

                invokeExtern(
                    frame,
                    instruction,
                    function
                );

                ++frame.instructionPointer;

                continue;
            }

            if (
                instruction.src2 !=
                function.parameterCount
            ) {
                throw std::runtime_error(
                    "Function argument count mismatch"
                );
            }

            if (
                function.address >=
                bytecode.instructions.size()
            ) {
                throw std::runtime_error(
                    "Function address out of range"
                );
            }

            checkRegister(
                frame,
                instruction.dst,
                "CALL destination"
            );

            if (function.isAsync) {
                std::vector<RegisterValue> callArguments;
                callArguments.reserve(function.parameterCount);

                for (
                    std::size_t i = 0;
                    i < function.parameterCount;
                    ++i
                ) {
                    callArguments.push_back(
                        frame.registers[
                            instruction.src1 + i
                        ]
                    );
                }

                const std::uint16_t asyncFunctionIndex =
                    static_cast<std::uint16_t>(
                        &function - functions.data()
                    );

                frame.registers[instruction.dst] =
                    startThread(
                        asyncFunctionIndex,
                        callArguments
                    );

                ++frame.instructionPointer;
                continue;
            }

            Frame newFrame;

            newFrame.registers.resize(
                function.registerCount
            );

            newFrame.instructionPointer =
                function.address;

            newFrame.returnInstructionPointer =
                frame.instructionPointer + 1;

            newFrame.returnRegister =
                instruction.dst;

            newFrame.hasCaller = true;

            newFrame.returnsValue =
                function.hasReturnType;

            for (
                std::size_t i = 0;
                i < function.parameterCount;
                ++i
            ) {
                newFrame.registers[i] =
                    frame.registers[
                        instruction.src1 + i
                    ];
            }

            callStack.push_back(
                std::move(newFrame)
            );

            continue;
        }

        if (
            instruction.opcode ==
            OpCode::CALL_INDIRECT
        ) {
            checkRegister(
                frame,
                instruction.src1,
                "CALL_INDIRECT function"
            );

            const auto* functionIndex =
                std::get_if<std::uint16_t>(
                    &frame.registers[
                        instruction.src1
                    ]
                );

            if (functionIndex == nullptr) {
                throw std::runtime_error(
                    "CALL_INDIRECT requires a function reference"
                );
            }

            const FunctionInfo& function =
                getFunction(
                    *functionIndex
                );

            if (
                instruction.operand !=
                function.parameterCount
            ) {
                throw std::runtime_error(
                    "Function argument count mismatch"
                );
            }

            if (
                function.isExtern
            ) {
                throw std::runtime_error(
                    "CALL_INDIRECT does not support extern functions"
                );
            }

            if (
                function.address >=
                bytecode.instructions.size()
            ) {
                throw std::runtime_error(
                    "Function address out of range"
                );
            }

            if (
                instruction.operand > 0 &&
                static_cast<std::size_t>(
                    instruction.src2
                ) +
                instruction.operand >
                frame.registers.size()
            ) {
                throw std::runtime_error(
                    "Function argument register out of range"
                );
            }

            checkRegister(
                frame,
                instruction.dst,
                "CALL_INDIRECT destination"
            );

            if (function.isAsync) {
                std::vector<RegisterValue> callArguments;
                callArguments.reserve(function.parameterCount);

                for (
                    std::size_t i = 0;
                    i < function.parameterCount;
                    ++i
                ) {
                    callArguments.push_back(
                        frame.registers[
                            instruction.src2 + i
                        ]
                    );
                }

                frame.registers[instruction.dst] =
                    startThread(
                        *functionIndex,
                        callArguments
                    );

                ++frame.instructionPointer;
                continue;
            }

            Frame newFrame;

            newFrame.registers.resize(
                function.registerCount
            );

            newFrame.instructionPointer =
                function.address;

            newFrame.returnInstructionPointer =
                frame.instructionPointer + 1;

            newFrame.returnRegister =
                instruction.dst;

            newFrame.hasCaller = true;

            newFrame.returnsValue =
                function.hasReturnType;

            for (
                std::size_t i = 0;
                i < function.parameterCount;
                ++i
            ) {
                newFrame.registers[i] =
                    frame.registers[
                        instruction.src2 + i
                    ];
            }

            callStack.push_back(
                std::move(newFrame)
            );

            continue;
        }

        if (instruction.opcode == OpCode::RETURN) {
            checkRegister(
                frame,
                instruction.src1,
                "RETURN"
            );

            const RegisterValue returnValue =
                frame.registers[instruction.src1];

            if (!frame.hasCaller) {
                runResult =
                    frame.returnsValue
                        ? returnValue
                        : RegisterValue{NullValue{}};

                callStack.pop_back();
                break;
            }

            const RegisterIndex returnRegister =
                frame.returnRegister;

            const std::size_t returnInstructionPointer =
                frame.returnInstructionPointer;

            const bool returnsValue =
                frame.returnsValue;

            callStack.pop_back();

            if (callStack.empty()) {
                throw std::runtime_error(
                    "Invalid call stack state"
                );
            }

            Frame& caller =
                callStack.back();

            if (returnsValue) {
                checkRegister(
                    caller,
                    returnRegister,
                    "RETURN destination"
                );

                caller.registers[
                    returnRegister
                ] = returnValue;
            }

            caller.instructionPointer =
                returnInstructionPointer;

            continue;
        }

        if (
            instruction.opcode ==
            OpCode::HALT
        ) {
            break;
        }

        execute(
            frame,
            instruction
        );

        ++frame.instructionPointer;
    }

    return runResult;
}

void VM::checkWordSize(
    const RegisterValue& value,
    const char* operation
) const {
    if (wordSizeBits == 64) {
        return;
    }

    if (const auto* size = std::get_if<KirSize>(&value)) {
        if (
            size->value <
                std::numeric_limits<std::int32_t>::min() ||
            size->value >
                std::numeric_limits<std::int32_t>::max()
        ) {
            throw std::runtime_error(
                std::string(operation) +
                ": size overflow for 32-bit target"
            );
        }
    }

    if (const auto* size = std::get_if<KirUSize>(&value)) {
        if (
            size->value >
                std::numeric_limits<std::uint32_t>::max()
        ) {
            throw std::runtime_error(
                std::string(operation) +
                ": usize overflow for 32-bit target"
            );
        }
    }
}

void VM::execute(
    Frame& frame,
    const Instruction& instruction
) {
    switch (instruction.opcode) {
        case OpCode::NOP:
            break;

        case OpCode::LOAD_CONST: {
            if (
                instruction.operand >=
                constantPool.constants.size()
            ) {
                throw std::runtime_error(
                    "Constant pool index out of range"
                );
            }

            checkRegister(
                frame,
                instruction.dst,
                "LOAD_CONST destination"
            );

            const Constant& constant =
                constantPool.constants[
                    instruction.operand
                ];

            if (
                std::holds_alternative<
                    std::int8_t
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<std::int8_t>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    std::uint8_t
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<std::uint8_t>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    std::int16_t
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<std::int16_t>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    std::uint16_t
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<std::uint16_t>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    std::int32_t
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<std::int32_t>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    std::uint32_t
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<std::uint32_t>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    std::int64_t
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<std::int64_t>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    std::uint64_t
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<std::uint64_t>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    KirSize
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<KirSize>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    KirUSize
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<KirUSize>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    double
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<double>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    std::string
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<std::string>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    bool
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<bool>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    char32_t
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<char32_t>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    NullValue
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    NullValue{};
            }
            else {
                throw std::runtime_error(
                    "Unknown constant type"
                );
            }

            break;
        }

        case OpCode::MOVE:
            checkRegister(
                frame,
                instruction.dst,
                "MOVE destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "MOVE source"
            );

            frame.registers[
                instruction.dst
            ] =
                frame.registers[
                    instruction.src1
                ];

            break;

        case OpCode::LOAD_GLOBAL: {
            if (
                instruction.operand >=
                globalValues.size()
            ) {
                throw std::runtime_error(
                    "LOAD_GLOBAL index out of range"
                );
            }

            checkRegister(
                frame,
                instruction.dst,
                "LOAD_GLOBAL destination"
            );

            frame.registers[
                instruction.dst
            ] =
                globalValues[
                    instruction.operand
                ];

            break;
        }

        case OpCode::STORE_GLOBAL: {
            if (
                instruction.operand >=
                globalValues.size()
            ) {
                throw std::runtime_error(
                    "STORE_GLOBAL index out of range"
                );
            }

            checkRegister(
                frame,
                instruction.src1,
                "STORE_GLOBAL source"
            );

            globalValues[
                instruction.operand
            ] =
                frame.registers[
                    instruction.src1
                ];

            break;
        }

        case OpCode::ADD: {
            checkRegister(
                frame,
                instruction.dst,
                "ADD destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "ADD left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "ADD right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            frame.registers[
                instruction.dst
            ] =
                std::visit(
                    [](const auto& a,
                       const auto& b)
                        -> RegisterValue {
                        using A =
                            std::decay_t<
                                decltype(a)
                            >;

                        using B =
                            std::decay_t<
                                decltype(b)
                            >;

                        if constexpr (
                            std::is_same_v<A, B> &&
                            VmIntegerTraits<A>::supported
                        ) {
                            return integerAdd(
                                a,
                                b
                            );
                        }
                        else if constexpr (
                            std::is_same_v<A, B> &&
                            std::is_same_v<A, double>
                        ) {
                            return a + b;
                        }
                        else if constexpr (
                            std::is_same_v<A, std::string> &&
                            std::is_same_v<B, std::string>
                        ) {
                            return a + b;
                        }
                        else if constexpr (
                            std::is_same_v<A, std::string>
                        ) {
                            return a + registerValueToString(b);
                        }
                        else if constexpr (
                            std::is_same_v<B, std::string>
                        ) {
                            return registerValueToString(a) + b;
                        }
                        else {
                            throw std::runtime_error(
                                "ADD requires matching numeric types or a string operand"
                            );
                        }
                    },
                    left,
                    right
                );

            break;
        }

        case OpCode::SUB: {
            checkRegister(
                frame,
                instruction.dst,
                "SUB destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "SUB left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "SUB right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            frame.registers[
                instruction.dst
            ] =
                std::visit(
                    [](const auto& a,
                       const auto& b)
                        -> RegisterValue {
                        using A =
                            std::decay_t<
                                decltype(a)
                            >;

                        using B =
                            std::decay_t<
                                decltype(b)
                            >;

                        if constexpr (
                            std::is_same_v<A, B> &&
                            VmIntegerTraits<A>::supported
                        ) {
                            return integerSubtract(
                                a,
                                b
                            );
                        }
                        else if constexpr (
                            std::is_same_v<A, B> &&
                            std::is_same_v<A, double>
                        ) {
                            return a - b;
                        }
                        else {
                            throw std::runtime_error(
                                "SUB requires matching numeric types"
                            );
                        }
                    },
                    left,
                    right
                );

            break;
        }

        case OpCode::MUL: {
            checkRegister(
                frame,
                instruction.dst,
                "MUL destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "MUL left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "MUL right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            frame.registers[
                instruction.dst
            ] =
                std::visit(
                    [](const auto& a,
                       const auto& b)
                        -> RegisterValue {
                        using A =
                            std::decay_t<
                                decltype(a)
                            >;

                        using B =
                            std::decay_t<
                                decltype(b)
                            >;

                        if constexpr (
                            std::is_same_v<A, B> &&
                            VmIntegerTraits<A>::supported
                        ) {
                            return integerMultiply(
                                a,
                                b
                            );
                        }
                        else if constexpr (
                            std::is_same_v<A, B> &&
                            std::is_same_v<A, double>
                        ) {
                            return a * b;
                        }
                        else {
                            throw std::runtime_error(
                                "MUL requires matching numeric types"
                            );
                        }
                    },
                    left,
                    right
                );

            break;
        }

        case OpCode::DIV: {
            checkRegister(
                frame,
                instruction.dst,
                "DIV destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "DIV left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "DIV right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            frame.registers[
                instruction.dst
            ] =
                std::visit(
                    [](const auto& a,
                       const auto& b)
                        -> RegisterValue {
                        using A =
                            std::decay_t<
                                decltype(a)
                            >;

                        using B =
                            std::decay_t<
                                decltype(b)
                            >;

                        if constexpr (
                            std::is_same_v<A, B> &&
                            VmIntegerTraits<A>::supported
                        ) {
                            return integerDivide(
                                a,
                                b
                            );
                        }
                        else if constexpr (
                            std::is_same_v<A, B> &&
                            std::is_same_v<A, double>
                        ) {
                            if (b == 0.0) {
                                throw std::runtime_error(
                                    "Division by zero"
                                );
                            }

                            return a / b;
                        }
                        else {
                            throw std::runtime_error(
                                "DIV requires matching numeric types"
                            );
                        }
                    },
                    left,
                    right
                );

            break;
        }

        case OpCode::MOD: {
            checkRegister(
                frame,
                instruction.dst,
                "MOD destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "MOD left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "MOD right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            frame.registers[
                instruction.dst
            ] =
                std::visit(
                    [](const auto& a,
                       const auto& b)
                        -> RegisterValue {
                        using A =
                            std::decay_t<
                                decltype(a)
                            >;

                        using B =
                            std::decay_t<
                                decltype(b)
                            >;

                        if constexpr (
                            std::is_same_v<A, B> &&
                            VmIntegerTraits<A>::supported
                        ) {
                            return integerModulo(
                                a,
                                b
                            );
                        }
                        else {
                            throw std::runtime_error(
                                "MOD requires matching integer types"
                            );
                        }
                    },
                    left,
                    right
                );

            break;
        }

        case OpCode::BIT_AND: {
            checkRegister(
                frame,
                instruction.dst,
                "BIT_AND destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "BIT_AND left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "BIT_AND right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            frame.registers[
                instruction.dst
            ] =
                std::visit(
                    [](const auto& a,
                       const auto& b)
                        -> RegisterValue {
                        using A =
                            std::decay_t<
                                decltype(a)
                            >;

                        using B =
                            std::decay_t<
                                decltype(b)
                            >;

                        if constexpr (
                            std::is_same_v<A, B> &&
                            VmIntegerTraits<A>::supported
                        ) {
                            return integerBitAnd(
                                a,
                                b
                            );
                        }
                        else {
                            throw std::runtime_error(
                                "BIT_AND requires matching integer types"
                            );
                        }
                    },
                    left,
                    right
                );

            break;
        }

        case OpCode::BIT_OR: {
            checkRegister(
                frame,
                instruction.dst,
                "BIT_OR destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "BIT_OR left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "BIT_OR right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            frame.registers[
                instruction.dst
            ] =
                std::visit(
                    [](const auto& a,
                       const auto& b)
                        -> RegisterValue {
                        using A =
                            std::decay_t<
                                decltype(a)
                            >;

                        using B =
                            std::decay_t<
                                decltype(b)
                            >;

                        if constexpr (
                            std::is_same_v<A, B> &&
                            VmIntegerTraits<A>::supported
                        ) {
                            return integerBitOr(
                                a,
                                b
                            );
                        }
                        else {
                            throw std::runtime_error(
                                "BIT_OR requires matching integer types"
                            );
                        }
                    },
                    left,
                    right
                );

            break;
        }

        case OpCode::BIT_XOR: {
            checkRegister(
                frame,
                instruction.dst,
                "BIT_XOR destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "BIT_XOR left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "BIT_XOR right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            frame.registers[
                instruction.dst
            ] =
                std::visit(
                    [](const auto& a,
                       const auto& b)
                        -> RegisterValue {
                        using A =
                            std::decay_t<
                                decltype(a)
                            >;

                        using B =
                            std::decay_t<
                                decltype(b)
                            >;

                        if constexpr (
                            std::is_same_v<A, B> &&
                            VmIntegerTraits<A>::supported
                        ) {
                            return integerBitXor(
                                a,
                                b
                            );
                        }
                        else {
                            throw std::runtime_error(
                                "BIT_XOR requires matching integer types"
                            );
                        }
                    },
                    left,
                    right
                );

            break;
        }

        case OpCode::BIT_NOT: {
            checkRegister(
                frame,
                instruction.dst,
                "BIT_NOT destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "BIT_NOT operand"
            );

            const RegisterValue& value =
                frame.registers[
                    instruction.src1
                ];

            frame.registers[
                instruction.dst
            ] =
                std::visit(
                    [](const auto& value)
                        -> RegisterValue {
                        using T =
                            std::decay_t<
                                decltype(value)
                            >;

                        if constexpr (
                            VmIntegerTraits<T>::supported
                        ) {
                            return integerBitNot(
                                value
                            );
                        }
                        else {
                            throw std::runtime_error(
                                "BIT_NOT requires an integer register"
                            );
                        }
                    },
                    value
                );

            break;
        }

        case OpCode::NEGATE: {
            checkRegister(
                frame,
                instruction.dst,
                "NEGATE destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "NEGATE operand"
            );

            const RegisterValue& value =
                frame.registers[
                    instruction.src1
                ];

            frame.registers[
                instruction.dst
            ] =
                std::visit(
                    [](const auto& value)
                        -> RegisterValue {
                        using T =
                            std::decay_t<
                                decltype(value)
                            >;

                        if constexpr (
                            VmIntegerTraits<T>::supported
                        ) {
                            using Raw =
                                VmIntegerRaw<T>;

                            if constexpr (
                                std::is_signed_v<Raw>
                            ) {
                                return integerNegate(
                                    value
                                );
                            }
                            else {
                                throw std::runtime_error(
                                    "NEGATE requires a signed integer or floating-point register"
                                );
                            }
                        }
                        else if constexpr (
                            std::is_same_v<T, double>
                        ) {
                            return -value;
                        }
                        else {
                            throw std::runtime_error(
                                "NEGATE requires a numeric register"
                            );
                        }
                    },
                    value
                );

            break;
        }

        case OpCode::SHIFT_LEFT: {
            checkRegister(
                frame,
                instruction.dst,
                "SHIFT_LEFT destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "SHIFT_LEFT left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "SHIFT_LEFT right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            std::uint64_t shift = 0;

            std::visit(
                [&shift](const auto& value) {
                    using T =
                        std::decay_t<
                            decltype(value)
                        >;

                    if constexpr (
                        VmIntegerTraits<T>::supported
                    ) {
                        using Raw =
                            VmIntegerRaw<T>;

                        const Raw raw =
                            integerRaw(value);

                        if constexpr (
                            std::is_signed_v<Raw>
                        ) {
                            if (
                                raw < 0 ||
                                raw > 63
                            ) {
                                throw std::runtime_error(
                                    "SHIFT_LEFT shift count out of range"
                                );
                            }
                        }
                        else {
                            if (
                                raw > 63
                            ) {
                                throw std::runtime_error(
                                    "SHIFT_LEFT shift count out of range"
                                );
                            }
                        }

                        shift =
                            static_cast<
                                std::uint64_t
                            >(raw);
                    }
                    else {
                        throw std::runtime_error(
                            "SHIFT_LEFT requires integer shift count"
                        );
                    }
                },
                right
            );

            frame.registers[
                instruction.dst
            ] =
                std::visit(
                    [shift](const auto& value)
                        -> RegisterValue {
                        using T =
                            std::decay_t<
                                decltype(value)
                            >;

                        if constexpr (
                            VmIntegerTraits<T>::supported
                        ) {
                            using Raw =
                                VmIntegerRaw<T>;

                            using Unsigned =
                                std::make_unsigned_t<
                                    Raw
                                >;

                            const Unsigned result =
                                static_cast<Unsigned>(
                                    integerRaw(value)
                                ) << shift;

                            if constexpr (
                                std::is_same_v<
                                    T,
                                    std::uint8_t
                                >
                            ) {
                                if (result > 255) {
                                    throw std::runtime_error(
                                        "SHIFT_LEFT byte overflow"
                                    );
                                }
                            }

                            return integerFromRaw<T>(
                                static_cast<Raw>(
                                    result
                                )
                            );
                        }
                        else {
                            throw std::runtime_error(
                                "SHIFT_LEFT requires integer registers"
                            );
                        }
                    },
                    left
                );

            break;
        }

        case OpCode::SHIFT_RIGHT: {
            checkRegister(
                frame,
                instruction.dst,
                "SHIFT_RIGHT destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "SHIFT_RIGHT left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "SHIFT_RIGHT right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            std::uint64_t shift = 0;

            std::visit(
                [&shift](const auto& value) {
                    using T =
                        std::decay_t<
                            decltype(value)
                        >;

                    if constexpr (
                        VmIntegerTraits<T>::supported
                    ) {
                        using Raw =
                            VmIntegerRaw<T>;

                        const Raw raw =
                            integerRaw(value);

                        if constexpr (
                            std::is_signed_v<Raw>
                        ) {
                            if (
                                raw < 0 ||
                                raw > 63
                            ) {
                                throw std::runtime_error(
                                    "SHIFT_RIGHT shift count out of range"
                                );
                            }
                        }
                        else {
                            if (
                                raw > 63
                            ) {
                                throw std::runtime_error(
                                    "SHIFT_RIGHT shift count out of range"
                                );
                            }
                        }

                        shift =
                            static_cast<
                                std::uint64_t
                            >(raw);
                    }
                    else {
                        throw std::runtime_error(
                            "SHIFT_RIGHT requires integer shift count"
                        );
                    }
                },
                right
            );

            frame.registers[
                instruction.dst
            ] =
                std::visit(
                    [shift](const auto& value)
                        -> RegisterValue {
                        using T =
                            std::decay_t<
                                decltype(value)
                            >;

                        if constexpr (
                            VmIntegerTraits<T>::supported
                        ) {
                            using Raw =
                                VmIntegerRaw<T>;

                            const Raw result =
                                static_cast<Raw>(
                                    integerRaw(value) >>
                                    shift
                                );

                            return integerFromRaw<T>(
                                result
                            );
                        }
                        else {
                            throw std::runtime_error(
                                "SHIFT_RIGHT requires integer registers"
                            );
                        }
                    },
                    left
                );

            break;
        }

        case OpCode::EQ: {
            checkRegister(
                frame,
                instruction.dst,
                "EQ destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "EQ left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "EQ right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            bool result = false;

            if (
                left.index() ==
                right.index()
            ) {
                result =
                    std::visit(
                        [](const auto& a,
                           const auto& b) {
                            using A =
                                std::decay_t<
                                    decltype(a)
                                >;

                            using B =
                                std::decay_t<
                                    decltype(b)
                                >;

                            if constexpr (
                                std::is_same_v<A, B>
                            ) {
                                return a == b;
                            }
                            else {
                                return false;
                            }
                        },
                        left,
                        right
                    );
            }

            frame.registers[
                instruction.dst
            ] =
                result;

            break;
        }

        case OpCode::NE: {
            checkRegister(
                frame,
                instruction.dst,
                "NE destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "NE left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "NE right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            bool result = true;

            if (
                left.index() ==
                right.index()
            ) {
                result =
                    std::visit(
                        [](const auto& a,
                           const auto& b) {
                            using A =
                                std::decay_t<
                                    decltype(a)
                                >;

                            using B =
                                std::decay_t<
                                    decltype(b)
                                >;

                            if constexpr (
                                std::is_same_v<A, B>
                            ) {
                                return a != b;
                            }
                            else {
                                return true;
                            }
                        },
                        left,
                        right
                    );
            }

            frame.registers[
                instruction.dst
            ] =
                result;

            break;
        }

        case OpCode::LT:
        case OpCode::GT:
        case OpCode::LE:
        case OpCode::GE: {
            checkRegister(
                frame,
                instruction.dst,
                "comparison destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "comparison left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "comparison right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            const bool result =
                std::visit(
                    [&instruction](const auto& a,
                                   const auto& b)
                        -> bool {
                        using A =
                            std::decay_t<
                                decltype(a)
                            >;

                        using B =
                            std::decay_t<
                                decltype(b)
                            >;

                        if constexpr (
                            std::is_same_v<A, B> &&
                            VmIntegerTraits<A>::supported
                        ) {
                            const auto leftValue =
                                integerRaw(a);

                            const auto rightValue =
                                integerRaw(b);

                            switch (
                                instruction.opcode
                            ) {
                                case OpCode::LT:
                                    return leftValue <
                                           rightValue;

                                case OpCode::GT:
                                    return leftValue >
                                           rightValue;

                                case OpCode::LE:
                                    return leftValue <=
                                           rightValue;

                                case OpCode::GE:
                                    return leftValue >=
                                           rightValue;

                                default:
                                    break;
                            }

                            return false;
                        }
                        else if constexpr (
                            std::is_same_v<A, B> &&
                            std::is_same_v<A, double>
                        ) {
                            switch (
                                instruction.opcode
                            ) {
                                case OpCode::LT:
                                    return a < b;

                                case OpCode::GT:
                                    return a > b;

                                case OpCode::LE:
                                    return a <= b;

                                case OpCode::GE:
                                    return a >= b;

                                default:
                                    break;
                            }

                            return false;
                        }
                        else {
                            throw std::runtime_error(
                                "Comparison requires matching numeric types"
                            );
                        }
                    },
                    left,
                    right
                );

            frame.registers[
                instruction.dst
            ] =
                result;

            break;
        }

        case OpCode::NOT: {
            checkRegister(
                frame,
                instruction.dst,
                "NOT destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "NOT operand"
            );

            const auto* value =
                std::get_if<bool>(
                    &frame.registers[
                        instruction.src1
                    ]
                );

            if (!value) {
                throw std::runtime_error(
                    "NOT requires a boolean register"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                !*value;

            break;
        }

        case OpCode::AND: {
            checkRegister(
                frame,
                instruction.dst,
                "AND destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "AND left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "AND right operand"
            );

            const auto* left =
                std::get_if<bool>(
                    &frame.registers[
                        instruction.src1
                    ]
                );

            const auto* right =
                std::get_if<bool>(
                    &frame.registers[
                        instruction.src2
                    ]
                );

            if (!left || !right) {
                throw std::runtime_error(
                    "AND requires boolean registers"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                *left && *right;

            break;
        }

        case OpCode::OR: {
            checkRegister(
                frame,
                instruction.dst,
                "OR destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "OR left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "OR right operand"
            );

            const auto* left =
                std::get_if<bool>(
                    &frame.registers[
                        instruction.src1
                    ]
                );

            const auto* right =
                std::get_if<bool>(
                    &frame.registers[
                        instruction.src2
                    ]
                );

            if (!left || !right) {
                throw std::runtime_error(
                    "OR requires boolean registers"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                *left || *right;

            break;
        }

        case OpCode::IS: {
            std::lock_guard<std::recursive_mutex> heapLock(
                heap->mutex
            );

            checkRegister(
                frame,
                instruction.dst,
                "IS destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "IS operand"
            );

            const RegisterValue& value =
                frame.registers[
                    instruction.src1
                ];

            bool result = false;

            if (
                instruction.src2 ==
                static_cast<std::uint8_t>(
                    IsTargetKind::Class
                )
            ) {
                (void)getClass(
                    instruction.operand
                );

                const ObjectReference* reference =
                    std::get_if<ObjectReference>(
                        &value
                    );

                if (reference != nullptr) {
                    std::uint16_t actualClassId =
                        getObject(*reference).classId;

                    bool resolved = false;

                    for (
                        std::size_t depth = 0;
                        depth < classes.size();
                        ++depth
                    ) {
                        const ClassInfo& actualClass =
                            getClass(
                                actualClassId
                            );

                        if (
                            actualClassId ==
                            instruction.operand
                        ) {
                            result = true;
                            resolved = true;
                            break;
                        }

                        if (
                            !actualClass.hasBaseClass
                        ) {
                            resolved = true;
                            break;
                        }

                        actualClassId =
                            actualClass.baseClassId;
                    }

                    if (!resolved) {
                        throw std::runtime_error(
                            "Cyclic class inheritance metadata"
                        );
                    }
                }
            }
            else if (
                instruction.src2 ==
                static_cast<std::uint8_t>(
                    IsTargetKind::ValueType
                )
            ) {
                if (
                    instruction.operand >
                    static_cast<std::uint16_t>(
                        ValueType::Array
                    )
                ) {
                    throw std::runtime_error(
                        "Invalid value type in IS"
                    );
                }

                result =
                    matchesValueType(
                        value,
                        static_cast<ValueType>(
                            instruction.operand
                        )
                    );
            }
            else {
                throw std::runtime_error(
                    "Invalid IS target kind"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                result;

            break;
        }

        case OpCode::NEW_OBJECT: {
            checkRegister(
                frame,
                instruction.dst,
                "NEW_OBJECT destination"
            );

            const ClassInfo& classInfo =
                getClass(
                    instruction.operand
                );

            const std::uint32_t objectIndex =
                gc.allocateObject(
                    classInfo.id
                );

            frame.registers[
                instruction.dst
            ] =
                ObjectReference{
                    objectIndex
                };

            break;
        }

        case OpCode::GET_FIELD: {
            std::lock_guard<std::recursive_mutex> heapLock(
                heap->mutex
            );

            checkRegister(
                frame,
                instruction.dst,
                "GET_FIELD destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "GET_FIELD object"
            );

            const RegisterValue& value =
                frame.registers[
                    instruction.src1
                ];

            const ObjectReference* reference =
                std::get_if<ObjectReference>(
                    &value
                );

            if (!reference) {
                throw std::runtime_error(
                    "GET_FIELD requires an object reference"
                );
            }

            const ObjectInstance& object =
                getObject(
                    *reference
                );

            const ClassInfo& classInfo =
                getClass(
                    object.classId
                );

            if (
                instruction.operand >=
                classInfo.fields.size()
            ) {
                throw std::runtime_error(
                    "GET_FIELD field index out of range"
                );
            }

            if (
                instruction.operand >=
                object.fields.size()
            ) {
                throw std::runtime_error(
                    "GET_FIELD object field index out of range"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                object.fields[
                    instruction.operand
                ];

            break;
        }

        case OpCode::SET_FIELD: {
            std::lock_guard<std::recursive_mutex> heapLock(
                heap->mutex
            );

            checkRegister(
                frame,
                instruction.src1,
                "SET_FIELD object"
            );

            checkRegister(
                frame,
                instruction.src2,
                "SET_FIELD value"
            );

            const RegisterValue& value =
                frame.registers[
                    instruction.src1
                ];

            const ObjectReference* reference =
                std::get_if<ObjectReference>(
                    &value
                );

            if (!reference) {
                throw std::runtime_error(
                    "SET_FIELD requires an object reference"
                );
            }

            ObjectInstance& object =
                getObject(
                    *reference
                );

            const ClassInfo& classInfo =
                getClass(
                    object.classId
                );

            if (
                instruction.operand >=
                classInfo.fields.size()
            ) {
                throw std::runtime_error(
                    "SET_FIELD field index out of range"
                );
            }

            if (
                instruction.operand >=
                object.fields.size()
            ) {
                throw std::runtime_error(
                    "SET_FIELD object field index out of range"
                );
            }

            object.fields[
                instruction.operand
            ] =
                frame.registers[
                    instruction.src2
                ];

            break;
        }

        case OpCode::NEW_ARRAY: {
            checkRegister(
                frame,
                instruction.dst,
                "NEW_ARRAY destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "NEW_ARRAY length"
            );

            const RegisterValue& lengthValue =
                frame.registers[
                    instruction.src1
                ];

            std::size_t length = 0;

            std::visit(
                [&length](const auto& value) {
                    using T =
                        std::decay_t<
                            decltype(value)
                        >;

                    if constexpr (
                        VmIntegerTraits<T>::supported
                    ) {
                        length =
                            checkedArrayIndex(
                                value,
                                "NEW_ARRAY"
                            );
                    }
                    else {
                        throw std::runtime_error(
                            "NEW_ARRAY length must be an integer"
                        );
                    }
                },
                lengthValue
            );

            const ValueType elementType =
                decodeValueType(
                    instruction.operand
                );

            const std::uint32_t arrayIndex =
                gc.allocateArray(
                    static_cast<std::uint8_t>(
                        elementType
                    ),
                    length
                );

            frame.registers[
                instruction.dst
            ] =
                ArrayReference{
                    arrayIndex
                };

            break;
        }

        case OpCode::GET_INDEX: {
            std::lock_guard<std::recursive_mutex> heapLock(
                heap->mutex
            );

            checkRegister(
                frame,
                instruction.dst,
                "GET_INDEX destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "GET_INDEX array"
            );

            checkRegister(
                frame,
                instruction.src2,
                "GET_INDEX index"
            );

            const RegisterValue& arrayValue =
                frame.registers[
                    instruction.src1
                ];

            const ArrayReference* reference =
                std::get_if<ArrayReference>(
                    &arrayValue
                );

            if (!reference) {
                throw std::runtime_error(
                    "GET_INDEX requires an array reference"
                );
            }

            const std::size_t index =
                getArrayIndex(
                    frame.registers[
                        instruction.src2
                    ],
                    "GET_INDEX"
                );

            const ArrayInstance& array =
                getArray(
                    *reference
                );

            if (
                index >=
                array.elements.size()
            ) {
                throw std::runtime_error(
                    "GET_INDEX index out of bounds"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                array.elements[
                    index
                ];

            break;
        }

        case OpCode::SET_INDEX: {
            std::lock_guard<std::recursive_mutex> heapLock(
                heap->mutex
            );

            checkRegister(
                frame,
                instruction.dst,
                "SET_INDEX value"
            );

            checkRegister(
                frame,
                instruction.src1,
                "SET_INDEX array"
            );

            checkRegister(
                frame,
                instruction.src2,
                "SET_INDEX index"
            );

            const RegisterValue& arrayValue =
                frame.registers[
                    instruction.src1
                ];

            const ArrayReference* reference =
                std::get_if<ArrayReference>(
                    &arrayValue
                );

            if (!reference) {
                throw std::runtime_error(
                    "SET_INDEX requires an array reference"
                );
            }

            const std::size_t index =
                getArrayIndex(
                    frame.registers[
                        instruction.src2
                    ],
                    "SET_INDEX"
                );

            ArrayInstance& array =
                getArray(
                    *reference
                );

            if (
                index >=
                array.elements.size()
            ) {
                throw std::runtime_error(
                    "SET_INDEX index out of bounds"
                );
            }

            array.elements[
                index
            ] =
                frame.registers[
                    instruction.dst
                ];

            break;
        }

        case OpCode::ARRAY_LENGTH: {
            std::lock_guard<std::recursive_mutex> heapLock(
                heap->mutex
            );

            checkRegister(
                frame,
                instruction.dst,
                "ARRAY_LENGTH destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "ARRAY_LENGTH array"
            );

            const RegisterValue& arrayValue =
                frame.registers[
                    instruction.src1
                ];

            const ArrayReference* reference =
                std::get_if<ArrayReference>(
                    &arrayValue
                );

            if (!reference) {
                throw std::runtime_error(
                    "ARRAY_LENGTH requires an array reference"
                );
            }

            const ArrayInstance& array =
                getArray(
                    *reference
                );

            if (
                array.elements.size() >
                static_cast<std::size_t>(
                    std::numeric_limits<
                        std::int32_t
                    >::max()
                )
            ) {
                throw std::runtime_error(
                    "ARRAY_LENGTH exceeds integer range"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                static_cast<
                    std::int32_t
                >(
                    array.elements.size()
                );

            break;
        }

        case OpCode::RETURN:
        case OpCode::JUMP:
        case OpCode::JUMP_IF_FALSE:
        case OpCode::CALL:
        case OpCode::CALL_INDIRECT:
        case OpCode::AWAIT:
        case OpCode::HALT:
            break;

        default:
            throw std::runtime_error(
                "Unknown opcode"
            );
    }
    
    if (instruction.dst < frame.registers.size()) {
        checkWordSize(
            frame.registers[instruction.dst],
            "Runtime"
        );
    }
}