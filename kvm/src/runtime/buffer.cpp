#include "runtime.hpp"

#include <cstring>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

struct BufferState {
    std::vector<std::int8_t> data;
    std::size_t position = 0;
    std::size_t limit = 0;
};

std::unordered_map<std::int64_t, BufferState> buffers;
std::int64_t nextHandle = 1;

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

std::int64_t getSizeValue(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<KirSize>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a size argument"
        );
    }

    return value->value;
}

std::size_t getNonNegativeSize(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const std::int64_t value =
        getSizeValue(arguments, index, functionName);

    if (value < 0) {
        throw std::runtime_error(
            std::string(functionName) +
            " does not accept negative sizes"
        );
    }

    const auto unsignedValue =
        static_cast<std::uint64_t>(value);

    if (
        unsignedValue >
        static_cast<std::uint64_t>(
            std::numeric_limits<std::size_t>::max()
        )
    ) {
        throw std::runtime_error(
            std::string(functionName) +
            " size exceeds the platform limit"
        );
    }

    return static_cast<std::size_t>(unsignedValue);
}

std::int64_t getHandle(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const std::int64_t handle =
        getSizeValue(arguments, index, functionName);

    if (handle <= 0) {
        throw std::runtime_error(
            std::string(functionName) +
            " received an invalid buffer handle"
        );
    }

    return handle;
}

BufferState& getBuffer(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const std::int64_t handle =
        getHandle(arguments, index, functionName);

    const auto iterator =
        buffers.find(handle);

    if (iterator == buffers.end()) {
        throw std::runtime_error(
            std::string(functionName) +
            " received an unknown or disposed buffer"
        );
    }

    return iterator->second;
}

std::int8_t getByteValue(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<std::int8_t>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a byte argument"
        );
    }

    return *value;
}

const std::string& getStringValue(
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

KirSize makeSize(std::size_t value) {
    const std::uint64_t unsignedValue =
        static_cast<std::uint64_t>(value);

    if (
        unsignedValue >
        static_cast<std::uint64_t>(
            std::numeric_limits<std::int64_t>::max()
        )
    ) {
        throw std::runtime_error(
            "Buffer size exceeds the Kir size range"
        );
    }

    return KirSize{
        static_cast<std::int64_t>(value)
    };
}

void checkReadableOrWritableIndex(
    const BufferState& buffer,
    std::size_t index,
    const char* functionName
) {
    if (index >= buffer.limit) {
        throw std::runtime_error(
            std::string(functionName) +
            " index is outside the buffer limit"
        );
    }
}

}

