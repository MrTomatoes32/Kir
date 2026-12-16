#include "kap.hpp"
#include "path.hpp"

#include <archive.h>
#include <archive_entry.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::atomic<std::uint64_t> temporaryCounter{0};

class ArchiveReader {
public:
    explicit ArchiveReader(
        const fs::path& path
    ) {
        reader = archive_read_new();

        if (reader == nullptr) {
            throw std::runtime_error(
                "Cannot allocate ZIP reader"
            );
        }

        archive_read_support_filter_all(reader);
        archive_read_support_format_zip(reader);

        const std::string filename =
            KirPath::toUtf8(path);

        if (
            archive_read_open_filename(
                reader,
                filename.c_str(),
                10240
            ) != ARCHIVE_OK
        ) {
            const std::string message =
                archive_error_string(reader) != nullptr
                    ? archive_error_string(reader)
                    : "Unknown ZIP error";

            archive_read_free(reader);
            reader = nullptr;

            throw std::runtime_error(
                "Cannot open archive '" +
                filename +
                "': " +
                message
            );
        }
    }

    ~ArchiveReader() {
        if (reader != nullptr) {
            archive_read_free(reader);
        }
    }

    ArchiveReader(const ArchiveReader&) = delete;
    ArchiveReader& operator=(const ArchiveReader&) = delete;

    archive* get() const {
        return reader;
    }

private:
    archive* reader = nullptr;
};

static std::string normalizeEntryName(
    const char* rawName
) {
    if (rawName == nullptr) {
        throw std::runtime_error(
            "ZIP archive contains an invalid entry name"
        );
    }

    std::string name(rawName);

    std::replace(
        name.begin(),
        name.end(),
        '\\',
        '/'
    );

    if (
        name.empty() ||
        name.front() == '/'
    ) {
        throw std::runtime_error(
            "ZIP archive contains an absolute path"
        );
    }

    if (
        name.size() >= 2 &&
        name[1] == ':'
    ) {
        throw std::runtime_error(
            "ZIP archive contains a drive-qualified path"
        );
    }

    fs::path relative =
        KirPath::fromUtf8(name);

    if (
        relative.is_absolute() ||
        relative.has_root_name() ||
        relative.has_root_directory()
    ) {
        throw std::runtime_error(
            "ZIP archive contains an invalid path"
        );
    }

    for (const fs::path& component : relative) {
        if (
            component == ".." ||
            component == "."
        ) {
            throw std::runtime_error(
                "ZIP archive contains a path traversal entry"
            );
        }
    }

    return KirPath::toGenericUtf8(
        relative.lexically_normal()
    );
}

static fs::path createTemporaryDirectory() {
    const fs::path base =
        fs::temp_directory_path();

    for (int attempt = 0; attempt < 100; ++attempt) {
        const auto timestamp =
            std::chrono::steady_clock::now()
                .time_since_epoch()
                .count();

        const std::uint64_t counter =
            temporaryCounter.fetch_add(1);

        const fs::path candidate =
            base /
            (
                "kir-kvm-kap-" +
                std::to_string(timestamp) +
                "-" +
                std::to_string(counter)
            );

        std::error_code error;

        if (
            fs::create_directory(
                candidate,
                error
            )
        ) {
            return candidate;
        }

        if (error && error != std::errc::file_exists) {
            throw std::runtime_error(
                "Cannot create temporary package directory: " +
                error.message()
            );
        }
    }

    throw std::runtime_error(
        "Cannot create a unique temporary package directory"
    );
}

