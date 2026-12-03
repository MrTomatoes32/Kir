#include "runtime.hpp"
#include "path.hpp"

#include <archive.h>
#include <archive_entry.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstdint>
#include <limits>

namespace {

namespace fs = std::filesystem;

std::string lastGzipError;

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
            " argument(s), received " +
            std::to_string(arguments.size())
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
            " expects a string argument at index " +
            std::to_string(index)
        );
    }

    return *value;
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
            (
                message != nullptr
                    ? message
                    : "unknown archive error"
            )
        );
    }
}

ArchiveReader openGzipReader(
    const std::string& path
) {
    ArchiveReader reader(
        archive_read_new()
    );

    if (!reader) {
        throw std::runtime_error(
            "Cannot allocate GZIP reader"
        );
    }

    checkArchiveStatus(
        reader.get(),
        archive_read_support_filter_gzip(
            reader.get()
        ),
        "Enable GZIP filter"
    );

    checkArchiveStatus(
        reader.get(),
        archive_read_support_format_raw(
            reader.get()
        ),
        "Enable RAW format"
    );

    const std::string utf8Path =
        KirPath::toUtf8(KirPath::fromUtf8(path));

    checkArchiveStatus(
        reader.get(),
        archive_read_open_filename(
            reader.get(),
            utf8Path.c_str(),
            65536
        ),
        "Open GZIP file"
    );

    return reader;
}

ArchiveWriter createGzipWriter(
    const std::string& path
) {
    ArchiveWriter writer(
        archive_write_new()
    );

    if (!writer) {
        throw std::runtime_error(
            "Cannot allocate GZIP writer"
        );
    }

    checkArchiveStatus(
        writer.get(),
        archive_write_add_filter_gzip(
            writer.get()
        ),
        "Enable GZIP compression"
    );

    checkArchiveStatus(
        writer.get(),
        archive_write_set_format_raw(
            writer.get()
        ),
        "Enable RAW format"
    );

    const std::string utf8Path =
        KirPath::toUtf8(KirPath::fromUtf8(path));

    checkArchiveStatus(
        writer.get(),
        archive_write_open_filename(
            writer.get(),
            utf8Path.c_str()
        ),
        "Create GZIP file"
    );

    return writer;
}

void prepareDestination(
    const fs::path& destination
) {
    const fs::path parent =
        destination.parent_path();

    if (!parent.empty()) {
        fs::create_directories(parent);
    }
}

void compressFileImpl(
    const std::string& sourcePath,
    const std::string& destinationPath
) {
    const fs::path source =
        KirPath::fromUtf8(sourcePath);

    const fs::path destination =
        KirPath::fromUtf8(destinationPath);

    if (!fs::is_regular_file(source)) {
        throw std::runtime_error(
            "Source is not a regular file"
        );
    }

    if (
        fs::absolute(source).lexically_normal() ==
        fs::absolute(destination).lexically_normal()
    ) {
        throw std::runtime_error(
            "Source and destination paths must be different"
        );
    }

    prepareDestination(destination);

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

    ArchiveWriter writer =
        createGzipWriter(destinationPath);

    struct archive_entry* entry =
        archive_entry_new();

    if (entry == nullptr) {
        throw std::runtime_error(
            "Cannot allocate GZIP entry"
        );
    }

    const std::string entryName =
        KirPath::toUtf8(source.filename());

    archive_entry_set_pathname(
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

    const auto fileSize =
        fs::file_size(source);

    if (
        fileSize >
        static_cast<std::uintmax_t>(
            std::numeric_limits<la_int64_t>::max()
        )
    ) {
        archive_entry_free(entry);

        throw std::runtime_error(
            "Source file is too large"
        );
    }

    archive_entry_set_size(
        entry,
        static_cast<la_int64_t>(fileSize)
    );

    const int headerStatus =
        archive_write_header(
            writer.get(),
            entry
        );

    archive_entry_free(entry);

    checkArchiveStatus(
        writer.get(),
        headerStatus,
        "Write GZIP header"
    );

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

        const la_ssize_t written =
            archive_write_data(
                writer.get(),
                buffer,
                static_cast<std::size_t>(count)
            );

        if (written < 0) {
            const char* message =
                archive_error_string(writer.get());

            throw std::runtime_error(
                message != nullptr
                    ? message
                    : "Cannot write GZIP data"
            );
        }

        if (written != count) {
            throw std::runtime_error(
                "Incomplete GZIP write"
            );
        }
    }

    if (input.bad()) {
        throw std::runtime_error(
            "Error reading source file"
        );
    }

    checkArchiveStatus(
        writer.get(),
        archive_write_close(writer.get()),
        "Close GZIP file"
    );
}