void registerRuntimeBuffer(Runtime& runtime) {
    runtime.registerFunction(
        "bufferCreate",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "bufferCreate"
            );

            const std::size_t capacity =
                getNonNegativeSize(
                    arguments,
                    0,
                    "bufferCreate"
                );

            if (
                nextHandle <= 0 ||
                nextHandle ==
                    std::numeric_limits<std::int64_t>::max()
            ) {
                throw std::runtime_error(
                    "Buffer handle limit exceeded"
                );
            }

            BufferState buffer;

            buffer.data.resize(capacity, 0);
            buffer.position = 0;
            buffer.limit = capacity;

            const std::int64_t handle =
                nextHandle++;

            const auto [iterator, inserted] =
                buffers.emplace(
                    handle,
                    std::move(buffer)
                );

            if (!inserted) {
                throw std::runtime_error(
                    "Failed to register buffer"
                );
            }

            return KirSize{handle};
        }
    );

    runtime.registerFunction(
        "bufferDispose",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "bufferDispose"
            );

            const std::int64_t handle =
                getHandle(
                    arguments,
                    0,
                    "bufferDispose"
                );

            if (buffers.erase(handle) == 0) {
                throw std::runtime_error(
                    "bufferDispose received an unknown or disposed buffer"
                );
            }

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "bufferCapacity",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "bufferCapacity"
            );

            BufferState& buffer =
                getBuffer(
                    arguments,
                    0,
                    "bufferCapacity"
                );

            return makeSize(buffer.data.size());
        }
    );

    runtime.registerFunction(
        "bufferPosition",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "bufferPosition"
            );

            BufferState& buffer =
                getBuffer(
                    arguments,
                    0,
                    "bufferPosition"
                );

            return makeSize(buffer.position);
        }
    );

    runtime.registerFunction(
        "bufferLimit",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "bufferLimit"
            );

            BufferState& buffer =
                getBuffer(
                    arguments,
                    0,
                    "bufferLimit"
                );

            return makeSize(buffer.limit);
        }
    );

    runtime.registerFunction(
        "bufferSetPosition",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "bufferSetPosition"
            );

            BufferState& buffer =
                getBuffer(
                    arguments,
                    0,
                    "bufferSetPosition"
                );

            const std::size_t position =
                getNonNegativeSize(
                    arguments,
                    1,
                    "bufferSetPosition"
                );

            if (position > buffer.limit) {
                throw std::runtime_error(
                    "bufferSetPosition exceeds the buffer limit"
                );
            }

            buffer.position = position;

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "bufferSetLimit",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "bufferSetLimit"
            );

            BufferState& buffer =
                getBuffer(
                    arguments,
                    0,
                    "bufferSetLimit"
                );

            const std::size_t limit =
                getNonNegativeSize(
                    arguments,
                    1,
                    "bufferSetLimit"
                );

            if (limit > buffer.data.size()) {
                throw std::runtime_error(
                    "bufferSetLimit exceeds the buffer capacity"
                );
            }

            buffer.limit = limit;

            if (buffer.position > buffer.limit) {
                buffer.position = buffer.limit;
            }

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "bufferSetString",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "bufferSetString"
            );

            BufferState& buffer =
                getBuffer(
                    arguments,
                    0,
                    "bufferSetString"
                );

            const std::string& value =
                getStringValue(
                    arguments,
                    1,
                    "bufferSetString"
                );

            if (value.size() > buffer.data.max_size()) {
                throw std::runtime_error(
                    "bufferSetString: string is too large"
                );
            }

            buffer.data.resize(value.size());

            if (!value.empty()) {
                std::memcpy(
                    buffer.data.data(),
                    value.data(),
                    value.size()
                );
            }

            buffer.position = 0;
            buffer.limit = value.size();

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "bufferPut",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "bufferPut"
            );

            BufferState& buffer =
                getBuffer(
                    arguments,
                    0,
                    "bufferPut"
                );

            const std::int8_t value =
                getByteValue(
                    arguments,
                    1,
                    "bufferPut"
                );

            if (buffer.position >= buffer.limit) {
                throw std::runtime_error(
                    "bufferPut: buffer overflow"
                );
            }

            buffer.data[buffer.position] = value;
            ++buffer.position;

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "bufferGet",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "bufferGet"
            );

            BufferState& buffer =
                getBuffer(
                    arguments,
                    0,
                    "bufferGet"
                );

            if (buffer.position >= buffer.limit) {
                throw std::runtime_error(
                    "bufferGet: buffer underflow"
                );
            }

            const std::int8_t value =
                buffer.data[buffer.position];

            ++buffer.position;

            return value;
        }
    );

    runtime.registerFunction(
        "bufferPutAt",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                3,
                "bufferPutAt"
            );

            BufferState& buffer =
                getBuffer(
                    arguments,
                    0,
                    "bufferPutAt"
                );

            const std::size_t index =
                getNonNegativeSize(
                    arguments,
                    1,
                    "bufferPutAt"
                );

            const std::int8_t value =
                getByteValue(
                    arguments,
                    2,
                    "bufferPutAt"
                );

            checkReadableOrWritableIndex(
                buffer,
                index,
                "bufferPutAt"
            );

            buffer.data[index] = value;

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "bufferGetAt",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "bufferGetAt"
            );

            BufferState& buffer =
                getBuffer(
                    arguments,
                    0,
                    "bufferGetAt"
                );

            const std::size_t index =
                getNonNegativeSize(
                    arguments,
                    1,
                    "bufferGetAt"
                );

            checkReadableOrWritableIndex(
                buffer,
                index,
                "bufferGetAt"
            );

            return buffer.data[index];
        }
    );
}