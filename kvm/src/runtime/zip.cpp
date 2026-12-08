#include "runtime.hpp"
#include "path.hpp"

#include <archive.h>
#include <archive_entry.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include <ctime>

namespace {

namespace fs = std::filesystem;

std::string lastZipError;

struct ArchiveDeleter {
    void operator()(archive* value) const {
        if (value != nullptr) {
            archive_read_free(value);
        }
    }
};

struct WriterDeleter {
    void operator()(archive* value) const {
        if (value != nullptr) {
            archive_write_free(value);
        }
    }
};

using ArchiveReader =
    std::unique_ptr<archive, ArchiveDeleter>;

using ArchiveWriter =
    std::unique_ptr<archive, WriterDeleter>;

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

const std::string& getStringArgument(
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

std::int64_t getSizeArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<KirSize>(
            &arguments.at(index)
        );

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a size argument"
        );
    }

    if (value->value < 0) {
        throw std::runtime_error(
            std::string(functionName) +
            " does not accept negative indexes"
        );
    }

    return value->value;
}

void checkArchiveStatus(
    archive* value,
    int status,
    const char* operation
) {
    if (status < ARCHIVE_OK) {
        const char* message =
            archive_error_string(value);

        throw std::runtime_error(
            std::string(operation) +
            ": " +
            (message != nullptr
                ? message
                : "unknown archive error")
        );
    }
}

ArchiveReader openReader(
    const std::string& path
) {
    ArchiveReader reader(
        archive_read_new()
    );

    if (!reader) {
        throw std::runtime_error(
            "Cannot allocate ZIP reader"
        );
    }

    checkArchiveStatus(
        reader.get(),
        archive_read_support_filter_all(
            reader.get()
        ),
        "Enable archive filters"
    );

    checkArchiveStatus(
        reader.get(),
        archive_read_support_format_zip(
            reader.get()
        ),
        "Enable ZIP format"
    );

    const std::string utf8Path =
        KirPath::toUtf8(KirPath::fromUtf8(path));

    checkArchiveStatus(
        reader.get(),
        archive_read_open_filename(
            reader.get(),
            utf8Path.c_str(),
            10240
        ),
        "Open ZIP archive"
    );

    return reader;
}

ArchiveWriter createWriter(
    const std::string& path
) {
    ArchiveWriter writer(
        archive_write_new()
    );

    if (!writer) {
        throw std::runtime_error(
            "Cannot allocate ZIP writer"
        );
    }

    checkArchiveStatus(
        writer.get(),
        archive_write_set_format_zip(
            writer.get()
        ),
        "Set ZIP format"
    );

    checkArchiveStatus(
        writer.get(),
        archive_write_set_format_option(
            writer.get(),
            "zip",
            "compression",
            "deflate"
        ),
        "Enable Deflate compression"
    );

    const std::string utf8Path =
        KirPath::toUtf8(KirPath::fromUtf8(path));

    checkArchiveStatus(
        writer.get(),
        archive_write_open_filename(
            writer.get(),
            utf8Path.c_str()
        ),
        "Create ZIP archive"
    );

    return writer;
}

void closeWriter(
    archive* writer
) {
    checkArchiveStatus(
        writer,
        archive_write_close(writer),
        "Close ZIP archive"
    );
}

void writeEntryData(
    archive* writer,
    const fs::path& source
) {
    std::ifstream input(
        source,
        std::ios::binary
    );

    if (!input) {
        throw std::runtime_error(
            "Cannot open source file: " +
            KirPath::toUtf8(source)
        );
    }

    char buffer[65536];

    while (input) {
        input.read(
            buffer,
            sizeof(buffer)
        );

        const std::streamsize count =
            input.gcount();

        if (count <= 0) {
            break;
        }

        std::size_t offset = 0;
        const std::size_t total =
            static_cast<std::size_t>(count);

        while (offset < total) {
            const la_ssize_t written =
                archive_write_data(
                    writer,
                    buffer + offset,
                    total - offset
                );

            if (written < 0) {
                const char* message =
                    archive_error_string(writer);

                throw std::runtime_error(
                    message != nullptr
                        ? message
                        : "Cannot write ZIP entry"
                );
            }

            if (written == 0) {
                const char* message =
                    archive_error_string(writer);

                throw std::runtime_error(
                    "ZIP writer made no progress while writing '" +
                    KirPath::toUtf8(source) +
                    "' at offset " +
                    std::to_string(offset) +
                    " of " +
                    std::to_string(total) +
                    "; archive errno: " +
                    std::to_string(archive_errno(writer)) +
                    "; archive error: " +
                    (
                        message != nullptr
                            ? message
                            : "no error message"
                    )
                );
            }

            offset +=
                static_cast<std::size_t>(written);
        }
    }

    if (input.bad()) {
        throw std::runtime_error(
            "Error reading source file"
        );
    }
}

