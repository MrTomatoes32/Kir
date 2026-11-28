#include "runtime.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct Utf8CodePoint {
    char32_t value;
    std::size_t offset;
    std::size_t size;
};

bool isContinuation(unsigned char c) {
    return (c & 0xC0) == 0x80;
}

Utf8CodePoint decodeUtf8(
    const std::string& value,
    std::size_t offset
) {
    if (offset >= value.size()) {
        throw std::runtime_error(
            "Invalid UTF-8 string"
        );
    }

    const auto c0 =
        static_cast<unsigned char>(value[offset]);

    if (c0 <= 0x7F) {
        return {
            static_cast<char32_t>(c0),
            offset,
            1
        };
    }

    if (
        c0 >= 0xC2 &&
        c0 <= 0xDF
    ) {
        if (
            offset + 1 >= value.size() ||
            !isContinuation(
                static_cast<unsigned char>(
                    value[offset + 1]
                )
            )
        ) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        char32_t codePoint =
            static_cast<char32_t>(
                c0 & 0x1F
            ) << 6;

        codePoint |=
            static_cast<char32_t>(
                static_cast<unsigned char>(
                    value[offset + 1]
                ) & 0x3F
            );

        return {
            codePoint,
            offset,
            2
        };
    }

    if (
        c0 >= 0xE0 &&
        c0 <= 0xEF
    ) {
        if (offset + 2 >= value.size()) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        const auto c1 =
            static_cast<unsigned char>(
                value[offset + 1]
            );

        const auto c2 =
            static_cast<unsigned char>(
                value[offset + 2]
            );

        if (
            !isContinuation(c1) ||
            !isContinuation(c2)
        ) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        if (
            c0 == 0xE0 &&
            c1 < 0xA0
        ) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        if (
            c0 == 0xED &&
            c1 >= 0xA0
        ) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        char32_t codePoint =
            static_cast<char32_t>(
                c0 & 0x0F
            ) << 12;

        codePoint |=
            static_cast<char32_t>(
                c1 & 0x3F
            ) << 6;

        codePoint |=
            static_cast<char32_t>(
                c2 & 0x3F
            );

        return {
            codePoint,
            offset,
            3
        };
    }

    if (
        c0 >= 0xF0 &&
        c0 <= 0xF4
    ) {
        if (offset + 3 >= value.size()) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        const auto c1 =
            static_cast<unsigned char>(
                value[offset + 1]
            );

        const auto c2 =
            static_cast<unsigned char>(
                value[offset + 2]
            );

        const auto c3 =
            static_cast<unsigned char>(
                value[offset + 3]
            );

        if (
            !isContinuation(c1) ||
            !isContinuation(c2) ||
            !isContinuation(c3)
        ) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        if (
            c0 == 0xF0 &&
            c1 < 0x90
        ) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        if (
            c0 == 0xF4 &&
            c1 > 0x8F
        ) {
            throw std::runtime_error(
                "Invalid UTF-8 string"
            );
        }

        char32_t codePoint =
            static_cast<char32_t>(
                c0 & 0x07
            ) << 18;

        codePoint |=
            static_cast<char32_t>(
                c1 & 0x3F
            ) << 12;

        codePoint |=
            static_cast<char32_t>(
                c2 & 0x3F
            ) << 6;

        codePoint |=
            static_cast<char32_t>(
                c3 & 0x3F
            );

        return {
            codePoint,
            offset,
            4
        };
    }

    throw std::runtime_error(
        "Invalid UTF-8 string"
    );
}

std::vector<Utf8CodePoint> decodeAll(
    const std::string& value
) {
    std::vector<Utf8CodePoint> result;

    std::size_t offset = 0;

    while (offset < value.size()) {
        auto codePoint =
            decodeUtf8(value, offset);

        result.push_back(codePoint);
        offset += codePoint.size;
    }

    return result;
}

bool isControl(char32_t c) {
    return
        (c >= 0x0000 && c <= 0x001F) ||
        (c >= 0x007F && c <= 0x009F);
}

