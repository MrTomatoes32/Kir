#include "runtime.hpp"
#include "path.hpp"

#include <archive.h>
#include <archive_entry.h>

#include <atomic>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

namespace fs = std::filesystem;

struct ReaderDeleter {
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
    std::unique_ptr<archive, ReaderDeleter>;

using ArchiveWriter =
    std::unique_ptr<archive, WriterDeleter>;

struct ReaderState {
    ArchiveReader archive;
    std::string entryName;
    std::int64_t entrySize = 0;
    bool entryIsDirectory = false;
    bool hasCurrentEntry = false;
};

std::unordered_map<std::int64_t, ArchiveWriter> writers;
std::unordered_map<std::int64_t, ReaderState> readers;

std::mutex archiveMutex;
std::atomic<std::int64_t> nextHandle{1};

std::string lastTarError;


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


std::int64_t getHandleArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<KirSize>(
            &arguments.at(index)
        );

    if (value == nullptr || value->value <= 0) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a valid handle"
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

    if (
        path.is_absolute() ||
        path.has_root_name() ||
        path.has_root_directory()
    ) {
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


std::string normalizeEntryName(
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


ArchiveWriter createWriter(
    const std::string& path
) {
    ArchiveWriter writer(
        archive_write_new()
    );

    if (!writer) {
        throw std::runtime_error(
            "Cannot allocate TAR writer"
        );
    }

    checkArchiveStatus(
        writer.get(),
        archive_write_set_format_pax(
            writer.get()
        ),
        "Set TAR PAX format"
    );

    const fs::path archivePath =
        KirPath::fromUtf8(path);

    const std::string archivePathUtf8 =
        KirPath::toUtf8(archivePath);

    checkArchiveStatus(
        writer.get(),
        archive_write_open_filename(
            writer.get(),
            archivePathUtf8.c_str()
        ),
        "Create TAR archive"
    );

    return writer;
}


ArchiveReader createReader(
    const std::string& path
) {
    ArchiveReader reader(
        archive_read_new()
    );

    if (!reader) {
        throw std::runtime_error(
            "Cannot allocate TAR reader"
        );
    }

    checkArchiveStatus(
        reader.get(),
        archive_read_support_filter_all(
            reader.get()
        ),
        "Enable TAR filters"
    );

    checkArchiveStatus(
        reader.get(),
        archive_read_support_format_tar(
            reader.get()
        ),
        "Enable TAR format"
    );

    const fs::path archivePath =
        KirPath::fromUtf8(path);

    const std::string archivePathUtf8 =
        KirPath::toUtf8(archivePath);

    checkArchiveStatus(
        reader.get(),
        archive_read_open_filename(
            reader.get(),
            archivePathUtf8.c_str(),
            65536
        ),
        "Open TAR archive"
    );

    return reader;
}


void writeFileData(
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

        std::streamsize offset = 0;

        while (offset < count) {
            const la_ssize_t written =
                archive_write_data(
                    writer,
                    buffer + offset,
                    static_cast<std::size_t>(
                        count - offset
                    )
                );

            if (written <= 0) {
                const char* message =
                    archive_error_string(writer);

                throw std::runtime_error(
                    message != nullptr
                        ? message
                        : "Cannot write TAR entry data"
                );
            }

            offset += written;
        }
    }

    if (input.bad()) {
        throw std::runtime_error(
            "Error reading source file"
        );
    }
}


void addFileEntry(
    archive* writer,
    const std::string& source,
    const std::string& entryName
) {
    const fs::path sourcePath =
        KirPath::fromUtf8(source);

    if (!fs::is_regular_file(sourcePath)) {
        throw std::runtime_error(
            "Source is not a regular file"
        );
    }

    if (!isSafeEntryPath(entryName)) {
        throw std::runtime_error(
            "Invalid TAR entry name"
        );
    }

    const auto fileSize =
        fs::file_size(sourcePath);

    if (
        fileSize >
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
            "Cannot allocate TAR entry"
        );
    }

    const std::string normalizedName =
        normalizeEntryName(entryName);

    archive_entry_set_pathname_utf8(
        entry,
        normalizedName.c_str()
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
        static_cast<la_int64_t>(fileSize)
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
        "Write TAR file header"
    );

    writeFileData(
        writer,
        sourcePath
    );
}


void addDirectoryEntry(
    archive* writer,
    const std::string& entryName
) {
    if (!isSafeEntryPath(entryName)) {
        throw std::runtime_error(
            "Invalid TAR directory name"
        );
    }

    std::string normalizedName =
        normalizeEntryName(entryName);

    if (
        normalizedName.empty() ||
        normalizedName.back() != '/'
    ) {
        normalizedName += '/';
    }

    struct archive_entry* entry =
        archive_entry_new();

    if (entry == nullptr) {
        throw std::runtime_error(
            "Cannot allocate TAR directory entry"
        );
    }

    archive_entry_set_pathname_utf8(
        entry,
        normalizedName.c_str()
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
        "Write TAR directory header"
    );
}


fs::path safeDestinationPath(
    const std::string& destinationDirectory,
    const std::string& entryName
) {
    if (!isSafeEntryPath(entryName)) {
        throw std::runtime_error(
            "Unsafe TAR entry path: " +
            entryName
        );
    }

    const fs::path root =
        fs::absolute(
            KirPath::fromUtf8(destinationDirectory)
        ).lexically_normal();

    const fs::path output =
        (
            root /
            KirPath::fromUtf8(
                normalizeEntryName(entryName)
            )
        ).lexically_normal();

    const fs::path relative =
        output.lexically_relative(root);

    if (
        relative.empty() ||
        relative.is_absolute() ||
        *relative.begin() == ".."
    ) {
        throw std::runtime_error(
            "TAR entry escapes destination directory"
        );
    }

    return output;
}


void verifyDestinationParent(
    const fs::path& root,
    const fs::path& output
) {
    fs::create_directories(
        output.parent_path()
    );

    const fs::path canonicalRoot =
        fs::weakly_canonical(root);

    const fs::path canonicalParent =
        fs::weakly_canonical(
            output.parent_path()
        );

    const fs::path relative =
        canonicalParent.lexically_relative(
            canonicalRoot
        );

    if (
        relative.is_absolute() ||
        (
            !relative.empty() &&
            *relative.begin() == ".."
        )
    ) {
        throw std::runtime_error(
            "TAR destination parent escapes destination directory"
        );
    }

    if (fs::is_symlink(fs::symlink_status(output))) {
        throw std::runtime_error(
            "Refusing to overwrite a symbolic link"
        );
    }
}


void extractCurrentEntry(
    ReaderState& state,
    const std::string& destinationDirectory
) {
    if (!state.hasCurrentEntry) {
        throw std::runtime_error(
            "No current TAR entry"
        );
    }

    const fs::path root =
        fs::absolute(
            KirPath::fromUtf8(destinationDirectory)
        ).lexically_normal();

    fs::create_directories(root);

    const fs::path output =
        safeDestinationPath(
            destinationDirectory,
            state.entryName
        );

    if (state.entryIsDirectory) {
        fs::create_directories(output);

        checkArchiveStatus(
            state.archive.get(),
            archive_read_data_skip(
                state.archive.get()
            ),
            "Skip TAR directory data"
        );

        state.hasCurrentEntry = false;
        return;
    }

    verifyDestinationParent(
        root,
        output
    );

    std::ofstream file(
        output,
        std::ios::binary | std::ios::trunc
    );

    if (!file) {
        throw std::runtime_error(
            "Cannot create extracted file: " +
            KirPath::toUtf8(output)
        );
    }

    char buffer[65536];

    while (true) {
        const la_ssize_t count =
            archive_read_data(
                state.archive.get(),
                buffer,
                sizeof(buffer)
            );

        if (count == 0) {
            break;
        }

        if (count < 0) {
            const char* message =
                archive_error_string(
                    state.archive.get()
                );

            throw std::runtime_error(
                message != nullptr
                    ? message
                    : "Cannot read TAR entry data"
            );
        }

        file.write(
            buffer,
            static_cast<std::streamsize>(count)
        );

        if (!file) {
            throw std::runtime_error(
                "Cannot write extracted file"
            );
        }
    }

    state.hasCurrentEntry = false;
}


template <typename T, typename Action>
T safeTarOperation(
    const char* functionName,
    const T& fallback,
    Action&& action
) {
    lastTarError.clear();

    try {
        return action();
    }
    catch (const std::exception& error) {
        lastTarError =
            std::string(functionName) +
            ": " +
            error.what();

        return fallback;
    }
}

}