void writeFileEntry(
    archive* writer,
    const fs::path& source,
    const std::string& entryName
) {
    const auto size =
        fs::file_size(source);

    if (
        size >
        static_cast<std::uintmax_t>(
            std::numeric_limits<la_int64_t>::max()
        )
    ) {
        throw std::runtime_error(
            "Source file is too large"
        );
    }

    struct archive_entry* entry =
        archive_entry_new();

    if (entry == nullptr) {
        throw std::runtime_error(
            "Cannot allocate ZIP entry"
        );
    }

    archive_entry_set_pathname_utf8(
        entry,
        entryName.c_str()
    );

    archive_entry_set_filetype(
        entry,
        AE_IFREG
    );

    archive_entry_set_perm(
        entry,
        0644
    );

    archive_entry_set_size(
        entry,
        static_cast<la_int64_t>(size)
    );

    archive_entry_set_mtime(
        entry,
        std::time(nullptr),
        0
    );

    const int status =
        archive_write_header(
            writer,
            entry
        );

    archive_entry_free(entry);

    checkArchiveStatus(
        writer,
        status,
        "Write ZIP file header"
    );

    writeEntryData(
        writer,
        source
    );
}

void writeDirectoryEntry(
    archive* writer,
    const std::string& entryName
) {
    struct archive_entry* entry =
        archive_entry_new();

    if (entry == nullptr) {
        throw std::runtime_error(
            "Cannot allocate ZIP directory entry"
        );
    }

    archive_entry_set_pathname_utf8(
        entry,
        entryName.c_str()
    );

    archive_entry_set_filetype(
        entry,
        AE_IFDIR
    );

    archive_entry_set_perm(
        entry,
        0755
    );

    archive_entry_set_size(
        entry,
        0
    );

    const int status =
        archive_write_header(
            writer,
            entry
        );

    archive_entry_free(entry);

    checkArchiveStatus(
        writer,
        status,
        "Write ZIP directory header"
    );
}

bool isSafeEntryPath(
    const std::string& name
) {
    if (name.empty()) {
        return false;
    }

    std::string normalized = name;

    for (char& character : normalized) {
        if (character == '\\') {
            character = '/';
        }
    }

    if (
        normalized.front() == '/' ||
        normalized.find(':') != std::string::npos
    ) {
        return false;
    }

    const fs::path path =
        KirPath::fromUtf8(normalized);

    if (path.is_absolute() || path.has_root_name()) {
        return false;
    }

    for (const auto& component : path) {
        if (
            component == ".." ||
            component == "."
        ) {
            return false;
        }
    }

    return true;
}

std::string normalizedEntryName(
    const std::string& name
) {
    std::string result = name;

    for (char& character : result) {
        if (character == '\\') {
            character = '/';
        }
    }

    while (
        !result.empty() &&
        result.front() == '/'
    ) {
        result.erase(result.begin());
    }

    return result;
}

void copyEntryToFile(
    archive* reader,
    const fs::path& destination
) {
    if (!destination.parent_path().empty()) {
        fs::create_directories(
            destination.parent_path()
        );
    }

    std::ofstream output(
        destination,
        std::ios::binary | std::ios::trunc
    );

    if (!output) {
        throw std::runtime_error(
            "Cannot create destination file: " +
            KirPath::toUtf8(destination)
        );
    }

    char buffer[65536];

    while (true) {
        const la_ssize_t count =
            archive_read_data(
                reader,
                buffer,
                sizeof(buffer)
            );

        if (count == 0) {
            break;
        }

        if (count < 0) {
            throw std::runtime_error(
                "Cannot read ZIP entry data"
            );
        }

        output.write(
            buffer,
            static_cast<std::streamsize>(count)
        );

        if (!output) {
            throw std::runtime_error(
                "Cannot write extracted file"
            );
        }
    }
}

