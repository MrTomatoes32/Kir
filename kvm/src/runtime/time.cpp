#include "runtime.hpp"

#include <chrono>
#include <cstdint>
#include <ctime>
#include <iomanip>
#include <limits>
#include <sstream>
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
            " argument(s)"
        );
    }
}

std::int64_t getLongArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<std::int64_t>(
            &arguments.at(index)
        );

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a long argument"
        );
    }

    return *value;
}

std::int64_t getCurrentTimeMillis() {
    const auto duration =
        std::chrono::system_clock::now()
            .time_since_epoch();

    return static_cast<std::int64_t>(
        std::chrono::duration_cast<
            std::chrono::milliseconds
        >(duration).count()
    );
}

std::int64_t getCurrentTimeSeconds() {
    const auto duration =
        std::chrono::system_clock::now()
            .time_since_epoch();

    return static_cast<std::int64_t>(
        std::chrono::duration_cast<
            std::chrono::seconds
        >(duration).count()
    );
}

std::int64_t getMonotonicTimeNanos() {
    const auto duration =
        std::chrono::steady_clock::now()
            .time_since_epoch();

    return static_cast<std::int64_t>(
        std::chrono::duration_cast<
            std::chrono::nanoseconds
        >(duration).count()
    );
}

std::int64_t getElapsedNanos(
    std::int64_t startNanos
) {
    const std::int64_t currentNanos =
        getMonotonicTimeNanos();

    if (
        (startNanos < 0 &&
         currentNanos >
             std::numeric_limits<std::int64_t>::max() +
             startNanos) ||
        (startNanos > 0 &&
         currentNanos <
             std::numeric_limits<std::int64_t>::min() +
             startNanos)
    ) {
        throw std::runtime_error(
            "timeElapsedNanos result exceeds long range"
        );
    }

    return currentNanos - startNanos;
}

std::tm getLocalTime() {
    const std::time_t current =
        std::chrono::system_clock::to_time_t(
            std::chrono::system_clock::now()
        );

    std::tm result{};

#ifdef _WIN32
    if (localtime_s(&result, &current) != 0) {
        throw std::runtime_error(
            "Failed to convert local time"
        );
    }
#else
    if (localtime_r(&current, &result) == nullptr) {
        throw std::runtime_error(
            "Failed to convert local time"
        );
    }
#endif

    return result;
}

std::int32_t getCurrentHour() {
    return static_cast<std::int32_t>(getLocalTime().tm_hour);
}

std::int32_t getCurrentMinute() {
    return static_cast<std::int32_t>(getLocalTime().tm_min);
}

std::int32_t getCurrentSecond() {
    return static_cast<std::int32_t>(getLocalTime().tm_sec);
}

std::string getFormattedCurrentTime() {
    const std::tm current = getLocalTime();

    std::ostringstream output;

    output
        << std::setfill('0')
        << std::setw(2) << current.tm_hour
        << ':'
        << std::setw(2) << current.tm_min
        << ':'
        << std::setw(2) << current.tm_sec;

    return output.str();
}

}

void registerRuntimeTime(Runtime& runtime) {
    runtime.registerFunction(
        "timeCurrentTimeMillis",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "timeCurrentTimeMillis"
            );

            return getCurrentTimeMillis();
        }
    );

    runtime.registerFunction(
        "timeCurrentTimeSeconds",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "timeCurrentTimeSeconds"
            );

            return getCurrentTimeSeconds();
        }
    );

    runtime.registerFunction(
        "timeNanoTime",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "timeNanoTime"
            );

            return getMonotonicTimeNanos();
        }
    );

    runtime.registerFunction(
        "timeElapsedNanos",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "timeElapsedNanos"
            );

            const std::int64_t startNanos =
                getLongArgument(
                    arguments,
                    0,
                    "timeElapsedNanos"
                );

            return getElapsedNanos(startNanos);
        }
    );

    runtime.registerFunction(
        "timeCurrentHour",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "timeCurrentHour"
            );

            return getCurrentHour();
        }
    );

    runtime.registerFunction(
        "timeCurrentMinute",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "timeCurrentMinute"
            );

            return getCurrentMinute();
        }
    );

    runtime.registerFunction(
        "timeCurrentSecond",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "timeCurrentSecond"
            );

            return getCurrentSecond();
        }
    );

    runtime.registerFunction(
        "timeCurrentTime",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "timeCurrentTime"
            );

            return getFormattedCurrentTime();
        }
    );
}