void registerRuntimeTar(Runtime& runtime) {
    runtime.registerFunction(
        "tarWriterOpen",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "tarWriterOpen"
            );

            const auto& path =
                getStringArgument(
                    arguments,
                    0,
                    "tarWriterOpen"
                );

            return safeTarOperation<KirSize>(
                "tarWriterOpen",
                KirSize{0},
                [&]() {
                    ArchiveWriter writer =
                        createWriter(path);

                    const std::int64_t handle =
                        nextHandle.fetch_add(1);

                    std::lock_guard<std::mutex> lock(
                        archiveMutex
                    );

                    writers.emplace(
                        handle,
                        std::move(writer)
                    );

                    return KirSize{handle};
                }
            );
        }
    );


    runtime.registerFunction(
        "tarWriterAddFile",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                3,
                "tarWriterAddFile"
            );

            const auto handle =
                getHandleArgument(
                    arguments,
                    0,
                    "tarWriterAddFile"
                );

            const auto& source =
                getStringArgument(
                    arguments,
                    1,
                    "tarWriterAddFile"
                );

            const auto& entryName =
                getStringArgument(
                    arguments,
                    2,
                    "tarWriterAddFile"
                );

            return safeTarOperation<bool>(
                "tarWriterAddFile",
                false,
                [&]() {
                    std::lock_guard<std::mutex> lock(
                        archiveMutex
                    );

                    const auto it = writers.find(handle);

                    if (it == writers.end()) {
                        throw std::runtime_error(
                            "Invalid TAR writer handle"
                        );
                    }

                    addFileEntry(
                        it->second.get(),
                        source,
                        entryName
                    );

                    return true;
                }
            );
        }
    );


    runtime.registerFunction(
        "tarWriterAddDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "tarWriterAddDirectory"
            );

            const auto handle =
                getHandleArgument(
                    arguments,
                    0,
                    "tarWriterAddDirectory"
                );

            const auto& entryName =
                getStringArgument(
                    arguments,
                    1,
                    "tarWriterAddDirectory"
                );

            return safeTarOperation<bool>(
                "tarWriterAddDirectory",
                false,
                [&]() {
                    std::lock_guard<std::mutex> lock(
                        archiveMutex
                    );

                    const auto it = writers.find(handle);

                    if (it == writers.end()) {
                        throw std::runtime_error(
                            "Invalid TAR writer handle"
                        );
                    }

                    addDirectoryEntry(
                        it->second.get(),
                        entryName
                    );

                    return true;
                }
            );
        }
    );


    runtime.registerFunction(
        "tarWriterClose",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "tarWriterClose"
            );

            const auto handle =
                getHandleArgument(
                    arguments,
                    0,
                    "tarWriterClose"
                );

            return safeTarOperation<bool>(
                "tarWriterClose",
                false,
                [&]() {
                    std::lock_guard<std::mutex> lock(
                        archiveMutex
                    );

                    const auto it = writers.find(handle);

                    if (it == writers.end()) {
                        throw std::runtime_error(
                            "Invalid TAR writer handle"
                        );
                    }

                    checkArchiveStatus(
                        it->second.get(),
                        archive_write_close(
                            it->second.get()
                        ),
                        "Close TAR archive"
                    );

                    writers.erase(it);

                    return true;
                }
            );
        }
    );


    runtime.registerFunction(
        "tarReaderOpen",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "tarReaderOpen"
            );

            const auto& path =
                getStringArgument(
                    arguments,
                    0,
                    "tarReaderOpen"
                );

            return safeTarOperation<KirSize>(
                "tarReaderOpen",
                KirSize{0},
                [&]() {
                    ReaderState state;

                    state.archive =
                        createReader(path);

                    const std::int64_t handle =
                        nextHandle.fetch_add(1);

                    std::lock_guard<std::mutex> lock(
                        archiveMutex
                    );

                    readers.emplace(
                        handle,
                        std::move(state)
                    );

                    return KirSize{handle};
                }
            );
        }
    );


    runtime.registerFunction(
        "tarReaderNext",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "tarReaderNext"
            );

            const auto handle =
                getHandleArgument(
                    arguments,
                    0,
                    "tarReaderNext"
                );

            return safeTarOperation<bool>(
                "tarReaderNext",
                false,
                [&]() {
                    std::lock_guard<std::mutex> lock(
                        archiveMutex
                    );

                    const auto it = readers.find(handle);

                    if (it == readers.end()) {
                        throw std::runtime_error(
                            "Invalid TAR reader handle"
                        );
                    }

                    ReaderState& state = it->second;

                    struct archive_entry* entry = nullptr;

                    const int status =
                        archive_read_next_header(
                            state.archive.get(),
                            &entry
                        );

                    if (status == ARCHIVE_EOF) {
                        state.hasCurrentEntry = false;
                        return false;
                    }

                    checkArchiveStatus(
                        state.archive.get(),
                        status,
                        "Read TAR entry header"
                    );

                    const char* name =
                        archive_entry_pathname_utf8(entry);

                    if (name == nullptr) {
                        name =
                            archive_entry_pathname(entry);
                    }

                    if (name == nullptr) {
                        throw std::runtime_error(
                            "TAR entry has no pathname"
                        );
                    }

                    const auto type =
                        archive_entry_filetype(entry);

                    if (
                        type != AE_IFREG &&
                        type != AE_IFDIR
                    ) {
                        throw std::runtime_error(
                            "Unsupported TAR entry type"
                        );
                    }

                    const la_int64_t entrySize =
                        archive_entry_size(entry);

                    if (entrySize < 0) {
                        throw std::runtime_error(
                            "Invalid TAR entry size"
                        );
                    }

                    state.entryName = name;
                    state.entrySize = entrySize;
                    state.entryIsDirectory =
                        type == AE_IFDIR;
                    state.hasCurrentEntry = true;

                    return true;
                }
            );
        }
    );


    runtime.registerFunction(
        "tarReaderEntryName",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "tarReaderEntryName"
            );

            const auto handle =
                getHandleArgument(
                    arguments,
                    0,
                    "tarReaderEntryName"
                );

            return safeTarOperation<std::string>(
                "tarReaderEntryName",
                "",
                [&]() {
                    std::lock_guard<std::mutex> lock(
                        archiveMutex
                    );

                    const auto it = readers.find(handle);

                    if (
                        it == readers.end() ||
                        !it->second.hasCurrentEntry
                    ) {
                        throw std::runtime_error(
                            "No current TAR entry"
                        );
                    }

                    return it->second.entryName;
                }
            );
        }
    );


    runtime.registerFunction(
        "tarReaderEntrySize",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "tarReaderEntrySize"
            );

            const auto handle =
                getHandleArgument(
                    arguments,
                    0,
                    "tarReaderEntrySize"
                );

            return safeTarOperation<KirSize>(
                "tarReaderEntrySize",
                KirSize{0},
                [&]() {
                    std::lock_guard<std::mutex> lock(
                        archiveMutex
                    );

                    const auto it = readers.find(handle);

                    if (
                        it == readers.end() ||
                        !it->second.hasCurrentEntry
                    ) {
                        throw std::runtime_error(
                            "No current TAR entry"
                        );
                    }

                    return KirSize{
                        it->second.entrySize
                    };
                }
            );
        }
    );


    runtime.registerFunction(
        "tarReaderEntryIsDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "tarReaderEntryIsDirectory"
            );

            const auto handle =
                getHandleArgument(
                    arguments,
                    0,
                    "tarReaderEntryIsDirectory"
                );

            return safeTarOperation<bool>(
                "tarReaderEntryIsDirectory",
                false,
                [&]() {
                    std::lock_guard<std::mutex> lock(
                        archiveMutex
                    );

                    const auto it = readers.find(handle);

                    if (
                        it == readers.end() ||
                        !it->second.hasCurrentEntry
                    ) {
                        throw std::runtime_error(
                            "No current TAR entry"
                        );
                    }

                    return it->second.entryIsDirectory;
                }
            );
        }
    );


    runtime.registerFunction(
        "tarReaderExtractCurrent",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "tarReaderExtractCurrent"
            );

            const auto handle =
                getHandleArgument(
                    arguments,
                    0,
                    "tarReaderExtractCurrent"
                );

            const auto& destination =
                getStringArgument(
                    arguments,
                    1,
                    "tarReaderExtractCurrent"
                );

            return safeTarOperation<bool>(
                "tarReaderExtractCurrent",
                false,
                [&]() {
                    std::lock_guard<std::mutex> lock(
                        archiveMutex
                    );

                    const auto it = readers.find(handle);

                    if (it == readers.end()) {
                        throw std::runtime_error(
                            "Invalid TAR reader handle"
                        );
                    }

                    extractCurrentEntry(
                        it->second,
                        destination
                    );

                    return true;
                }
            );
        }
    );


    runtime.registerFunction(
        "tarReaderSkip",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "tarReaderSkip"
            );

            const auto handle =
                getHandleArgument(
                    arguments,
                    0,
                    "tarReaderSkip"
                );

            return safeTarOperation<bool>(
                "tarReaderSkip",
                false,
                [&]() {
                    std::lock_guard<std::mutex> lock(
                        archiveMutex
                    );

                    const auto it = readers.find(handle);

                    if (
                        it == readers.end() ||
                        !it->second.hasCurrentEntry
                    ) {
                        throw std::runtime_error(
                            "No current TAR entry"
                        );
                    }

                    checkArchiveStatus(
                        it->second.archive.get(),
                        archive_read_data_skip(
                            it->second.archive.get()
                        ),
                        "Skip TAR entry"
                    );

                    it->second.hasCurrentEntry = false;

                    return true;
                }
            );
        }
    );


    runtime.registerFunction(
        "tarReaderClose",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "tarReaderClose"
            );

            const auto handle =
                getHandleArgument(
                    arguments,
                    0,
                    "tarReaderClose"
                );

            std::lock_guard<std::mutex> lock(
                archiveMutex
            );

            readers.erase(handle);

            return KirSize{0};
        }
    );


    runtime.registerFunction(
        "tarLastError",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "tarLastError"
            );

            return lastTarError;
        }
    );
}