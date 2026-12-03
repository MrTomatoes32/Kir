#include "runtime.hpp"
#include "path.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;

struct BufferedStreamState {
    fs::path path;
    std::fstream stream;
    std::mutex mutex;

    bool readable = false;
    bool writable = false;
    bool eof = false;
    bool lastRead = false;
    bool lastWrite = false;

    std::size_t bufferSize = 0;

    std::string readBuffer;
    std::size_t readPosition = 0;

    std::string writeBuffer;
};

std::mutex bufferedStreamsMutex;

std::unordered_map<
    std::int64_t,
    std::shared_ptr<BufferedStreamState>
> bufferedStreams;

std::int64_t nextBufferedStreamHandle = 1;

void checkBufferedArgumentCount(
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

std::int64_t getBufferedSize(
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

    if (value->value < 0) {
        throw std::runtime_error(
            std::string(functionName) +
            " does not accept negative sizes"
        );
    }

    return value->value;
}

const std::string& getBufferedString(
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

std::shared_ptr<BufferedStreamState> getBufferedStream(
    std::int64_t handle,
    const char* functionName
) {
    if (handle <= 0) {
        throw std::runtime_error(
            std::string(functionName) +
            " received an invalid stream handle"
        );
    }

    std::lock_guard<std::mutex> lock(bufferedStreamsMutex);

    const auto iterator =
        bufferedStreams.find(handle);

    if (iterator == bufferedStreams.end()) {
        throw std::runtime_error(
            std::string(functionName) +
            " received an unknown or closed stream"
        );
    }

    return iterator->second;
}

void flushWriteBuffer(
    BufferedStreamState& state,
    const char* functionName
) {
    if (!state.stream.is_open()) {
        throw std::runtime_error(
            std::string(functionName) +
            " received a closed stream"
        );
    }

    if (!state.writable) {
        throw std::runtime_error(
            std::string(functionName) +
            " stream is not writable"
        );
    }

    if (!state.writeBuffer.empty()) {
        state.stream.write(
            state.writeBuffer.data(),
            static_cast<std::streamsize>(
                state.writeBuffer.size()
            )
        );

        if (!state.stream) {
            throw std::runtime_error(
                "cannot write buffered stream data"
            );
        }

        state.writeBuffer.clear();
    }

    state.stream.flush();

    if (!state.stream) {
        throw std::runtime_error(
            "cannot flush buffered stream"
        );
    }

    state.lastWrite = true;
    state.lastRead = false;
    state.eof = false;
}

void prepareBufferedRead(
    BufferedStreamState& state,
    const char* functionName
) {
    if (!state.stream.is_open()) {
        throw std::runtime_error(
            std::string(functionName) +
            " received a closed stream"
        );
    }

    if (!state.readable) {
        throw std::runtime_error(
            std::string(functionName) +
            " stream is not readable"
        );
    }

    if (state.lastWrite) {
        flushWriteBuffer(state, functionName);

        const std::streampos position =
            state.stream.tellp();

        if (position == std::streampos(-1)) {
            throw std::runtime_error(
                "cannot determine buffered stream position"
            );
        }

        state.stream.seekg(position);

        if (!state.stream) {
            throw std::runtime_error(
                "cannot synchronize buffered stream for reading"
            );
        }

        state.readBuffer.clear();
        state.readPosition = 0;
    } else {
        state.stream.clear();
    }

    state.lastWrite = false;
}

void prepareBufferedWrite(
    BufferedStreamState& state,
    const char* functionName
) {
    if (!state.stream.is_open()) {
        throw std::runtime_error(
            std::string(functionName) +
            " received a closed stream"
        );
    }

    if (!state.writable) {
        throw std::runtime_error(
            std::string(functionName) +
            " stream is not writable"
        );
    }

    if (state.lastRead) {
        state.stream.clear();

        const std::streampos streamPosition =
            state.stream.tellg();

        if (streamPosition == std::streampos(-1)) {
            throw std::runtime_error(
                "cannot determine buffered stream position"
            );
        }

        const std::size_t remaining =
            state.readBuffer.size() - state.readPosition;

        const std::streamoff logicalPosition =
            static_cast<std::streamoff>(streamPosition) -
            static_cast<std::streamoff>(remaining);

        if (logicalPosition < 0) {
            throw std::runtime_error(
                "invalid buffered stream position"
            );
        }

        state.stream.seekp(
            logicalPosition,
            std::ios::beg
        );

        if (!state.stream) {
            throw std::runtime_error(
                "cannot synchronize buffered stream for writing"
            );
        }

        state.readBuffer.clear();
        state.readPosition = 0;
    } else {
        state.stream.clear();
    }

    state.lastRead = false;
    state.eof = false;
}

bool fillReadBuffer(
    BufferedStreamState& state,
    const char* functionName
) {
    prepareBufferedRead(state, functionName);

    if (state.readPosition < state.readBuffer.size()) {
        return true;
    }

    state.readBuffer.assign(
        state.bufferSize,
        '\0'
    );

    state.stream.read(
        state.readBuffer.data(),
        static_cast<std::streamsize>(
            state.readBuffer.size()
        )
    );

    const std::streamsize readCount =
        state.stream.gcount();

    if (state.stream.bad()) {
        throw std::runtime_error(
            "error while reading buffered stream"
        );
    }

    state.readBuffer.resize(
        static_cast<std::size_t>(readCount)
    );

    state.readPosition = 0;
    state.eof = state.stream.eof();
    state.lastRead = true;
    state.lastWrite = false;

    return !state.readBuffer.empty();
}

std::string readBufferedData(
    BufferedStreamState& state,
    std::size_t count,
    const char* functionName
) {
    prepareBufferedRead(state, functionName);

    std::string result;
    result.reserve(count);

    while (result.size() < count) {
        if (
            state.readPosition >=
            state.readBuffer.size()
        ) {
            if (!fillReadBuffer(state, functionName)) {
                break;
            }
        }

        const std::size_t available =
            state.readBuffer.size() -
            state.readPosition;

        const std::size_t requested =
            count - result.size();

        const std::size_t amount =
            available < requested
                ? available
                : requested;

        result.append(
            state.readBuffer.data() + state.readPosition,
            amount
        );

        state.readPosition += amount;
    }

    return result;
}

KirSize makeBufferedSize(std::uint64_t value) {
    if (
        value >
        static_cast<std::uint64_t>(
            std::numeric_limits<std::int64_t>::max()
        )
    ) {
        throw std::runtime_error(
            "buffered stream position exceeds Kir size range"
        );
    }

    return KirSize{
        static_cast<std::int64_t>(value)
    };
}

}

void registerRuntimeBufferedStream(Runtime& runtime) {
    runtime.registerFunction(
        "bufferedStreamOpen",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkBufferedArgumentCount(
                arguments,
                3,
                "bufferedStreamOpen"
            );

            const auto& path =
                getBufferedString(
                    arguments,
                    0,
                    "bufferedStreamOpen"
                );

            const auto& mode =
                getBufferedString(
                    arguments,
                    1,
                    "bufferedStreamOpen"
                );

            const std::int64_t rawBufferSize =
                getBufferedSize(
                    arguments,
                    2,
                    "bufferedStreamOpen"
                );

            if (rawBufferSize == 0) {
                throw std::runtime_error(
                    "bufferedStreamOpen buffer size must be greater than zero"
                );
            }

            if (
                static_cast<std::uint64_t>(rawBufferSize) >
                static_cast<std::uint64_t>(
                    std::numeric_limits<std::streamsize>::max()
                )
            ) {
                throw std::runtime_error(
                    "buffer size exceeds stream limit"
                );
            }

            auto state =
                std::make_shared<BufferedStreamState>();

            state->path = KirPath::fromUtf8(path);
            state->bufferSize =
                static_cast<std::size_t>(rawBufferSize);

            std::ios::openmode flags =
                std::ios::binary;

            if (mode == "r") {
                flags |= std::ios::in;
                state->readable = true;
            } else if (mode == "w") {
                flags |= std::ios::out | std::ios::trunc;
                state->writable = true;
            } else if (mode == "a") {
                flags |= std::ios::out | std::ios::app;
                state->writable = true;
            } else if (mode == "rw") {
                flags |= std::ios::in | std::ios::out;
                state->readable = true;
                state->writable = true;
            } else if (mode == "w+") {
                flags |=
                    std::ios::in |
                    std::ios::out |
                    std::ios::trunc;

                state->readable = true;
                state->writable = true;
            } else if (mode == "a+") {
                flags |=
                    std::ios::in |
                    std::ios::out |
                    std::ios::app;

                state->readable = true;
                state->writable = true;
            } else {
                throw std::runtime_error(
                    "unsupported buffered stream mode: " + mode
                );
            }

            state->stream.open(
                state->path,
                flags
            );

            if (!state->stream.is_open()) {
                throw std::runtime_error(
                    "cannot open buffered file stream"
                );
            }

            state->readBuffer.reserve(
                state->bufferSize
            );

            state->writeBuffer.reserve(
                state->bufferSize
            );

            std::lock_guard<std::mutex> lock(
                bufferedStreamsMutex
            );

            if (
                nextBufferedStreamHandle <= 0 ||
                nextBufferedStreamHandle ==
                    std::numeric_limits<std::int64_t>::max()
            ) {
                throw std::runtime_error(
                    "buffered stream handle limit exceeded"
                );
            }

            const std::int64_t handle =
                nextBufferedStreamHandle++;

            const auto [iterator, inserted] =
                bufferedStreams.emplace(
                    handle,
                    std::move(state)
                );

            if (!inserted) {
                throw std::runtime_error(
                    "failed to allocate buffered stream handle"
                );
            }

            return KirSize{handle};
        }
    );

    runtime.registerFunction(
        "bufferedStreamIsOpen",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkBufferedArgumentCount(
                arguments,
                1,
                "bufferedStreamIsOpen"
            );

            const std::int64_t handle =
                getBufferedSize(
                    arguments,
                    0,
                    "bufferedStreamIsOpen"
                );

            if (handle == 0) {
                return false;
            }

            const auto state =
                getBufferedStream(
                    handle,
                    "bufferedStreamIsOpen"
                );

            std::lock_guard<std::mutex> lock(
                state->mutex
            );

            return state->stream.is_open();
        }
    );

    runtime.registerFunction(
        "bufferedStreamRead",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkBufferedArgumentCount(
                arguments,
                2,
                "bufferedStreamRead"
            );

            const std::int64_t handle =
                getBufferedSize(
                    arguments,
                    0,
                    "bufferedStreamRead"
                );

            const std::int64_t count =
                getBufferedSize(
                    arguments,
                    1,
                    "bufferedStreamRead"
                );

            if (
                static_cast<std::uint64_t>(count) >
                static_cast<std::uint64_t>(
                    std::numeric_limits<std::size_t>::max()
                )
            ) {
                throw std::runtime_error(
                    "read size exceeds platform limit"
                );
            }

            const auto state =
                getBufferedStream(
                    handle,
                    "bufferedStreamRead"
                );

            std::lock_guard<std::mutex> lock(
                state->mutex
            );

            return readBufferedData(
                *state,
                static_cast<std::size_t>(count),
                "bufferedStreamRead"
            );
        }
    );

    runtime.registerFunction(
        "bufferedStreamReadLine",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkBufferedArgumentCount(
                arguments,
                1,
                "bufferedStreamReadLine"
            );

            const std::int64_t handle =
                getBufferedSize(
                    arguments,
                    0,
                    "bufferedStreamReadLine"
                );

            const auto state =
                getBufferedStream(
                    handle,
                    "bufferedStreamReadLine"
                );

            std::lock_guard<std::mutex> lock(
                state->mutex
            );

            std::string result;

            while (true) {
                const std::string character =
                    readBufferedData(
                        *state,
                        1,
                        "bufferedStreamReadLine"
                    );

                if (character.empty()) {
                    break;
                }

                if (character[0] == '\n') {
                    break;
                }

                result.push_back(character[0]);
            }

            return result;
        }
    );

    runtime.registerFunction(
        "bufferedStreamReadAll",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkBufferedArgumentCount(
                arguments,
                1,
                "bufferedStreamReadAll"
            );

            const std::int64_t handle =
                getBufferedSize(
                    arguments,
                    0,
                    "bufferedStreamReadAll"
                );

            const auto state =
                getBufferedStream(
                    handle,
                    "bufferedStreamReadAll"
                );

            std::lock_guard<std::mutex> lock(
                state->mutex
            );

            std::string result;

            while (true) {
                const std::string chunk =
                    readBufferedData(
                        *state,
                        state->bufferSize,
                        "bufferedStreamReadAll"
                    );

                if (chunk.empty()) {
                    break;
                }

                result.append(chunk);
            }

            return result;
        }
    );

    runtime.registerFunction(
        "bufferedStreamWrite",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkBufferedArgumentCount(
                arguments,
                2,
                "bufferedStreamWrite"
            );

            const std::int64_t handle =
                getBufferedSize(
                    arguments,
                    0,
                    "bufferedStreamWrite"
                );

            const auto& content =
                getBufferedString(
                    arguments,
                    1,
                    "bufferedStreamWrite"
                );

            const auto state =
                getBufferedStream(
                    handle,
                    "bufferedStreamWrite"
                );

            std::lock_guard<std::mutex> lock(
                state->mutex
            );

            prepareBufferedWrite(
                *state,
                "bufferedStreamWrite"
            );

            std::size_t offset = 0;

            while (offset < content.size()) {
                const std::size_t available =
                    state->bufferSize -
                    state->writeBuffer.size();

                const std::size_t remaining =
                    content.size() - offset;

                const std::size_t amount =
                    available < remaining
                        ? available
                        : remaining;

                state->writeBuffer.append(
                    content.data() + offset,
                    amount
                );

                offset += amount;

                if (
                    state->writeBuffer.size() ==
                    state->bufferSize
                ) {
                    flushWriteBuffer(
                        *state,
                        "bufferedStreamWrite"
                    );
                }
            }

            state->lastWrite = true;
            state->lastRead = false;
            state->eof = false;

            return true;
        }
    );

    runtime.registerFunction(
        "bufferedStreamSeek",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkBufferedArgumentCount(
                arguments,
                2,
                "bufferedStreamSeek"
            );

            const std::int64_t handle =
                getBufferedSize(
                    arguments,
                    0,
                    "bufferedStreamSeek"
                );

            const std::int64_t position =
                getBufferedSize(
                    arguments,
                    1,
                    "bufferedStreamSeek"
                );

            if (
                static_cast<std::uint64_t>(position) >
                static_cast<std::uint64_t>(
                    std::numeric_limits<std::streamoff>::max()
                )
            ) {
                throw std::runtime_error(
                    "seek position exceeds stream limit"
                );
            }

            const auto state =
                getBufferedStream(
                    handle,
                    "bufferedStreamSeek"
                );

            std::lock_guard<std::mutex> lock(
                state->mutex
            );

            if (!state->stream.is_open()) {
                throw std::runtime_error(
                    "buffered stream is closed"
                );
            }

            if (state->lastWrite) {
                flushWriteBuffer(
                    *state,
                    "bufferedStreamSeek"
                );
            }

            state->stream.clear();

            const std::streamoff offset =
                static_cast<std::streamoff>(position);

            if (state->readable) {
                state->stream.seekg(
                    offset,
                    std::ios::beg
                );

                if (!state->stream) {
                    throw std::runtime_error(
                        "cannot seek buffered stream for reading"
                    );
                }
            }

            if (state->writable) {
                state->stream.seekp(
                    offset,
                    std::ios::beg
                );

                if (!state->stream) {
                    throw std::runtime_error(
                        "cannot seek buffered stream for writing"
                    );
                }
            }

            state->readBuffer.clear();
            state->readPosition = 0;
            state->writeBuffer.clear();

            state->eof = false;
            state->lastRead = false;
            state->lastWrite = false;

            return true;
        }
    );

    runtime.registerFunction(
        "bufferedStreamTell",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkBufferedArgumentCount(
                arguments,
                1,
                "bufferedStreamTell"
            );

            const std::int64_t handle =
                getBufferedSize(
                    arguments,
                    0,
                    "bufferedStreamTell"
                );

            const auto state =
                getBufferedStream(
                    handle,
                    "bufferedStreamTell"
                );

            std::lock_guard<std::mutex> lock(
                state->mutex
            );

            if (!state->stream.is_open()) {
                throw std::runtime_error(
                    "buffered stream is closed"
                );
            }

            state->stream.clear();

            std::streampos position =
                std::streampos(-1);

            if (state->lastWrite) {
                position = state->stream.tellp();

                if (position != std::streampos(-1)) {
                    position += static_cast<std::streamoff>(
                        state->writeBuffer.size()
                    );
                }
            } else if (state->lastRead) {
                position = state->stream.tellg();

                if (position != std::streampos(-1)) {
                    position -= static_cast<std::streamoff>(
                        state->readBuffer.size() -
                        state->readPosition
                    );
                }
            } else {
                position = state->readable
                    ? state->stream.tellg()
                    : state->stream.tellp();
            }

            if (position == std::streampos(-1)) {
                throw std::runtime_error(
                    "cannot determine buffered stream position"
                );
            }

            const std::streamoff offset = position;

            if (offset < 0) {
                throw std::runtime_error(
                    "invalid buffered stream position"
                );
            }

            return makeBufferedSize(
                static_cast<std::uint64_t>(offset)
            );
        }
    );

    runtime.registerFunction(
        "bufferedStreamSize",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkBufferedArgumentCount(
                arguments,
                1,
                "bufferedStreamSize"
            );

            const std::int64_t handle =
                getBufferedSize(
                    arguments,
                    0,
                    "bufferedStreamSize"
                );

            const auto state =
                getBufferedStream(
                    handle,
                    "bufferedStreamSize"
                );

            std::lock_guard<std::mutex> lock(
                state->mutex
            );

            if (!state->stream.is_open()) {
                throw std::runtime_error(
                    "buffered stream is closed"
                );
            }

            if (state->writable) {
                flushWriteBuffer(
                    *state,
                    "bufferedStreamSize"
                );
            }

            const std::uintmax_t value =
                fs::file_size(state->path);

            if (
                value >
                static_cast<std::uintmax_t>(
                    std::numeric_limits<std::int64_t>::max()
                )
            ) {
                throw std::runtime_error(
                    "file size exceeds Kir size range"
                );
            }

            return KirSize{
                static_cast<std::int64_t>(value)
            };
        }
    );

    runtime.registerFunction(
        "bufferedStreamEof",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkBufferedArgumentCount(
                arguments,
                1,
                "bufferedStreamEof"
            );

            const std::int64_t handle =
                getBufferedSize(
                    arguments,
                    0,
                    "bufferedStreamEof"
                );

            const auto state =
                getBufferedStream(
                    handle,
                    "bufferedStreamEof"
                );

            std::lock_guard<std::mutex> lock(
                state->mutex
            );

            if (!state->stream.is_open()) {
                throw std::runtime_error(
                    "buffered stream is closed"
                );
            }

            return state->eof &&
                state->readPosition >= state->readBuffer.size();
        }
    );

    runtime.registerFunction(
        "bufferedStreamFlush",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkBufferedArgumentCount(
                arguments,
                1,
                "bufferedStreamFlush"
            );

            const std::int64_t handle =
                getBufferedSize(
                    arguments,
                    0,
                    "bufferedStreamFlush"
                );

            const auto state =
                getBufferedStream(
                    handle,
                    "bufferedStreamFlush"
                );

            std::lock_guard<std::mutex> lock(
                state->mutex
            );

            flushWriteBuffer(
                *state,
                "bufferedStreamFlush"
            );

            return true;
        }
    );

    runtime.registerFunction(
        "bufferedStreamClose",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkBufferedArgumentCount(
                arguments,
                1,
                "bufferedStreamClose"
            );

            const std::int64_t handle =
                getBufferedSize(
                    arguments,
                    0,
                    "bufferedStreamClose"
                );

            const auto state =
                getBufferedStream(
                    handle,
                    "bufferedStreamClose"
                );

            std::lock_guard<std::mutex> streamLock(
                state->mutex
            );

            if (state->writable) {
                flushWriteBuffer(
                    *state,
                    "bufferedStreamClose"
                );
            }

            state->stream.clear();
            state->stream.close();

            if (state->stream.fail()) {
                throw std::runtime_error(
                    "error while closing buffered stream"
                );
            }

            {
                std::lock_guard<std::mutex> lock(
                    bufferedStreamsMutex
                );

                bufferedStreams.erase(handle);
            }

            return NullValue{};
        }
    );
}