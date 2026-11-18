#include "runtime.hpp"

#include <cstdint>
#include <iostream>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::mutex outputMutex;

thread_local std::string outputBuffer;

void flushOutputBuffer() {
    if (outputBuffer.empty()) {
        return;
    }

    std::lock_guard<std::mutex> lock(outputMutex);

    std::cout.write(
        outputBuffer.data(),
        static_cast<std::streamsize>(outputBuffer.size())
    );

    std::cout.flush();

    outputBuffer.clear();
}

template<typename T>
void appendFormatted(const T& value) {
    std::ostringstream stream;
    stream << value;
    outputBuffer += stream.str();
}

template<typename T, typename Formatter>
void registerWriter(
    Runtime& runtime,
    const char* functionName,
    const char* expectedType,
    Formatter formatter
) {
    runtime.registerFunction(
        functionName,
        [functionName, expectedType, formatter](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            if (arguments.size() != 1) {
                throw std::runtime_error(
                    std::string(functionName) +
                    " expects 1 argument"
                );
            }

            const T* value =
                std::get_if<T>(&arguments[0]);

            if (value == nullptr) {
                throw std::runtime_error(
                    std::string(functionName) +
                    " expects " +
                    expectedType
                );
            }

            formatter(*value);

            return NullValue{};
        }
    );
}

void registerFlush(Runtime& runtime) {
    runtime.registerFunction(
        "writeLine",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            if (!arguments.empty()) {
                throw std::runtime_error(
                    "writeLine expects 0 arguments"
                );
            }

            outputBuffer.push_back('\n');
            flushOutputBuffer();

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "writeFlush",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            if (!arguments.empty()) {
                throw std::runtime_error(
                    "writeFlush expects 0 arguments"
                );
            }

            flushOutputBuffer();

            return NullValue{};
        }
    );
}

}

void registerRuntimeWriteOut(Runtime& runtime) {

    registerWriter<char32_t>(
        runtime,
        "writeChar",
        "char",
        [](char32_t value) {
            outputBuffer.push_back(
                static_cast<char>(value)
            );
        }
    );

    registerWriter<std::string>(
        runtime,
        "writeString",
        "string",
        [](const std::string& value) {
            outputBuffer += value;
        }
    );

    registerWriter<std::int32_t>(
        runtime,
        "writeInt",
        "int",
        [](std::int32_t value) {
            appendFormatted(value);
        }
    );

    registerWriter<std::uint32_t>(
        runtime,
        "writeUInt",
        "uint",
        [](std::uint32_t value) {
            appendFormatted(value);
        }
    );

    registerWriter<std::int64_t>(
        runtime,
        "writeLong",
        "long",
        [](std::int64_t value) {
            appendFormatted(value);
        }
    );

    registerWriter<std::uint64_t>(
        runtime,
        "writeULong",
        "ulong",
        [](std::uint64_t value) {
            appendFormatted(value);
        }
    );

    registerWriter<KirSize>(
        runtime,
        "writeSize",
        "size",
        [](const KirSize& value) {
            appendFormatted(value.value);
        }
    );

    registerWriter<KirUSize>(
        runtime,
        "writeUSize",
        "usize",
        [](const KirUSize& value) {
            appendFormatted(value.value);
        }
    );

    registerWriter<double>(
        runtime,
        "writeFloat",
        "float",
        [](double value) {
            appendFormatted(value);
        }
    );

    registerWriter<bool>(
        runtime,
        "writeBool",
        "bool",
        [](bool value) {
            outputBuffer += value ? "true" : "false";
        }
    );

    registerWriter<std::int8_t>(
        runtime,
        "writeByte",
        "byte",
        [](std::int8_t value) {
            appendFormatted(static_cast<int>(value));
        }
    );

    registerWriter<std::uint8_t>(
        runtime,
        "writeUByte",
        "ubyte",
        [](std::uint8_t value) {
            appendFormatted(
                static_cast<unsigned int>(value)
            );
        }
    );

    registerWriter<std::int16_t>(
        runtime,
        "writeShort",
        "short",
        [](std::int16_t value) {
            appendFormatted(static_cast<int>(value));
        }
    );

    registerWriter<std::uint16_t>(
        runtime,
        "writeUShort",
        "ushort",
        [](std::uint16_t value) {
            appendFormatted(
                static_cast<unsigned int>(value)
            );
        }
    );

    registerFlush(runtime);
}