static void extractArchive(
    const fs::path& archivePath,
    const fs::path& destination,
    bool skipLibraryManifest = false
) {
    ArchiveReader reader(archivePath);

    archive_entry* entry = nullptr;

    int status = ARCHIVE_OK;

    while (
        (status = archive_read_next_header(
            reader.get(),
            &entry
        )) == ARCHIVE_OK
    ) {
        const char* rawName =
            archive_entry_pathname_utf8(entry);

        if (rawName == nullptr) {
            rawName =
                archive_entry_pathname(entry);
        }

        const std::string entryName =
            normalizeEntryName(rawName);

        if (
            skipLibraryManifest &&
            entryName == "metadata/manifest.toml"
        ) {
            archive_read_data_skip(reader.get());
            continue;
        }

        const fs::path outputPath =
            destination /
            KirPath::fromUtf8(entryName);

        const auto fileType =
            archive_entry_filetype(entry);

        if (fileType == AE_IFDIR) {
            fs::create_directories(outputPath);
            archive_read_data_skip(reader.get());
            continue;
        }

        if (fileType != AE_IFREG) {
            throw std::runtime_error(
                "Unsupported ZIP entry type: " +
                entryName
            );
        }

        fs::create_directories(
            outputPath.parent_path()
        );

        if (fs::exists(outputPath)) {
            throw std::runtime_error(
                "Package file collision: " +
                entryName
            );
        }

        std::ofstream output(
            outputPath,
            std::ios::binary | std::ios::out
        );

        if (!output) {
            throw std::runtime_error(
                "Cannot create extracted file: " +
                KirPath::toUtf8(outputPath)
            );
        }

        char buffer[16384];

        for (;;) {
            const la_ssize_t bytesRead =
                archive_read_data(
                    reader.get(),
                    buffer,
                    sizeof(buffer)
                );

            if (bytesRead == 0) {
                break;
            }

            if (bytesRead < 0) {
                const char* message =
                    archive_error_string(reader.get());

                throw std::runtime_error(
                    "Cannot extract '" +
                    entryName +
                    "': " +
                    (
                        message != nullptr
                            ? message
                            : "ZIP read error"
                    )
                );
            }

            output.write(
                buffer,
                static_cast<std::streamsize>(bytesRead)
            );

            if (!output) {
                throw std::runtime_error(
                    "Cannot write extracted file: " +
                    KirPath::toUtf8(outputPath)
                );
            }
        }

        output.close();

        if (!output) {
            throw std::runtime_error(
                "Cannot finish writing extracted file: " +
                KirPath::toUtf8(outputPath)
            );
        }
    }

    if (status != ARCHIVE_EOF) {
        const char* message =
            archive_error_string(reader.get());

        throw std::runtime_error(
            "Cannot read ZIP archive '" +
            KirPath::toUtf8(archivePath) +
            "': " +
            (
                message != nullptr
                    ? message
                    : "Unknown ZIP error"
            )
        );
    }
}

static std::string trim(
    const std::string& value
) {
    const std::size_t first =
        value.find_first_not_of(" \t\r\n");

    if (first == std::string::npos) {
        return {};
    }

    const std::size_t last =
        value.find_last_not_of(" \t\r\n");

    return value.substr(
        first,
        last - first + 1
    );
}

static std::string readManifestEntry(
    const fs::path& manifestPath
) {
    std::ifstream input(
        manifestPath,
        std::ios::binary
    );

    if (!input) {
        throw std::runtime_error(
            "Package manifest not found: " +
            KirPath::toUtf8(manifestPath)
        );
    }

    bool metadataSection = false;
    bool entryFound = false;

    std::string entryValue;
    std::string line;

    while (std::getline(input, line)) {
        const std::string value =
            trim(line);

        if (
            value.empty() ||
            value.front() == '#' ||
            value.front() == ';'
        ) {
            continue;
        }

        if (
            value.front() == '[' &&
            value.back() == ']'
        ) {
            metadataSection =
                value == "[metadata]";

            continue;
        }

        if (!metadataSection) {
            continue;
        }

        const std::size_t separator =
            value.find('=');

        if (separator == std::string::npos) {
            continue;
        }

        const std::string key =
            trim(value.substr(0, separator));

        if (key != "entry") {
            continue;
        }

        if (entryFound) {
            throw std::runtime_error(
                "Duplicate metadata.entry in package manifest"
            );
        }

        std::string parsed =
            trim(value.substr(separator + 1));

        if (
            parsed.size() < 2 ||
            parsed.front() != '"' ||
            parsed.back() != '"'
        ) {
            throw std::runtime_error(
                "metadata.entry must be a quoted string"
            );
        }

        entryValue =
            parsed.substr(1, parsed.size() - 2);

        entryFound = true;
    }

    if (!input.eof() && input.fail()) {
        throw std::runtime_error(
            "Cannot read package manifest"
        );
    }

    if (!entryFound || entryValue.empty()) {
        throw std::runtime_error(
            "Package manifest does not define metadata.entry"
        );
    }

    return entryValue;
}

