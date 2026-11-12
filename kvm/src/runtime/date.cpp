#include "runtime.hpp"

#include <chrono>
#include <cstdint>
#include <ctime>
#include <iomanip>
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

std::tm getLocalDate() {
    const std::time_t current =
        std::chrono::system_clock::to_time_t(
            std::chrono::system_clock::now()
        );

    std::tm result{};

#ifdef _WIN32
    if (localtime_s(&result, &current) != 0) {
        throw std::runtime_error(
            "Failed to get local date"
        );
    }
#else
    if (localtime_r(&current, &result) == nullptr) {
        throw std::runtime_error(
            "Failed to get local date"
        );
    }
#endif

    return result;
}

void checkYear(
    std::int32_t year,
    const char* functionName
) {
    if (year < 1 || year > 9999) {
        throw std::runtime_error(
            std::string(functionName) +
            " year must be between 1 and 9999"
        );
    }
}

bool isLeapYearValue(std::int32_t year) {
    return year % 4 == 0 &&
           (year % 100 != 0 || year % 400 == 0);
}

std::int32_t getDaysInMonthUnchecked(
    std::int32_t year,
    std::int32_t month
) {
    switch (month) {
        case 1:
        case 3:
        case 5:
        case 7:
        case 8:
        case 10:
        case 12:
            return 31;

        case 4:
        case 6:
        case 9:
        case 11:
            return 30;

        case 2:
            return isLeapYearValue(year) ? 29 : 28;

        default:
            return 0;
    }
}

std::int32_t getCurrentYear() {
    return static_cast<std::int32_t>(
        getLocalDate().tm_year + 1900
    );
}

std::int32_t getCurrentMonth() {
    return static_cast<std::int32_t>(
        getLocalDate().tm_mon + 1
    );
}

std::int32_t getCurrentDay() {
    return static_cast<std::int32_t>(
        getLocalDate().tm_mday
    );
}

std::int32_t getCurrentDayOfWeek() {
    const std::int32_t day =
        static_cast<std::int32_t>(
            getLocalDate().tm_wday
        );

    return day == 0 ? 7 : day;
}

std::int32_t getCurrentDayOfYear() {
    return static_cast<std::int32_t>(
        getLocalDate().tm_yday + 1
    );
}

std::string getCurrentDate() {
    const std::tm current = getLocalDate();

    const std::int32_t year =
        static_cast<std::int32_t>(
            current.tm_year + 1900
        );

    const std::int32_t month =
        static_cast<std::int32_t>(
            current.tm_mon + 1
        );

    const std::int32_t day =
        static_cast<std::int32_t>(
            current.tm_mday
        );

    std::ostringstream output;

    output
        << std::setfill('0')
        << std::setw(4) << year
        << '-'
        << std::setw(2) << month
        << '-'
        << std::setw(2) << day;

    return output.str();
}

std::int32_t getDaysInMonth(
    std::int32_t year,
    std::int32_t month
) {
    checkYear(year, "dateDaysInMonth");

    if (month < 1 || month > 12) {
        throw std::runtime_error(
            "dateDaysInMonth expects a month between 1 and 12"
        );
    }

    return getDaysInMonthUnchecked(year, month);
}

bool isValidDate(
    std::int32_t year,
    std::int32_t month,
    std::int32_t day
) {
    if (
        year < 1 ||
        year > 9999 ||
        month < 1 ||
        month > 12
    ) {
        return false;
    }

    return day >= 1 &&
           day <= getDaysInMonthUnchecked(year, month);
}

std::int32_t calculateDayOfWeek(
    std::int32_t year,
    std::int32_t month,
    std::int32_t day
) {
    std::int32_t adjustedYear = year;
    std::int32_t adjustedMonth = month;

    if (adjustedMonth < 3) {
        adjustedMonth += 12;
        adjustedYear--;
    }

    const std::int32_t century =
        adjustedYear / 100;

    const std::int32_t yearOfCentury =
        adjustedYear % 100;

    const std::int32_t zellerDay =
        (
            day +
            (13 * (adjustedMonth + 1)) / 5 +
            yearOfCentury +
            yearOfCentury / 4 +
            century / 4 +
            5 * century
        ) % 7;

    return (zellerDay + 5) % 7 + 1;
}

std::string getStringArgument(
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
            " expects a string argument"
        );
    }

    return *value;
}