bool isExtend(char32_t c) {
    return
        (c >= 0x0300 && c <= 0x036F) ||
        (c >= 0x0483 && c <= 0x0489) ||
        (c >= 0x0591 && c <= 0x05BD) ||
        c == 0x05BF ||
        (c >= 0x05C1 && c <= 0x05C2) ||
        (c >= 0x05C4 && c <= 0x05C5) ||
        (c >= 0x0610 && c <= 0x061A) ||
        (c >= 0x064B && c <= 0x065F) ||
        c == 0x0670 ||
        (c >= 0x06D6 && c <= 0x06DC) ||
        (c >= 0x06DF && c <= 0x06E4) ||
        (c >= 0x06E7 && c <= 0x06E8) ||
        (c >= 0x06EA && c <= 0x06ED) ||
        (c >= 0x0711 && c <= 0x0711) ||
        (c >= 0x0730 && c <= 0x074A) ||
        (c >= 0x07A6 && c <= 0x07B0) ||
        (c >= 0x07EB && c <= 0x07F3) ||
        (c >= 0x0816 && c <= 0x0819) ||
        (c >= 0x081B && c <= 0x0823) ||
        (c >= 0x0825 && c <= 0x0827) ||
        (c >= 0x0829 && c <= 0x082D) ||
        (c >= 0x0859 && c <= 0x085F) ||
        (c >= 0x08D3 && c <= 0x0902) ||
        (c >= 0x093A && c <= 0x093C) ||
        (c >= 0x0941 && c <= 0x094D) ||
        (c >= 0x0951 && c <= 0x0957) ||
        (c >= 0x0962 && c <= 0x0963) ||
        (c >= 0x1AB0 && c <= 0x1AFF) ||
        (c >= 0x1DC0 && c <= 0x1DFF) ||
        (c >= 0x20D0 && c <= 0x20FF) ||
        (c >= 0xFE00 && c <= 0xFE0F) ||
        (c >= 0xFE20 && c <= 0xFE2F) ||
        (c >= 0xE0100 && c <= 0xE01EF) ||
        (c >= 0x1F3FB && c <= 0x1F3FF);
}

bool isSpacingMark(char32_t c) {
    return
        (c >= 0x0903 && c <= 0x093B) ||
        (c >= 0x093E && c <= 0x0940) ||
        (c >= 0x0949 && c <= 0x094C) ||
        (c >= 0x0982 && c <= 0x0983) ||
        (c >= 0x09BE && c <= 0x09C0) ||
        (c >= 0x0A03 && c <= 0x0A03) ||
        (c >= 0x0A3E && c <= 0x0A40) ||
        (c >= 0x0A83 && c <= 0x0A83) ||
        (c >= 0x0ABE && c <= 0x0AC0) ||
        (c >= 0x0B02 && c <= 0x0B03) ||
        (c >= 0x0B3E && c <= 0x0B40) ||
        (c >= 0x0B82 && c <= 0x0B82) ||
        (c >= 0x0BBE && c <= 0x0BC2) ||
        (c >= 0x0C01 && c <= 0x0C03) ||
        (c >= 0x0C41 && c <= 0x0C44) ||
        (c >= 0x0C82 && c <= 0x0C83) ||
        (c >= 0x0CBE && c <= 0x0CC4) ||
        (c >= 0x0D02 && c <= 0x0D03) ||
        (c >= 0x0D3E && c <= 0x0D40);
}

bool isPrepend(char32_t c) {
    return
        (c >= 0x0600 && c <= 0x0605) ||
        c == 0x06DD ||
        c == 0x070F ||
        c == 0x0890 ||
        c == 0x0891 ||
        (c >= 0x110BD && c <= 0x110BD) ||
        (c >= 0x111C2 && c <= 0x111C3);
}

bool isRegionalIndicator(char32_t c) {
    return
        c >= 0x1F1E6 &&
        c <= 0x1F1FF;
}

bool isExtendedPictographic(char32_t c) {
    return
        (c >= 0x1F000 && c <= 0x1FAFF) ||
        (c >= 0x2600 && c <= 0x27BF) ||
        (c >= 0x2300 && c <= 0x23FF) ||
        (c >= 0x2B00 && c <= 0x2BFF);
}

bool isHangulL(char32_t c) {
    return
        (c >= 0x1100 && c <= 0x115F) ||
        (c >= 0xA960 && c <= 0xA97C);
}

bool isHangulV(char32_t c) {
    return
        (c >= 0x1160 && c <= 0x11A7) ||
        (c >= 0xD7B0 && c <= 0xD7C6);
}

