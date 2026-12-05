#include "vm.hpp"
#include "linker.hpp"
#include "path.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

static constexpr const char* KVM_VERSION = "0.1.0";

template<typename Character>
static bool matchWildcard(
    const std::basic_string<Character>& pattern,
    const std::basic_string<Character>& value
) {
    std::size_t patternIndex = 0;
    std::size_t valueIndex = 0;

    std::size_t starIndex =
        std::basic_string<Character>::npos;

    std::size_t matchIndex = 0;

    while (valueIndex < value.size()) {
        if (
            patternIndex < pattern.size() &&
            (
                pattern[patternIndex] ==
                    static_cast<Character>('?') ||
                pattern[patternIndex] == value[valueIndex]
            )
        ) {
            ++patternIndex;
            ++valueIndex;
        }
        else if (
            patternIndex < pattern.size() &&
            pattern[patternIndex] ==
                static_cast<Character>('*')
        ) {
            starIndex = patternIndex++;
            matchIndex = valueIndex;
        }
        else if (
            starIndex !=
            std::basic_string<Character>::npos
        ) {
            patternIndex = starIndex + 1;
            valueIndex = ++matchIndex;
        }
        else {
            return false;
        }
    }

    while (
        patternIndex < pattern.size() &&
        pattern[patternIndex] ==
            static_cast<Character>('*')
    ) {
        ++patternIndex;
    }

    return patternIndex == pattern.size();
}

static bool hasWildcard(
    const std::filesystem::path& path
) {
    const auto value = path.native();

    using Character =
        std::filesystem::path::value_type;

    return
        value.find(static_cast<Character>('*')) !=
            decltype(value)::npos ||
        value.find(static_cast<Character>('?')) !=
            decltype(value)::npos;
}

static std::vector<std::filesystem::path>
expandWildcardPath(
    const std::filesystem::path& pattern
) {
    namespace fs = std::filesystem;

    if (!hasWildcard(pattern)) {
        return { pattern };
    }

    std::vector<fs::path> currentPaths;

    const fs::path root = pattern.root_path();

    currentPaths.push_back(
        root.empty() ? fs::path(".") : root
    );

    for (const fs::path& component : pattern.relative_path()) {
        std::vector<fs::path> nextPaths;

        if (hasWildcard(component)) {
            for (const fs::path& base : currentPaths) {
                std::error_code error;

                if (!fs::is_directory(base, error) || error) {
                    continue;
                }

                fs::directory_iterator iterator(
                    base,
                    error
                );

                const fs::directory_iterator end;

                while (!error && iterator != end) {
                    const fs::directory_entry& entry =
                        *iterator;

                    if (matchWildcard(
                        component.native(),
                        entry.path().filename().native()
                    )) {
                        nextPaths.push_back(entry.path());
                    }

                    iterator.increment(error);
                }
            }
        }
        else {
            for (const fs::path& base : currentPaths) {
                nextPaths.push_back(base / component);
            }
        }

        currentPaths = std::move(nextPaths);

        if (currentPaths.empty()) {
            break;
        }
    }

    std::sort(
        currentPaths.begin(),
        currentPaths.end()
    );

    currentPaths.erase(
        std::unique(
            currentPaths.begin(),
            currentPaths.end()
        ),
        currentPaths.end()
    );

    return currentPaths;
}

#ifdef _WIN32