void extractAllImpl(
    const std::string& archivePath,
    const std::string& destinationDirectory
) {
    const fs::path destination =
        fs::absolute(
            KirPath::fromUtf8(destinationDirectory)
        ).lexically_normal();

    fs::create_directories(destination);

    ArchiveReader reader =
        openReader(archivePath);

    struct archive_entry* entry = nullptr;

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
            rawName = archive_entry_pathname(entry);
        }

        if (rawName == nullptr) {
            throw std::runtime_error(
                "ZIP entry has no pathname"
            );
        }

        const std::string entryName =
            normalizedEntryName(rawName);

        if (!isSafeEntryPath(entryName)) {
            throw std::runtime_error(
                "Unsafe ZIP entry path: " +
                entryName
            );
        }

        const auto type =
            archive_entry_filetype(entry);

        if (
            type != AE_IFREG &&
            type != AE_IFDIR
        ) {
            throw std::runtime_error(
                "Unsupported ZIP entry type: " +
                entryName
            );
        }

        const fs::path outputPath =
            (
                destination /
                KirPath::fromUtf8(entryName)
            ).lexically_normal();

        const fs::path relative =
            outputPath.lexically_relative(destination);

        if (
            relative.empty() ||
            relative.is_absolute() ||
            *relative.begin() == ".."
        ) {
            throw std::runtime_error(
                "ZIP entry escapes destination directory"
            );
        }

        if (type == AE_IFDIR) {
            fs::create_directories(outputPath);

            archive_read_data_skip(
                reader.get()
            );

            continue;
        }

        copyEntryToFile(
            reader.get(),
            outputPath
        );
    }

    if (status != ARCHIVE_EOF) {
        const char* message =
            archive_error_string(reader.get());

        throw std::runtime_error(
            message != nullptr
                ? message
                : "Error reading ZIP archive"
        );
    }
}

template <typename T, typename Action>
T safeZipOperation(
    const char* functionName,
    const T& fallback,
    Action&& action
) {
    lastZipError.clear();

    try {
        return action();
    }
    catch (const std::exception& error) {
        lastZipError =
            std::string(functionName) +
            ": " +
            error.what();

        return fallback;
    }
}

}