bool isHangulT(char32_t c) {
    return
        (c >= 0x11A8 && c <= 0x11FF) ||
        (c >= 0xD7CB && c <= 0xD7FB);
}

bool isHangulLV(char32_t c) {
    if (
        c < 0xAC00 ||
        c > 0xD7A3
    ) {
        return false;
    }

    return (
        (c - 0xAC00) % 28
    ) == 0;
}

bool isHangulLVT(char32_t c) {
    if (
        c < 0xAC00 ||
        c > 0xD7A3
    ) {
        return false;
    }

    return (
        (c - 0xAC00) % 28
    ) != 0;
}

bool shouldBreak(
    const std::vector<Utf8CodePoint>& codePoints,
    std::size_t index
) {
    const char32_t prev =
        codePoints[index - 1].value;

    const char32_t current =
        codePoints[index].value;

    if (
        prev == U'\r' &&
        current == U'\n'
    ) {
        return false;
    }

    if (
        isControl(prev) ||
        prev == U'\r' ||
        prev == U'\n'
    ) {
        return true;
    }

    if (
        isControl(current) ||
        current == U'\r' ||
        current == U'\n'
    ) {
        return true;
    }

    if (
        isHangulL(prev) &&
        (
            isHangulL(current) ||
            isHangulV(current) ||
            isHangulLV(current) ||
            isHangulLVT(current)
        )
    ) {
        return false;
    }

    if (
        (
            isHangulLV(prev) ||
            isHangulV(prev)
        ) &&
        (
            isHangulV(current) ||
            isHangulT(current)
        )
    ) {
        return false;
    }

    if (
        (
            isHangulLVT(prev) ||
            isHangulT(prev)
        ) &&
        isHangulT(current)
    ) {
        return false;
    }

    if (
        isExtend(current) ||
        isSpacingMark(current)
    ) {
        return false;
    }

    if (isPrepend(prev)) {
        return false;
    }

    if (
        prev == 0x200D &&
        isExtendedPictographic(current)
    ) {
        std::size_t scan = index - 1;

        while (
            scan > 0 &&
            isExtend(
                codePoints[scan - 1].value
            )
        ) {
            --scan;
        }

        if (
            scan > 0 &&
            isExtendedPictographic(
                codePoints[scan - 1].value
            )
        ) {
            return false;
        }
    }

    if (
        isRegionalIndicator(prev) &&
        isRegionalIndicator(current)
    ) {
        std::size_t count = 0;

        for (
            std::size_t i = index;
            i > 0;
        ) {
            if (
                !isRegionalIndicator(
                    codePoints[i - 1].value
                )
            ) {
                break;
            }

            ++count;
            --i;
        }

        return (count % 2) == 0;
    }

    return true;
}

std::vector<std::size_t> graphemeOffsets(
    const std::string& value
) {
    const auto codePoints =
        decodeAll(value);

    std::vector<std::size_t> offsets;

    if (codePoints.empty()) {
        return offsets;
    }

    offsets.push_back(0);

    for (
        std::size_t i = 1;
        i < codePoints.size();
        ++i
    ) {
        if (
            shouldBreak(
                codePoints,
                i
            )
        ) {
            offsets.push_back(
                codePoints[i].offset
            );
        }
    }

    offsets.push_back(
        value.size()
    );

    return offsets;
}

std::size_t utf8Length(
    const std::string& value
) {
    return decodeAll(value).size();
}

std::size_t utf8ByteOffset(
    const std::string& value,
    std::size_t index
) {
    if (index == 0) {
        return 0;
    }

    const auto codePoints =
        decodeAll(value);

    if (index >= codePoints.size()) {
        return value.size();
    }

    return codePoints[index].offset;
}

std::string utf8Substring(
    const std::string& value,
    std::size_t start,
    std::size_t length
) {
    const std::size_t byteStart =
        utf8ByteOffset(value, start);

    const std::size_t byteEnd =
        utf8ByteOffset(
            value,
            start + length
        );

    if (byteStart >= value.size()) {
        return {};
    }

    return value.substr(
        byteStart,
        byteEnd - byteStart
    );
}