void decompressFileImpl(
    const std::string& sourcePath,
    const std::string& destinationPath
) {
    const fs::path source =
        KirPath::fromUtf8(sourcePath);

    const fs::path destination =
        KirPath::fromUtf8(destinationPath);

    if (!fs::is_regular_file(source)) {
        throw std::runtime_error(
            "GZIP source is not a regular file"
        );
    }

    if (
        fs::absolute(source).lexically_normal() ==
        fs::absolute(destination).lexically_normal()
    ) {
        throw std::runtime_error(
            "Source and destination paths must be different"
        );
    }

    prepareDestination(destination);

    ArchiveReader reader =
        openGzipReader(sourcePath);

    struct archive_entry* entry = nullptr;

    const int headerStatus =
        archive_read_next_header(
            reader.get(),
            &entry
        );

    if (headerStatus != ARCHIVE_OK) {
        const char* message =
            archive_error_string(reader.get());

        throw std::runtime_error(
            message != nullptr
                ? message
                : "Invalid or empty GZIP file"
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
                reader.get(),
                buffer,
                sizeof(buffer)
            );

        if (count == 0) {
            break;
        }

        if (count < 0) {
            const char* message =
                archive_error_string(reader.get());

            throw std::runtime_error(
                message != nullptr
                    ? message
                    : "Cannot decompress GZIP data"
            );
        }

        output.write(
            buffer,
            static_cast<std::streamsize>(count)
        );

        if (!output) {
            throw std::runtime_error(
                "Cannot write decompressed data"
            );
        }
    }

    output.close();

    if (!output) {
        throw std::runtime_error(
            "Error closing destination file"
        );
    }
}

template <typename Action>
bool safeGzipOperation(
    const char* functionName,
    Action&& action
) {
    lastGzipError.clear();

    try {
        action();
        return true;
    }
    catch (const std::exception& error) {
        lastGzipError =
            std::string(functionName) +
            ": " +
            error.what();

        return false;
    }
}

}

void registerRuntimeGzip(Runtime& runtime) {
    runtime.registerFunction(
        "gzipCompressFile",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "gzipCompressFile"
            );

            const auto& source =
                getStringArgument(
                    arguments,
                    0,
                    "gzipCompressFile"
                );

            const auto& destination =
                getStringArgument(
                    arguments,
                    1,
                    "gzipCompressFile"
                );

            return safeGzipOperation(
                "gzipCompressFile",
                [&]() {
                    compressFileImpl(
                        source,
                        destination
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "gzipDecompressFile",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                2,
                "gzipDecompressFile"
            );

            const auto& source =
                getStringArgument(
                    arguments,
                    0,
                    "gzipDecompressFile"
                );

            const auto& destination =
                getStringArgument(
                    arguments,
                    1,
                    "gzipDecompressFile"
                );

            return safeGzipOperation(
                "gzipDecompressFile",
                [&]() {
                    decompressFileImpl(
                        source,
                        destination
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "gzipLastError",
        [](
            VM&,
            const std::vector<RegisterValue>& arguments
        ) -> RegisterValue {
            checkArgumentCount(
                arguments,
                0,
                "gzipLastError"
            );

            return lastGzipError;
        }
    );
}