static std::string wideToUtf8(
    const wchar_t* value
) {
    if (value == nullptr) {
        return {};
    }

    const int size = WideCharToMultiByte(
        CP_UTF8,
        WC_ERR_INVALID_CHARS,
        value,
        -1,
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (size == 0) {
        throw std::runtime_error(
            "Failed to convert command-line argument to UTF-8"
        );
    }

    std::string result(
        static_cast<std::size_t>(size),
        '\0'
    );

    if (
        WideCharToMultiByte(
            CP_UTF8,
            WC_ERR_INVALID_CHARS,
            value,
            -1,
            result.data(),
            size,
            nullptr,
            nullptr
        ) == 0
    ) {
        throw std::runtime_error(
            "Failed to convert command-line argument to UTF-8"
        );
    }

    result.pop_back();

    return result;
}

#endif

static void printHelp() {
    std::cout
        << "Kir Virtual Machine (kvm) "
        << KVM_VERSION
        << "\n\n"
        << "Usage:\n"
        << "  kvm [options] <file.bkir> [files.bkir...] [args...]\n"
        << "  kvm -v | --version\n"
        << "  kvm -h | --help\n\n"
        << "Options:\n"
        << "  --word-size=32       Use 32-bit word size\n"
        << "  --word-size=64       Use 64-bit word size\n"
        << "  --gc-threshold=N     Collect garbage after N allocations\n"
        << "  --gc-stress          Collect garbage before every allocation\n"
        << "  -v, --version        Show VM version\n"
        << "  -h, --help           Show this help message\n\n"
        << "The first .bkir file is the entry module.\n"
        << "Additional .bkir files are linked into the program.\n"
        << "Arguments after the input files are passed to the Kir program.\n";
}

static bool parsePositiveSize(
    const std::string& value,
    std::size_t& result
) {
    if (value.empty()) {
        return false;
    }

    unsigned long long parsed = 0;

    const auto conversion = std::from_chars(
        value.data(),
        value.data() + value.size(),
        parsed
    );

    if (
        conversion.ec != std::errc{} ||
        conversion.ptr != value.data() + value.size() ||
        parsed == 0 ||
        parsed > std::numeric_limits<std::size_t>::max()
    ) {
        return false;
    }

    result = static_cast<std::size_t>(parsed);

    return true;
}

static int run(
    const std::vector<std::string>& commandArguments,
    const std::vector<std::filesystem::path>& paths
) {
    unsigned int wordSizeBits = sizeof(void*) * 8;

    std::size_t gcThreshold = 1024;

    bool gcStress = false;
    bool optionsEnded = false;

    std::vector<std::filesystem::path> inputFiles;

    int argIndex = 1;

    for (
        ;
        static_cast<std::size_t>(argIndex) < commandArguments.size();
        ++argIndex
    ) {
        const std::string& argument =
            commandArguments[argIndex];

        if (!optionsEnded && argument == "--") {
            optionsEnded = true;
            continue;
        }

        if (!optionsEnded) {
            if (
                argument == "-h" ||
                argument == "--help" ||
                argument == "-help"
            ) {
                printHelp();
                return 0;
            }

            if (
                argument == "-v" ||
                argument == "--version" ||
                argument == "-version"
            ) {
                std::cout
                    << "Kir Virtual Machine \xC2\xA9 "
                    << KVM_VERSION
                    << '\n';

                return 0;
            }

            if (argument == "--word-size=32") {
                wordSizeBits = 32;
                continue;
            }

            if (argument == "--word-size=64") {
                wordSizeBits = 64;
                continue;
            }

            if (argument == "--gc-stress") {
                gcStress = true;
                continue;
            }

            constexpr const char* gcThresholdPrefix =
                "--gc-threshold=";

            if (argument.rfind(gcThresholdPrefix, 0) == 0) {
                const std::string value =
                    argument.substr(
                        std::char_traits<char>::length(
                            gcThresholdPrefix
                        )
                    );

                if (
                    !parsePositiveSize(
                        value,
                        gcThreshold
                    )
                ) {
                    std::cerr
                        << "kvm: invalid GC threshold: "
                        << value
                        << '\n';

                    return 1;
                }

                continue;
            }

            if (
                !argument.empty() &&
                argument[0] == '-'
            ) {
                std::cerr
                    << "kvm: unknown option: "
                    << argument
                    << "\nUse 'kvm --help' to see available options.\n";

                return 1;
            }
        }

        break;
    }

    for (
        ;
        static_cast<std::size_t>(argIndex) < commandArguments.size();
        ++argIndex
    ) {
        const std::filesystem::path& path =
            paths[argIndex];

        const std::vector<std::filesystem::path> expandedPaths =
            expandWildcardPath(path);

        if (hasWildcard(path)) {
            bool foundBytecode = false;

            for (const auto& expandedPath : expandedPaths) {
                if (expandedPath.extension() != ".bkir") {
                    continue;
                }

                std::error_code error;

                if (
                    !std::filesystem::is_regular_file(
                        expandedPath,
                        error
                    ) ||
                    error
                ) {
                    continue;
                }

                inputFiles.push_back(expandedPath);
                foundBytecode = true;
            }

            if (foundBytecode) {
                continue;
            }

            break;
        }

        std::error_code error;

        if (
            path.extension() == ".bkir" &&
            std::filesystem::is_regular_file(path, error) &&
            !error
        ) {
            inputFiles.push_back(path);
            continue;
        }

        break;
    }

    if (inputFiles.empty()) {
        std::cerr
            << "kvm: no input .bkir file specified.\n\n";

        printHelp();

        return 1;
    }

    try {
        Linker linker;

        const std::size_t rootModule =
            linker.load(inputFiles.front());

        for (
            std::size_t i = 1;
            i < inputFiles.size();
            ++i
        ) {
            linker.load(inputFiles[i]);
        }

        Bytecode bytecode =
            linker.link(rootModule);

        std::vector<std::string> programArguments;

        for (
            std::size_t i = static_cast<std::size_t>(argIndex);
            i < commandArguments.size();
            ++i
        ) {
            programArguments.emplace_back(
                commandArguments[i]
            );
        }

        VM vm(
            wordSizeBits,
            gcThreshold,
            gcStress
        );

        vm.run(bytecode, programArguments);

        return 0;
    }
    catch (const std::exception& error) {
        std::cerr
            << "kvm: "
            << error.what()
            << '\n';

        return 1;
    }
}

#ifdef _WIN32

int wmain(
    int argc,
    wchar_t* argv[]
) {
    try {
        std::vector<std::string> arguments;
        std::vector<std::filesystem::path> paths;

        arguments.reserve(argc);
        paths.reserve(argc);

        for (int i = 0; i < argc; ++i) {
            arguments.push_back(
                wideToUtf8(argv[i])
            );

            paths.emplace_back(argv[i]);
        }

        return run(
            arguments,
            paths
        );
    }
    catch (const std::exception& error) {
        std::cerr
            << "kvm: "
            << error.what()
            << '\n';

        return 1;
    }
}

#else

int main(
    int argc,
    char* argv[]
) {
    std::vector<std::string> arguments;
    std::vector<std::filesystem::path> paths;

    arguments.reserve(argc);
    paths.reserve(argc);

    for (int i = 0; i < argc; ++i) {
        arguments.emplace_back(argv[i]);

        paths.push_back(
            KirPath::fromUtf8(arguments.back())
        );
    }

    return run(
        arguments,
        paths
    );
}

#endif