std::size_t utf8Find(
    const std::string& value,
    const std::string& search
) {
    const std::size_t byteOffset =
        value.find(search);

    if (
        byteOffset ==
        std::string::npos
    ) {
        return std::string::npos;
    }

    const auto codePoints =
        decodeAll(value);

    std::size_t index = 0;

    for (
        const auto& codePoint :
        codePoints
    ) {
        if (
            codePoint.offset >=
            byteOffset
        ) {
            break;
        }

        ++index;
    }

    return index;
}

std::string graphemeAt(
    const std::string& value,
    std::size_t index
) {
    const auto offsets =
        graphemeOffsets(value);

    if (
        index + 1 >= offsets.size()
    ) {
        throw std::runtime_error(
            "Grapheme index out of range"
        );
    }

    return value.substr(
        offsets[index],
        offsets[index + 1] -
        offsets[index]
    );
}

std::string graphemeSubstring(
    const std::string& value,
    std::size_t start,
    std::size_t length
) {
    const auto offsets =
        graphemeOffsets(value);

    if (
        offsets.empty()
    ) {
        return {};
    }

    if (
        start >= offsets.size() - 1
    ) {
        return {};
    }

    const std::size_t endIndex =
        std::min(
            start + length,
            offsets.size() - 1
        );

    return value.substr(
        offsets[start],
        offsets[endIndex] -
        offsets[start]
    );
}

std::size_t graphemeLength(
    const std::string& value
) {
    const auto offsets =
        graphemeOffsets(value);

    if (offsets.empty()) {
        return 0;
    }

    return offsets.size() - 1;
}

std::size_t graphemeIndexOf(
    const std::string& value,
    const std::string& search
) {
    const auto valueOffsets =
        graphemeOffsets(value);

    const auto searchOffsets =
        graphemeOffsets(search);

    if (
        valueOffsets.size() <= 1 ||
        searchOffsets.size() <= 1
    ) {
        return std::string::npos;
    }

    for (
        std::size_t i = 0;
        i + searchOffsets.size() - 1 <
        valueOffsets.size() - 1;
        ++i
    ) {
        bool matches = true;

        for (
            std::size_t j = 0;
            j < searchOffsets.size() - 1;
            ++j
        ) {
            const std::string left =
                value.substr(
                    valueOffsets[i + j],
                    valueOffsets[i + j + 1] -
                    valueOffsets[i + j]
                );

            const std::string right =
                search.substr(
                    searchOffsets[j],
                    searchOffsets[j + 1] -
                    searchOffsets[j]
                );

            if (left != right) {
                matches = false;
                break;
            }
        }

        if (matches) {
            return i;
        }
    }

    return std::string::npos;
}

}