std::string formatDateValue(
    std::int32_t year,
    std::int32_t month,
    std::int32_t day,
    const std::string& format
) {
    if (!isValidDate(year, month, day)) {
        throw std::runtime_error(
            "dateFormat expects a valid date"
        );
    }

    std::ostringstream yearOutput;
    yearOutput
        << std::setfill('0')
        << std::setw(4)
        << year;

    std::ostringstream monthOutput;
    monthOutput
        << std::setfill('0')
        << std::setw(2)
        << month;

    std::ostringstream dayOutput;
    dayOutput
        << std::setfill('0')
        << std::setw(2)
        << day;

    const std::string yearText = yearOutput.str();
    const std::string monthText = monthOutput.str();
    const std::string dayText = dayOutput.str();

    std::string result;
    result.reserve(format.size() + 8);

    for (std::size_t i = 0; i < format.size();) {
        if (format.compare(i, 4, "YYYY") == 0) {
            result += yearText;
            i += 4;
        } else if (format.compare(i, 2, "MM") == 0) {
            result += monthText;
            i += 2;
        } else if (format.compare(i, 2, "DD") == 0) {
            result += dayText;
            i += 2;
        } else if (format.compare(i, 1, "M") == 0) {
            result += std::to_string(month);
            i += 1;
        } else if (format.compare(i, 1, "D") == 0) {
            result += std::to_string(day);
            i += 1;
        } else {
            result += format[i];
            i++;
        }
    }

    return result;
}

}

void registerRuntimeDate(Runtime& runtime) {
    runtime.registerFunction(
        "dateCurrentYear",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "dateCurrentYear"
            );

            return getCurrentYear();
        }
    );

    runtime.registerFunction(
        "dateCurrentMonth",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "dateCurrentMonth"
            );

            return getCurrentMonth();
        }
    );

    runtime.registerFunction(
        "dateCurrentDay",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "dateCurrentDay"
            );

            return getCurrentDay();
        }
    );

    runtime.registerFunction(
        "dateCurrentDayOfWeek",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "dateCurrentDayOfWeek"
            );

            return getCurrentDayOfWeek();
        }
    );

    runtime.registerFunction(
        "dateCurrentDayOfYear",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "dateCurrentDayOfYear"
            );

            return getCurrentDayOfYear();
        }
    );

    runtime.registerFunction(
        "dateCurrentDate",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "dateCurrentDate"
            );

            return getCurrentDate();
        }
    );

    runtime.registerFunction(
        "dateIsLeapYear",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "dateIsLeapYear"
            );

            const std::int32_t year =
                getIntArgument(
                    arguments,
                    0,
                    "dateIsLeapYear"
                );

            checkYear(year, "dateIsLeapYear");

            return isLeapYearValue(year);
        }
    );

    runtime.registerFunction(
        "dateDaysInMonth",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "dateDaysInMonth"
            );

            const std::int32_t year =
                getIntArgument(
                    arguments,
                    0,
                    "dateDaysInMonth"
                );

            const std::int32_t month =
                getIntArgument(
                    arguments,
                    1,
                    "dateDaysInMonth"
                );

            return getDaysInMonth(year, month);
        }
    );

    runtime.registerFunction(
        "dateIsValid",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                3,
                "dateIsValid"
            );

            const std::int32_t year =
                getIntArgument(
                    arguments,
                    0,
                    "dateIsValid"
                );

            const std::int32_t month =
                getIntArgument(
                    arguments,
                    1,
                    "dateIsValid"
                );

            const std::int32_t day =
                getIntArgument(
                    arguments,
                    2,
                    "dateIsValid"
                );

            return isValidDate(year, month, day);
        }
    );


    runtime.registerFunction(
        "dateDayOfWeek",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                3,
                "dateDayOfWeek"
            );

            const std::int32_t year =
                getIntArgument(
                    arguments,
                    0,
                    "dateDayOfWeek"
                );

            const std::int32_t month =
                getIntArgument(
                    arguments,
                    1,
                    "dateDayOfWeek"
                );

            const std::int32_t day =
                getIntArgument(
                    arguments,
                    2,
                    "dateDayOfWeek"
                );

            if (!isValidDate(year, month, day)) {
                throw std::runtime_error(
                    "dateDayOfWeek expects a valid date"
                );
            }

            return calculateDayOfWeek(
                year,
                month,
                day
            );
        }
    );

    runtime.registerFunction(
        "dateFormat",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                4,
                "dateFormat"
            );

            const std::int32_t year =
                getIntArgument(
                    arguments,
                    0,
                    "dateFormat"
                );

            const std::int32_t month =
                getIntArgument(
                    arguments,
                    1,
                    "dateFormat"
                );

            const std::int32_t day =
                getIntArgument(
                    arguments,
                    2,
                    "dateFormat"
                );

            const std::string format =
                getStringArgument(
                    arguments,
                    3,
                    "dateFormat"
                );

            return formatDateValue(
                year,
                month,
                day,
                format
            );
        }
    );
}