static fs::path resolveEntryPoint(
    const fs::path& root,
    const std::string& entryName
) {
    std::string normalized =
        entryName;

    std::replace(
        normalized.begin(),
        normalized.end(),
        '\\',
        '/'
    );

    const fs::path relative =
        KirPath::fromUtf8(normalized);

    if (
        relative.is_absolute() ||
        relative.has_root_name() ||
        relative.has_root_directory()
    ) {
        throw std::runtime_error(
            "Invalid package entry path"
        );
    }

    for (const fs::path& component : relative) {
        if (
            component == ".." ||
            component == "."
        ) {
            throw std::runtime_error(
                "Invalid package entry path"
            );
        }
    }

    const fs::path result =
        root /
        KirPath::fromUtf8(
            normalized + ".bkir"
        );

    if (!fs::is_regular_file(result)) {
        throw std::runtime_error(
            "Package entry module not found: " +
            KirPath::toUtf8(result)
        );
    }

    return result;
}

static void extractSiblingLibraries(
    const fs::path& packagePath,
    const fs::path& destination
) {
    std::vector<fs::path> libraries;

    const fs::path directory =
        packagePath.parent_path().empty()
            ? fs::current_path()
            : packagePath.parent_path();

    for (
        const fs::directory_entry& item :
        fs::directory_iterator(directory)
    ) {
        std::error_code error;

        if (
            !item.is_regular_file(error) ||
            error
        ) {
            continue;
        }

        if (item.path().extension() == ".kl") {
            libraries.push_back(item.path());
        }
    }

    std::sort(
        libraries.begin(),
        libraries.end()
    );

    for (const fs::path& library : libraries) {
        extractArchive(
            library,
            destination,
            true
        );
    }
}

} // namespace

KapPackage::KapPackage(
    const fs::path& archivePath
) {
    std::error_code error;

    if (
        !fs::is_regular_file(
            archivePath,
            error
        ) ||
        error
    ) {
        throw std::runtime_error(
            "Package is not a regular file: " +
            KirPath::toUtf8(archivePath)
        );
    }

    if (archivePath.extension() != ".kap") {
        throw std::runtime_error(
            "Expected a .kap package: " +
            KirPath::toUtf8(archivePath)
        );
    }

    temporaryDirectory =
        createTemporaryDirectory();

    try {
        extractArchive(
            archivePath,
            temporaryDirectory
        );

        extractSiblingLibraries(
            fs::absolute(archivePath),
            temporaryDirectory
        );

        const fs::path manifestPath =
            temporaryDirectory /
            "metadata" /
            "manifest.toml";

        const std::string entryName =
            readManifestEntry(manifestPath);

        entry =
            resolveEntryPoint(
                temporaryDirectory,
                entryName
            );
    }
    catch (...) {
        fs::remove_all(
            temporaryDirectory,
            error
        );

        temporaryDirectory.clear();

        throw;
    }
}

KapPackage::~KapPackage() {
    if (!temporaryDirectory.empty()) {
        std::error_code error;

        fs::remove_all(
            temporaryDirectory,
            error
        );
    }
}

const fs::path& KapPackage::entryPoint() const {
    return entry;
}

std::filesystem::path KapPackage::nativeLibraryDirectory() const {
    std::string operatingSystem;
    std::string architecture;

#if defined(_WIN32)
    operatingSystem = "windows";
#elif defined(__linux__)
    operatingSystem = "linux";
#else
    return {};
#endif

#if defined(__x86_64__) || defined(_M_X64)
    architecture = "x86_64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    architecture = "arm64";
#elif defined(__arm__) || defined(_M_ARM)
    architecture = "arm";
#elif defined(__i386__) || defined(_M_IX86)
    architecture = "x86";
#else
    return {};
#endif

    return temporaryDirectory /
        "libs" /
        (operatingSystem + "-" + architecture);
}