void registerRuntimeString(Runtime& runtime) {
    runtime.registerFunction(
        "stringLength",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const std::size_t length =
                utf8Length(
                    std::get<std::string>(
                        arguments.at(0)
                    )
                );

            if (
                length > static_cast<std::size_t>(
                    std::numeric_limits<std::int32_t>::max()
                )
            ) {
                throw std::runtime_error(
                    "stringLength result exceeds int range"
                );
            }

            return static_cast<std::int32_t>(length);
        }
    );

    runtime.registerFunction(
        "stringEquals",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            return
                std::get<std::string>(
                    arguments.at(0)
                ) ==
                std::get<std::string>(
                    arguments.at(1)
                );
        }
    );

    runtime.registerFunction(
        "stringContains",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            return
                std::get<std::string>(
                    arguments.at(0)
                ).find(
                    std::get<std::string>(
                        arguments.at(1)
                    )
                ) != std::string::npos;
        }
    );

    runtime.registerFunction(
        "stringStartsWith",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const auto& value =
                std::get<std::string>(
                    arguments.at(0)
                );

            const auto& prefix =
                std::get<std::string>(
                    arguments.at(1)
                );

            return
                value.size() >= prefix.size() &&
                value.compare(
                    0,
                    prefix.size(),
                    prefix
                ) == 0;
        }
    );

    runtime.registerFunction(
        "stringEndsWith",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const auto& value =
                std::get<std::string>(
                    arguments.at(0)
                );

            const auto& suffix =
                std::get<std::string>(
                    arguments.at(1)
                );

            return
                value.size() >= suffix.size() &&
                value.compare(
                    value.size() - suffix.size(),
                    suffix.size(),
                    suffix
                ) == 0;
        }
    );

    runtime.registerFunction(
        "stringIndexOf",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const auto index =
                utf8Find(
                    std::get<std::string>(
                        arguments.at(0)
                    ),
                    std::get<std::string>(
                        arguments.at(1)
                    )
                );

            if (index == std::string::npos) {
                return std::int32_t{-1};
            }

            if (
                index > static_cast<std::size_t>(
                    std::numeric_limits<std::int32_t>::max()
                )
            ) {
                throw std::runtime_error(
                    "stringIndexOf result exceeds int range"
                );
            }

            return static_cast<std::int32_t>(index);
        }
    );

    runtime.registerFunction(
        "stringSubstring",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const auto start =
                std::get<std::int32_t>(
                    arguments.at(1)
                );

            const auto length =
                std::get<std::int32_t>(
                    arguments.at(2)
                );

            if (start < 0 || length < 0) {
                throw std::runtime_error(
                    "String substring indices cannot be negative"
                );
            }

            return utf8Substring(
                std::get<std::string>(
                    arguments.at(0)
                ),
                static_cast<std::size_t>(start),
                static_cast<std::size_t>(length)
            );
        }
    );

    runtime.registerFunction(
        "stringConcat",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            return
                std::get<std::string>(
                    arguments.at(0)
                ) +
                std::get<std::string>(
                    arguments.at(1)
                );
        }
    );

    runtime.registerFunction(
        "stringToUpper",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            std::string result =
                std::get<std::string>(
                    arguments.at(0)
                );

            for (char& c : result) {
                if (
                    c >= 'a' &&
                    c <= 'z'
                ) {
                    c =
                        static_cast<char>(
                            c - 'a' + 'A'
                        );
                }
            }

            return result;
        }
    );

    runtime.registerFunction(
        "stringToLower",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            std::string result =
                std::get<std::string>(
                    arguments.at(0)
                );

            for (char& c : result) {
                if (
                    c >= 'A' &&
                    c <= 'Z'
                ) {
                    c =
                        static_cast<char>(
                            c - 'A' + 'a'
                        );
                }
            }

            return result;
        }
    );

    runtime.registerFunction(
        "stringTrim",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const auto& value =
                std::get<std::string>(
                    arguments.at(0)
                );

            const auto begin =
                value.find_first_not_of(
                    " \t\n\r"
                );

            if (
                begin ==
                std::string::npos
            ) {
                return std::string{};
            }

            const auto end =
                value.find_last_not_of(
                    " \t\n\r"
                );

            return value.substr(
                begin,
                end - begin + 1
            );
        }
    );

    runtime.registerFunction(
        "stringGraphemeLength",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            return KirSize{
                static_cast<std::intptr_t>(
                    graphemeLength(
                        std::get<std::string>(
                            arguments.at(0)
                        )
                    )
                )
            };
        }
    );

    runtime.registerFunction(
        "stringGraphemeAt",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            return graphemeAt(
                std::get<std::string>(
                    arguments.at(0)
                ),
                static_cast<std::size_t>(
                    std::get<KirSize>(
                        arguments.at(1)
                    ).value
                )
            );
        }
    );

    runtime.registerFunction(
        "stringGraphemeSubstring",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            return graphemeSubstring(
                std::get<std::string>(
                    arguments.at(0)
                ),
                static_cast<std::size_t>(
                    std::get<KirSize>(
                        arguments.at(1)
                    ).value
                ),
                static_cast<std::size_t>(
                    std::get<KirSize>(
                        arguments.at(2)
                    ).value
                )
            );
        }
    );

    runtime.registerFunction(
        "stringGraphemeIndexOf",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            const auto index =
                graphemeIndexOf(
                    std::get<std::string>(
                        arguments.at(0)
                    ),
                    std::get<std::string>(
                        arguments.at(1)
                    )
                );

            if (index == std::string::npos) {
                return std::int32_t{-1};
            }

            if (
                index > static_cast<std::size_t>(
                    std::numeric_limits<std::int32_t>::max()
                )
            ) {
                throw std::runtime_error(
                    "stringGraphemeIndexOf result exceeds int range"
                );
            }

            return static_cast<std::int32_t>(index);
        }
    );
}