void registerRuntimeZip(Runtime& runtime) {
    runtime.registerFunction(
        "zipCreateFromFile",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                3,
                "zipCreateFromFile"
            );

            const auto& source =
                getStringArgument(
                    arguments, 0, "zipCreateFromFile"
                );

            const auto& archivePath =
                getStringArgument(
                    arguments, 1, "zipCreateFromFile"
                );

            const auto& entryName =
                getStringArgument(
                    arguments, 2, "zipCreateFromFile"
                );

            return safeZipOperation<bool>(
                "zipCreateFromFile",
                false,
                [&]() {
                    const fs::path sourcePath =
                        KirPath::fromUtf8(source);

                    if (!fs::is_regular_file(sourcePath)) {
                        throw std::runtime_error(
                            "Source is not a regular file"
                        );
                    }

                    if (!isSafeEntryPath(entryName)) {
                        throw std::runtime_error(
                            "Invalid ZIP entry name"
                        );
                    }

                    ArchiveWriter writer =
                        createWriter(archivePath);

                    writeFileEntry(
                        writer.get(),
                        sourcePath,
                        normalizedEntryName(entryName)
                    );

                    closeWriter(writer.get());

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "zipCreateFromDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "zipCreateFromDirectory"
            );

            const auto& source =
                getStringArgument(
                    arguments, 0, "zipCreateFromDirectory"
                );

            const auto& archivePath =
                getStringArgument(
                    arguments, 1, "zipCreateFromDirectory"
                );

            return safeZipOperation<bool>(
                "zipCreateFromDirectory",
                false,
                [&]() {
                    const fs::path sourcePath =
                        fs::absolute(
                            KirPath::fromUtf8(source)
                        ).lexically_normal();

                    if (!fs::is_directory(sourcePath)) {
                        throw std::runtime_error(
                            "Source is not a directory"
                        );
                    }

                    const fs::path outputPath =
                        fs::absolute(
                            KirPath::fromUtf8(archivePath)
                        ).lexically_normal();

                    const fs::path relativeOutput =
                        outputPath.lexically_relative(sourcePath);

                    if (
                        !relativeOutput.empty() &&
                        !relativeOutput.is_absolute() &&
                        *relativeOutput.begin() != ".."
                    ) {
                        throw std::runtime_error(
                            "Archive cannot be created inside source directory"
                        );
                    }

                    ArchiveWriter writer =
                        createWriter(archivePath);

                    for (
                        const auto& item :
                        fs::recursive_directory_iterator(sourcePath)
                    ) {
                        if (item.is_symlink()) {
                            throw std::runtime_error(
                                "Symbolic links are not supported: " +
                                KirPath::toUtf8(item.path())
                            );
                        }

                        const std::string name =
                            KirPath::toGenericUtf8(
                                item.path().lexically_relative(
                                    sourcePath
                                )
                            );

                        if (item.is_directory()) {
                            writeDirectoryEntry(
                                writer.get(),
                                name + "/"
                            );
                        }
                        else if (item.is_regular_file()) {
                            writeFileEntry(
                                writer.get(),
                                item.path(),
                                name
                            );
                        }
                    }

                    closeWriter(writer.get());

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "zipExtractAll",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "zipExtractAll"
            );

            const auto& archivePath =
                getStringArgument(
                    arguments, 0, "zipExtractAll"
                );

            const auto& destination =
                getStringArgument(
                    arguments, 1, "zipExtractAll"
                );

            return safeZipOperation<bool>(
                "zipExtractAll",
                false,
                [&]() {
                    extractAllImpl(
                        archivePath,
                        destination
                    );

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "zipExtractFile",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                3,
                "zipExtractFile"
            );

            const auto& archivePath =
                getStringArgument(
                    arguments, 0, "zipExtractFile"
                );

            const auto& requestedName =
                getStringArgument(
                    arguments, 1, "zipExtractFile"
                );

            const auto& destination =
                getStringArgument(
                    arguments, 2, "zipExtractFile"
                );

            return safeZipOperation<bool>(
                "zipExtractFile",
                false,
                [&]() {
                    ArchiveReader reader =
                        openReader(archivePath);

                    struct archive_entry* entry = nullptr;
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
                            rawName = archive_entry_pathname(entry);
                        }

                        if (
                            rawName == nullptr ||
                            normalizedEntryName(rawName) !=
                                normalizedEntryName(requestedName)
                        ) {
                            archive_read_data_skip(
                                reader.get()
                            );

                            continue;
                        }

                        if (
                            archive_entry_filetype(entry) != AE_IFREG
                        ) {
                            throw std::runtime_error(
                                "Requested ZIP entry is not a regular file"
                            );
                        }

                        copyEntryToFile(
                            reader.get(),
                            KirPath::fromUtf8(destination)
                        );

                        return true;
                    }

                    if (status != ARCHIVE_EOF) {
                        throw std::runtime_error(
                            "Error reading ZIP archive"
                        );
                    }

                    throw std::runtime_error(
                        "ZIP entry not found: " +
                        requestedName
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "zipIsValid",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "zipIsValid"
            );

            const auto& path =
                getStringArgument(
                    arguments, 0, "zipIsValid"
                );

            return safeZipOperation<bool>(
                "zipIsValid",
                false,
                [&]() {
                    ArchiveReader reader =
                        openReader(path);

                    struct archive_entry* entry = nullptr;
                    int status = ARCHIVE_OK;

                    while (
                        (status = archive_read_next_header(
                            reader.get(),
                            &entry
                        )) == ARCHIVE_OK
                    ) {
                        checkArchiveStatus(
                            reader.get(),
                            archive_read_data_skip(
                                reader.get()
                            ),
                            "Validate ZIP entry"
                        );
                    }

                    if (status != ARCHIVE_EOF) {
                        throw std::runtime_error(
                            "Error validating ZIP archive"
                        );
                    }

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "zipEntryCount",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "zipEntryCount"
            );

            const auto& path =
                getStringArgument(
                    arguments, 0, "zipEntryCount"
                );

            return safeZipOperation<KirSize>(
                "zipEntryCount",
                KirSize{0},
                [&]() {
                    ArchiveReader reader =
                        openReader(path);

                    struct archive_entry* entry = nullptr;
                    std::int64_t count = 0;
                    int status = ARCHIVE_OK;

                    while (
                        (status = archive_read_next_header(
                            reader.get(),
                            &entry
                        )) == ARCHIVE_OK
                    ) {
                        if (
                            count ==
                            std::numeric_limits<std::int64_t>::max()
                        ) {
                            throw std::runtime_error(
                                "ZIP entry count exceeds Kir size range"
                            );
                        }

                        ++count;

                        checkArchiveStatus(
                            reader.get(),
                            archive_read_data_skip(
                                reader.get()
                            ),
                            "Read ZIP entry"
                        );
                    }

                    if (status != ARCHIVE_EOF) {
                        throw std::runtime_error(
                            "Error reading ZIP archive"
                        );
                    }

                    return KirSize{count};
                }
            );
        }
    );

    runtime.registerFunction(
        "zipEntryName",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "zipEntryName"
            );

            const auto& path =
                getStringArgument(
                    arguments, 0, "zipEntryName"
                );

            const std::int64_t index =
                getSizeArgument(
                    arguments, 1, "zipEntryName"
                );

            return safeZipOperation<std::string>(
                "zipEntryName",
                std::string{},
                [&]() {
                    ArchiveReader reader =
                        openReader(path);

                    struct archive_entry* entry = nullptr;
                    std::int64_t current = 0;
                    int status = ARCHIVE_OK;

                    while (
                        (status = archive_read_next_header(
                            reader.get(),
                            &entry
                        )) == ARCHIVE_OK
                    ) {
                        if (current == index) {
                            const char* name =
                                archive_entry_pathname_utf8(entry);

                            if (name == nullptr) {
                                name = archive_entry_pathname(entry);
                            }

                            return name != nullptr
                                ? std::string(name)
                                : std::string{};
                        }

                        ++current;

                        archive_read_data_skip(
                            reader.get()
                        );
                    }

                    if (status != ARCHIVE_EOF) {
                        throw std::runtime_error(
                            "Error reading ZIP archive"
                        );
                    }

                    throw std::runtime_error(
                        "ZIP entry index is out of range"
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "zipEntrySize",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "zipEntrySize"
            );

            const auto& path =
                getStringArgument(
                    arguments, 0, "zipEntrySize"
                );

            const std::int64_t index =
                getSizeArgument(
                    arguments, 1, "zipEntrySize"
                );

            return safeZipOperation<KirSize>(
                "zipEntrySize",
                KirSize{0},
                [&]() {
                    ArchiveReader reader =
                        openReader(path);

                    struct archive_entry* entry = nullptr;
                    std::int64_t current = 0;
                    int status = ARCHIVE_OK;

                    while (
                        (status = archive_read_next_header(
                            reader.get(),
                            &entry
                        )) == ARCHIVE_OK
                    ) {
                        if (current == index) {
                            const la_int64_t size =
                                archive_entry_size(entry);

                            if (
                                size < 0 ||
                                size >
                                    std::numeric_limits<std::int64_t>::max()
                            ) {
                                throw std::runtime_error(
                                    "Invalid ZIP entry size"
                                );
                            }

                            return KirSize{size};
                        }

                        ++current;

                        archive_read_data_skip(
                            reader.get()
                        );
                    }

                    if (status != ARCHIVE_EOF) {
                        throw std::runtime_error(
                            "Error reading ZIP archive"
                        );
                    }

                    throw std::runtime_error(
                        "ZIP entry index is out of range"
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "zipContains",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "zipContains"
            );

            const auto& path =
                getStringArgument(
                    arguments, 0, "zipContains"
                );

            const auto& requestedName =
                getStringArgument(
                    arguments, 1, "zipContains"
                );

            return safeZipOperation<bool>(
                "zipContains",
                false,
                [&]() {
                    ArchiveReader reader =
                        openReader(path);

                    struct archive_entry* entry = nullptr;
                    int status = ARCHIVE_OK;

                    while (
                        (status = archive_read_next_header(
                            reader.get(),
                            &entry
                        )) == ARCHIVE_OK
                    ) {
                        const char* name =
                            archive_entry_pathname_utf8(entry);

                        if (name == nullptr) {
                            name = archive_entry_pathname(entry);
                        }

                        if (
                            name != nullptr &&
                            normalizedEntryName(name) ==
                                normalizedEntryName(requestedName)
                        ) {
                            return true;
                        }

                        archive_read_data_skip(
                            reader.get()
                        );
                    }

                    if (status != ARCHIVE_EOF) {
                        throw std::runtime_error(
                            "Error reading ZIP archive"
                        );
                    }

                    return false;
                }
            );
        }
    );

    runtime.registerFunction(
        "zipLastError",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "zipLastError"
            );

            return lastZipError;
        }
    );
}