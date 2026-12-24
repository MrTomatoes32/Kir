#include "runtime.hpp"
#include "path.hpp"

#include <memory>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {

namespace fs = std::filesystem;

std::string lastFileError;
std::mutex fileStateMutex;

struct DirectoryState {
    fs::directory_iterator iterator;
    fs::directory_iterator end;
    bool started = false;
    bool currentValid = false;
};

std::unordered_map<std::int64_t, DirectoryState> directories;
std::int64_t nextDirectoryHandle = 1;

struct FileStreamState {
    fs::path path;
    std::fstream stream;
    std::mutex mutex;
    bool readable = false;
    bool writable = false;
    bool eof = false;
    bool lastRead = false;
    bool lastWrite = false;
};

std::mutex fileStreamMutex;

std::unordered_map<
    std::int64_t,
    std::shared_ptr<FileStreamState>
> fileStreams;

std::int64_t nextFileStreamHandle = 1;

void clearFileError() {
    lastFileError.clear();
}

void setFileError(
    const std::string& functionName,
    const std::string& message
) {
    lastFileError = functionName + ": " + message;
}

void checkArgumentCount(
    const std::vector<RegisterValue>& arguments,
    std::size_t expected,
    const char* functionName
) {
    if (arguments.size() != expected) {
        throw std::runtime_error(
            std::string(functionName) + " expects " +
            std::to_string(expected) + " argument(s)"
        );
    }
}

const std::string& getStringArgument(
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

std::int64_t getSizeArgument(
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
            " does not accept a negative value"
        );
    }

    return value->value;
}

template <typename T, typename Action>
T safeFileOperation(
    const char* functionName,
    const T& fallback,
    Action&& action
) {
    try {
        T result = action();

        {
            std::lock_guard<std::mutex> lock(fileStateMutex);
            clearFileError();
        }

        return result;
    } catch (const std::exception& error) {
        std::lock_guard<std::mutex> lock(fileStateMutex);
        setFileError(functionName, error.what());
        return fallback;
    }
}

DirectoryState& getDirectory(
    std::int64_t handle,
    const char* functionName
) {
    if (handle <= 0) {
        throw std::runtime_error(
            std::string(functionName) +
            " received an invalid directory handle"
        );
    }

    const auto iterator = directories.find(handle);

    if (iterator == directories.end()) {
        throw std::runtime_error(
            std::string(functionName) +
            " received an unknown or closed directory handle"
        );
    }

    return iterator->second;
}

std::shared_ptr<FileStreamState> getFileStream(
    std::int64_t handle,
    const char* functionName
) {
    if (handle <= 0) {
        throw std::runtime_error(
            std::string(functionName) +
            " received an invalid file stream handle"
        );
    }

    std::lock_guard<std::mutex> lock(fileStreamMutex);

    const auto iterator = fileStreams.find(handle);

    if (iterator == fileStreams.end()) {
        throw std::runtime_error(
            std::string(functionName) +
            " received an unknown or closed file stream handle"
        );
    }

    return iterator->second;
}

void prepareFileStreamRead(
    FileStreamState& state,
    const char* functionName
) {
    if (!state.stream.is_open()) {
        throw std::runtime_error(
            std::string(functionName) +
            " received a closed file stream"
        );
    }

    if (!state.readable) {
        throw std::runtime_error(
            std::string(functionName) +
            " file stream is not readable"
        );
    }

    if (state.lastWrite) {
        state.stream.flush();

        if (!state.stream) {
            throw std::runtime_error(
                "cannot flush file stream before reading"
            );
        }

        const std::streampos position =
            state.stream.tellp();

        if (position == std::streampos(-1)) {
            throw std::runtime_error(
                "cannot determine file stream position"
            );
        }

        state.stream.seekg(position);

        if (!state.stream) {
            throw std::runtime_error(
                "cannot synchronize file stream before reading"
            );
        }
    } else {
        state.stream.clear();
    }
}

void prepareFileStreamWrite(
    FileStreamState& state,
    const char* functionName
) {
    if (!state.stream.is_open()) {
        throw std::runtime_error(
            std::string(functionName) +
            " received a closed file stream"
        );
    }

    if (!state.writable) {
        throw std::runtime_error(
            std::string(functionName) +
            " file stream is not writable"
        );
    }

    if (state.lastRead) {
        state.stream.clear();

        const std::streampos position =
            state.stream.tellg();

        if (position == std::streampos(-1)) {
            throw std::runtime_error(
                "cannot determine file stream position"
            );
        }

        state.stream.seekp(position);

        if (!state.stream) {
            throw std::runtime_error(
                "cannot synchronize file stream before writing"
            );
        }
    } else {
        state.stream.clear();
    }
}

bool hasPermission(
    const fs::perms permissions,
    fs::perms requested
) {
    return (permissions & requested) != fs::perms::none;
}

bool permissionReadable(fs::perms permissions) {
    return hasPermission(permissions, fs::perms::owner_read) ||
           hasPermission(permissions, fs::perms::group_read) ||
           hasPermission(permissions, fs::perms::others_read);
}

bool permissionWritable(fs::perms permissions) {
    return hasPermission(permissions, fs::perms::owner_write) ||
           hasPermission(permissions, fs::perms::group_write) ||
           hasPermission(permissions, fs::perms::others_write);
}

int createExclusiveFile(const fs::path& path) {
#ifdef _WIN32
    return _wopen(
        path.c_str(),
        _O_CREAT | _O_EXCL | _O_WRONLY | _O_BINARY,
        _S_IREAD | _S_IWRITE
    );
#else
    return ::open(
        path.c_str(),
        O_CREAT | O_EXCL | O_WRONLY,
        0666
    );
#endif
}

void closeFileDescriptor(int descriptor) {
#ifdef _WIN32
    _close(descriptor);
#else
    ::close(descriptor);
#endif
}

bool isHiddenPath(const fs::path& path) {
    const std::string name =
        KirPath::toUtf8(path.filename());

    return !name.empty() && name.front() == '.';
}

bool isEmptyPath(const fs::path& path) {
    const fs::file_status status =
        fs::status(path);

    if (fs::is_regular_file(status)) {
        return fs::file_size(path) == 0;
    }

    if (fs::is_directory(status)) {
        return fs::directory_iterator(path) ==
               fs::directory_iterator();
    }

    return false;
}

std::int64_t getLastModified(const fs::path& path) {
    const fs::file_time_type fileTime =
        fs::last_write_time(path);

    const auto fileClockNow =
        fs::file_time_type::clock::now();

    const auto systemClockNow =
        std::chrono::system_clock::now();

    const auto systemTime =
        systemClockNow +
        std::chrono::duration_cast<
            std::chrono::system_clock::duration
        >(
            fileTime - fileClockNow
        );

    return std::chrono::duration_cast<
        std::chrono::seconds
    >(
        systemTime.time_since_epoch()
    ).count();
}

} // namespace

void registerRuntimeFile(Runtime& runtime) {
    runtime.registerFunction(
        "fileExists",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileExists");

            const auto& path =
                getStringArgument(arguments, 0, "fileExists");

            return safeFileOperation<bool>(
                "fileExists",
                false,
                [&]() {
                    return fs::exists(
                        KirPath::fromUtf8(path)
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileIsFile",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileIsFile");

            const auto& path =
                getStringArgument(arguments, 0, "fileIsFile");

            return safeFileOperation<bool>(
                "fileIsFile",
                false,
                [&]() {
                    return fs::is_regular_file(
                        KirPath::fromUtf8(path)
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileIsDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileIsDirectory");

            const auto& path =
                getStringArgument(arguments, 0, "fileIsDirectory");

            return safeFileOperation<bool>(
                "fileIsDirectory",
                false,
                [&]() {
                    return fs::is_directory(
                        KirPath::fromUtf8(path)
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileIsReadable",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileIsReadable");

            const auto& path =
                getStringArgument(arguments, 0, "fileIsReadable");

            return safeFileOperation<bool>(
                "fileIsReadable",
                false,
                [&]() {
                    const fs::file_status status =
                        fs::status(
                            KirPath::fromUtf8(path)
                        );

                    if (!fs::exists(status)) {
                        return false;
                    }

                    return permissionReadable(
                        status.permissions()
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileIsWritable",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileIsWritable");

            const auto& path =
                getStringArgument(arguments, 0, "fileIsWritable");

            return safeFileOperation<bool>(
                "fileIsWritable",
                false,
                [&]() {
                    const fs::file_status status =
                        fs::status(
                            KirPath::fromUtf8(path)
                        );

                    if (!fs::exists(status)) {
                        return false;
                    }

                    return permissionWritable(
                        status.permissions()
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileIsEmpty",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileIsEmpty");

            const auto& path =
                getStringArgument(arguments, 0, "fileIsEmpty");

            return safeFileOperation<bool>(
                "fileIsEmpty",
                false,
                [&]() {
                    return isEmptyPath(
                        KirPath::fromUtf8(path)
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileIsHidden",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileIsHidden");

            const auto& path =
                getStringArgument(arguments, 0, "fileIsHidden");

            return safeFileOperation<bool>(
                "fileIsHidden",
                false,
                [&]() {
                    const fs::path filePath =
                        KirPath::fromUtf8(path);

                    if (!fs::exists(filePath)) {
                        return false;
                    }

                    return isHiddenPath(filePath);
                }
            );
        }
    );

    runtime.registerFunction(
        "fileIsSymbolicLink",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileIsSymbolicLink");

            const auto& path =
                getStringArgument(arguments, 0, "fileIsSymbolicLink");

            return safeFileOperation<bool>(
                "fileIsSymbolicLink",
                false,
                [&]() {
                    return fs::is_symlink(
                        fs::symlink_status(
                            KirPath::fromUtf8(path)
                        )
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileSize",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileSize");

            const auto& path =
                getStringArgument(arguments, 0, "fileSize");

            return safeFileOperation<KirSize>(
                "fileSize",
                KirSize{0},
                [&]() {
                    const std::uintmax_t value =
                        fs::file_size(
                            KirPath::fromUtf8(path)
                        );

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
        }
    );

    runtime.registerFunction(
        "fileLastModified",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileLastModified");

            const auto& path =
                getStringArgument(arguments, 0, "fileLastModified");

            return safeFileOperation<std::int64_t>(
                "fileLastModified",
                0,
                [&]() {
                    return getLastModified(
                        KirPath::fromUtf8(path)
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileReadText",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileReadText");

            const auto& path =
                getStringArgument(arguments, 0, "fileReadText");

            return safeFileOperation<std::string>(
                "fileReadText",
                std::string{},
                [&]() {
                    std::ifstream input(
                        KirPath::fromUtf8(path),
                        std::ios::binary
                    );

                    if (!input) {
                        throw std::runtime_error(
                            "cannot open file for reading"
                        );
                    }

                    std::ostringstream contents;
                    contents << input.rdbuf();

                    if (input.bad()) {
                        throw std::runtime_error(
                            "error while reading file"
                        );
                    }

                    return contents.str();
                }
            );
        }
    );

    runtime.registerFunction(
        "fileWriteText",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileWriteText");

            const auto& path =
                getStringArgument(arguments, 0, "fileWriteText");

            const auto& content =
                getStringArgument(arguments, 1, "fileWriteText");

            return safeFileOperation<bool>(
                "fileWriteText",
                false,
                [&]() {
                    std::ofstream output(
                        KirPath::fromUtf8(path),
                        std::ios::binary | std::ios::trunc
                    );

                    if (!output) {
                        throw std::runtime_error(
                            "cannot open file for writing"
                        );
                    }

                    output.write(
                        content.data(),
                        static_cast<std::streamsize>(content.size())
                    );

                    output.close();

                    if (!output) {
                        throw std::runtime_error(
                            "error while writing file"
                        );
                    }

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileAppendText",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileAppendText");

            const auto& path =
                getStringArgument(arguments, 0, "fileAppendText");

            const auto& content =
                getStringArgument(arguments, 1, "fileAppendText");

            return safeFileOperation<bool>(
                "fileAppendText",
                false,
                [&]() {
                    std::ofstream output(
                        KirPath::fromUtf8(path),
                        std::ios::binary | std::ios::app
                    );

                    if (!output) {
                        throw std::runtime_error(
                            "cannot open file for appending"
                        );
                    }

                    output.write(
                        content.data(),
                        static_cast<std::streamsize>(content.size())
                    );

                    output.close();

                    if (!output) {
                        throw std::runtime_error(
                            "error while appending to file"
                        );
                    }

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileCreateNewFile",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileCreateNewFile");

            const auto& path =
                getStringArgument(arguments, 0, "fileCreateNewFile");

            return safeFileOperation<bool>(
                "fileCreateNewFile",
                false,
                [&]() {
                    const fs::path filePath =
                        KirPath::fromUtf8(path);

                    const int descriptor =
                        createExclusiveFile(filePath);

                    if (descriptor < 0) {
                        if (errno == EEXIST) {
                            return false;
                        }

                        throw std::system_error(
                            errno,
                            std::generic_category(),
                            "cannot create file"
                        );
                    }

                    closeFileDescriptor(descriptor);
                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileCreateFile",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileCreateFile");

            const auto& path =
                getStringArgument(arguments, 0, "fileCreateFile");

            return safeFileOperation<bool>(
                "fileCreateFile",
                false,
                [&]() {
                    std::ofstream output(
                        KirPath::fromUtf8(path),
                        std::ios::binary | std::ios::app
                    );

                    if (!output) {
                        throw std::runtime_error(
                            "cannot create file"
                        );
                    }

                    output.close();

                    if (!output) {
                        throw std::runtime_error(
                            "error while closing created file"
                        );
                    }

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileCreateDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileCreateDirectory");

            const auto& path =
                getStringArgument(arguments, 0, "fileCreateDirectory");

            return safeFileOperation<bool>(
                "fileCreateDirectory",
                false,
                [&]() {
                    return fs::create_directory(
                        KirPath::fromUtf8(path)
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileCreateDirectories",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileCreateDirectories");

            const auto& path =
                getStringArgument(arguments, 0, "fileCreateDirectories");

            return safeFileOperation<bool>(
                "fileCreateDirectories",
                false,
                [&]() {
                    return fs::create_directories(
                        KirPath::fromUtf8(path)
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileDelete",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileDelete");

            const auto& path =
                getStringArgument(arguments, 0, "fileDelete");

            return safeFileOperation<bool>(
                "fileDelete",
                false,
                [&]() {
                    return fs::remove(
                        KirPath::fromUtf8(path)
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileDeleteIfExists",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileDeleteIfExists");

            const auto& path =
                getStringArgument(arguments, 0, "fileDeleteIfExists");

            return safeFileOperation<bool>(
                "fileDeleteIfExists",
                false,
                [&]() {
                    return fs::remove(
                        KirPath::fromUtf8(path)
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileDeleteRecursively",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileDeleteRecursively");

            const auto& path =
                getStringArgument(arguments, 0, "fileDeleteRecursively");

            return safeFileOperation<bool>(
                "fileDeleteRecursively",
                false,
                [&]() {
                    return fs::remove_all(
                        KirPath::fromUtf8(path)
                    ) > 0;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileCopy",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileCopy");

            const auto& source =
                getStringArgument(arguments, 0, "fileCopy");

            const auto& destination =
                getStringArgument(arguments, 1, "fileCopy");

            return safeFileOperation<bool>(
                "fileCopy",
                false,
                [&]() {
                    return fs::copy_file(
                        KirPath::fromUtf8(source),
                        KirPath::fromUtf8(destination),
                        fs::copy_options::overwrite_existing
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileMove",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileMove");

            const auto& source =
                getStringArgument(arguments, 0, "fileMove");

            const auto& destination =
                getStringArgument(arguments, 1, "fileMove");

            return safeFileOperation<bool>(
                "fileMove",
                false,
                [&]() {
                    fs::rename(
                        KirPath::fromUtf8(source),
                        KirPath::fromUtf8(destination)
                    );

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileRename",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileRename");

            const auto& source =
                getStringArgument(arguments, 0, "fileRename");

            const auto& destination =
                getStringArgument(arguments, 1, "fileRename");

            return safeFileOperation<bool>(
                "fileRename",
                false,
                [&]() {
                    fs::rename(
                        KirPath::fromUtf8(source),
                        KirPath::fromUtf8(destination)
                    );

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileAbsolutePath",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileAbsolutePath");

            const auto& path =
                getStringArgument(arguments, 0, "fileAbsolutePath");

            return safeFileOperation<std::string>(
                "fileAbsolutePath",
                std::string{},
                [&]() {
                    return KirPath::toUtf8(
                        fs::absolute(
                            KirPath::fromUtf8(path)
                        ).lexically_normal()
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileNormalizePath",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileNormalizePath");

            const auto& path =
                getStringArgument(arguments, 0, "fileNormalizePath");

            return safeFileOperation<std::string>(
                "fileNormalizePath",
                std::string{},
                [&]() {
                    return KirPath::toUtf8(
                        KirPath::fromUtf8(path).lexically_normal()
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileRelativePath",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileRelativePath");

            const auto& path =
                getStringArgument(arguments, 0, "fileRelativePath");

            const auto& base =
                getStringArgument(arguments, 1, "fileRelativePath");

            return safeFileOperation<std::string>(
                "fileRelativePath",
                std::string{},
                [&]() {
                    return KirPath::toUtf8(
                        fs::relative(
                            KirPath::fromUtf8(path),
                            KirPath::fromUtf8(base)
                        )
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileIsAbsolute",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileIsAbsolute");

            const auto& path =
                getStringArgument(arguments, 0, "fileIsAbsolute");

            return safeFileOperation<bool>(
                "fileIsAbsolute",
                false,
                [&]() {
                    return KirPath::fromUtf8(path).is_absolute();
                }
            );
        }
    );

    runtime.registerFunction(
        "fileParentPath",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileParentPath");

            const auto& path =
                getStringArgument(arguments, 0, "fileParentPath");

            return safeFileOperation<std::string>(
                "fileParentPath",
                std::string{},
                [&]() {
                    return KirPath::toUtf8(
                        KirPath::fromUtf8(path).parent_path()
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileName",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileName");

            const auto& path =
                getStringArgument(arguments, 0, "fileName");

            return safeFileOperation<std::string>(
                "fileName",
                std::string{},
                [&]() {
                    return KirPath::toUtf8(
                        KirPath::fromUtf8(path).filename()
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileExtension",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileExtension");

            const auto& path =
                getStringArgument(arguments, 0, "fileExtension");

            return safeFileOperation<std::string>(
                "fileExtension",
                std::string{},
                [&]() {
                    return KirPath::toUtf8(
                        KirPath::fromUtf8(path).extension()
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileStem",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileStem");

            const auto& path =
                getStringArgument(arguments, 0, "fileStem");

            return safeFileOperation<std::string>(
                "fileStem",
                std::string{},
                [&]() {
                    return KirPath::toUtf8(
                        KirPath::fromUtf8(path).stem()
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileJoinPath",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileJoinPath");

            const auto& directory =
                getStringArgument(arguments, 0, "fileJoinPath");

            const auto& name =
                getStringArgument(arguments, 1, "fileJoinPath");

            return safeFileOperation<std::string>(
                "fileJoinPath",
                std::string{},
                [&]() {
                    return KirPath::toUtf8(
                        (
                            KirPath::fromUtf8(directory) /
                            KirPath::fromUtf8(name)
                        ).lexically_normal()
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileLastError",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 0, "fileLastError");

            std::lock_guard<std::mutex> lock(fileStateMutex);
            return lastFileError;
        }
    );

    runtime.registerFunction(
        "fileOpenDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileOpenDirectory");

            const auto& path =
                getStringArgument(arguments, 0, "fileOpenDirectory");

            return safeFileOperation<KirSize>(
                "fileOpenDirectory",
                KirSize{0},
                [&]() {
                    std::lock_guard<std::mutex> lock(fileStateMutex);

                    if (
                        nextDirectoryHandle <= 0 ||
                        nextDirectoryHandle ==
                            std::numeric_limits<std::int64_t>::max()
                    ) {
                        throw std::runtime_error(
                            "directory handle limit exceeded"
                        );
                    }

                    DirectoryState state;

                    state.iterator =
                        fs::directory_iterator(
                            KirPath::fromUtf8(path)
                        );

                    state.started = false;
                    state.currentValid = false;

                    const std::int64_t handle =
                        nextDirectoryHandle++;

                    const auto [iterator, inserted] =
                        directories.emplace(
                            handle,
                            std::move(state)
                        );

                    if (!inserted) {
                        throw std::runtime_error(
                            "failed to allocate directory handle"
                        );
                    }

                    return KirSize{handle};
                }
            );
        }
    );

    runtime.registerFunction(
        "fileDirectoryNext",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileDirectoryNext");

            const std::int64_t handle =
                getSizeArgument(arguments, 0, "fileDirectoryNext");

            return safeFileOperation<bool>(
                "fileDirectoryNext",
                false,
                [&]() {
                    std::lock_guard<std::mutex> lock(fileStateMutex);

                    DirectoryState& directory =
                        getDirectory(handle, "fileDirectoryNext");

                    if (directory.iterator == directory.end) {
                        directory.currentValid = false;
                        return false;
                    }

                    if (!directory.started) {
                        directory.started = true;
                        directory.currentValid = true;
                        return true;
                    }

                    ++directory.iterator;

                    if (directory.iterator == directory.end) {
                        directory.currentValid = false;
                        return false;
                    }

                    directory.currentValid = true;
                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileDirectoryEntryName",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "fileDirectoryEntryName"
            );

            const std::int64_t handle =
                getSizeArgument(
                    arguments,
                    0,
                    "fileDirectoryEntryName"
                );

            return safeFileOperation<std::string>(
                "fileDirectoryEntryName",
                std::string{},
                [&]() {
                    std::lock_guard<std::mutex> lock(fileStateMutex);

                    DirectoryState& directory =
                        getDirectory(
                            handle,
                            "fileDirectoryEntryName"
                        );

                    if (
                        !directory.currentValid ||
                        directory.iterator == directory.end
                    ) {
                        throw std::runtime_error(
                            "there is no current directory entry; call next() first"
                        );
                    }

                    return KirPath::toUtf8(
                        directory.iterator->path().filename()
                    );
                }
            );
        }
    );

    runtime.registerFunction(
        "fileDirectoryEntryIsFile",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "fileDirectoryEntryIsFile"
            );

            const std::int64_t handle =
                getSizeArgument(
                    arguments,
                    0,
                    "fileDirectoryEntryIsFile"
                );

            return safeFileOperation<bool>(
                "fileDirectoryEntryIsFile",
                false,
                [&]() {
                    std::lock_guard<std::mutex> lock(fileStateMutex);

                    DirectoryState& directory =
                        getDirectory(
                            handle,
                            "fileDirectoryEntryIsFile"
                        );

                    if (
                        !directory.currentValid ||
                        directory.iterator == directory.end
                    ) {
                        throw std::runtime_error(
                            "there is no current directory entry; call next() first"
                        );
                    }

                    return directory.iterator->is_regular_file();
                }
            );
        }
    );

    runtime.registerFunction(
        "fileDirectoryEntryIsDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(
                arguments,
                1,
                "fileDirectoryEntryIsDirectory"
            );

            const std::int64_t handle =
                getSizeArgument(
                    arguments,
                    0,
                    "fileDirectoryEntryIsDirectory"
                );

            return safeFileOperation<bool>(
                "fileDirectoryEntryIsDirectory",
                false,
                [&]() {
                    std::lock_guard<std::mutex> lock(fileStateMutex);

                    DirectoryState& directory =
                        getDirectory(
                            handle,
                            "fileDirectoryEntryIsDirectory"
                        );

                    if (
                        !directory.currentValid ||
                        directory.iterator == directory.end
                    ) {
                        throw std::runtime_error(
                            "there is no current directory entry; call next() first"
                        );
                    }

                    return directory.iterator->is_directory();
                }
            );
        }
    );

    runtime.registerFunction(
        "fileCloseDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileCloseDirectory");

            const std::int64_t handle =
                getSizeArgument(
                    arguments,
                    0,
                    "fileCloseDirectory"
                );

            std::lock_guard<std::mutex> lock(fileStateMutex);

            const auto iterator = directories.find(handle);

            if (iterator == directories.end()) {
                throw std::runtime_error(
                    "fileCloseDirectory received an unknown or closed directory handle"
                );
            }

            directories.erase(iterator);
            clearFileError();

            return NullValue{};
        }
    );

    runtime.registerFunction(
        "fileStreamOpen",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileStreamOpen");

            const auto& path =
                getStringArgument(arguments, 0, "fileStreamOpen");

            const auto& mode =
                getStringArgument(arguments, 1, "fileStreamOpen");

            return safeFileOperation<KirSize>(
                "fileStreamOpen",
                KirSize{0},
                [&]() {
                    auto state =
                        std::make_shared<FileStreamState>();

                    state->path = KirPath::fromUtf8(path);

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
                        flags |= std::ios::in |
                                 std::ios::out |
                                 std::ios::trunc;

                        state->readable = true;
                        state->writable = true;
                    } else if (mode == "a+") {
                        flags |= std::ios::in |
                                 std::ios::out |
                                 std::ios::app;

                        state->readable = true;
                        state->writable = true;
                    } else {
                        throw std::runtime_error(
                            "unsupported file stream mode: " + mode
                        );
                    }

                    state->stream.open(
                        state->path,
                        flags
                    );

                    if (!state->stream.is_open()) {
                        throw std::runtime_error(
                            "cannot open file stream"
                        );
                    }

                    std::lock_guard<std::mutex> lock(
                        fileStreamMutex
                    );

                    if (
                        nextFileStreamHandle <= 0 ||
                        nextFileStreamHandle ==
                            std::numeric_limits<std::int64_t>::max()
                    ) {
                        throw std::runtime_error(
                            "file stream handle limit exceeded"
                        );
                    }

                    const std::int64_t handle =
                        nextFileStreamHandle++;

                    const auto [iterator, inserted] =
                        fileStreams.emplace(
                            handle,
                            std::move(state)
                        );

                    if (!inserted) {
                        throw std::runtime_error(
                            "failed to allocate file stream handle"
                        );
                    }

                    return KirSize{handle};
                }
            );
        }
    );

    runtime.registerFunction(
        "fileStreamIsOpen",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileStreamIsOpen");

            const std::int64_t handle =
                getSizeArgument(arguments, 0, "fileStreamIsOpen");

            return safeFileOperation<bool>(
                "fileStreamIsOpen",
                false,
                [&]() {
                    const auto state =
                        getFileStream(handle, "fileStreamIsOpen");

                    std::lock_guard<std::mutex> lock(
                        state->mutex
                    );

                    return state->stream.is_open();
                }
            );
        }
    );

    runtime.registerFunction(
        "fileStreamRead",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileStreamRead");

            const std::int64_t handle =
                getSizeArgument(arguments, 0, "fileStreamRead");

            const std::int64_t count =
                getSizeArgument(arguments, 1, "fileStreamRead");

            return safeFileOperation<std::string>(
                "fileStreamRead",
                std::string{},
                [&]() {
                    if (
                        count >
                        static_cast<std::int64_t>(
                            std::numeric_limits<std::streamsize>::max()
                        )
                    ) {
                        throw std::runtime_error(
                            "read size exceeds stream limit"
                        );
                    }

                    const auto state =
                        getFileStream(handle, "fileStreamRead");

                    std::lock_guard<std::mutex> lock(
                        state->mutex
                    );

                    prepareFileStreamRead(
                        *state,
                        "fileStreamRead"
                    );

                    std::string result(
                        static_cast<std::size_t>(count),
                        '\0'
                    );

                    if (count == 0) {
                        return result;
                    }

                    state->stream.read(
                        result.data(),
                        static_cast<std::streamsize>(count)
                    );

                    const std::streamsize readCount =
                        state->stream.gcount();

                    if (state->stream.bad()) {
                        throw std::runtime_error(
                            "error while reading file stream"
                        );
                    }

                    state->eof = state->stream.eof();
                    state->lastRead = true;
                    state->lastWrite = false;

                    result.resize(
                        static_cast<std::size_t>(readCount)
                    );

                    return result;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileStreamReadLine",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileStreamReadLine");

            const std::int64_t handle =
                getSizeArgument(arguments, 0, "fileStreamReadLine");

            return safeFileOperation<std::string>(
                "fileStreamReadLine",
                std::string{},
                [&]() {
                    const auto state =
                        getFileStream(handle, "fileStreamReadLine");

                    std::lock_guard<std::mutex> lock(
                        state->mutex
                    );

                    prepareFileStreamRead(
                        *state,
                        "fileStreamReadLine"
                    );

                    std::string result;

                    std::getline(
                        state->stream,
                        result
                    );

                    if (state->stream.bad()) {
                        throw std::runtime_error(
                            "error while reading file stream line"
                        );
                    }

                    if (
                        state->stream.fail() &&
                        !state->stream.eof()
                    ) {
                        throw std::runtime_error(
                            "failed to read file stream line"
                        );
                    }

                    state->eof = state->stream.eof();
                    state->lastRead = true;
                    state->lastWrite = false;

                    return result;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileStreamReadAll",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileStreamReadAll");

            const std::int64_t handle =
                getSizeArgument(arguments, 0, "fileStreamReadAll");

            return safeFileOperation<std::string>(
                "fileStreamReadAll",
                std::string{},
                [&]() {
                    const auto state =
                        getFileStream(handle, "fileStreamReadAll");

                    std::lock_guard<std::mutex> lock(
                        state->mutex
                    );

                    prepareFileStreamRead(
                        *state,
                        "fileStreamReadAll"
                    );

                    std::ostringstream contents;

                    contents << state->stream.rdbuf();

                    if (contents.bad()) {
                        throw std::runtime_error(
                            "error while reading file stream"
                        );
                    }

                    state->eof = true;
                    state->lastRead = true;
                    state->lastWrite = false;

                    return contents.str();
                }
            );
        }
    );

    runtime.registerFunction(
        "fileStreamWrite",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileStreamWrite");

            const std::int64_t handle =
                getSizeArgument(arguments, 0, "fileStreamWrite");

            const auto& content =
                getStringArgument(arguments, 1, "fileStreamWrite");

            return safeFileOperation<bool>(
                "fileStreamWrite",
                false,
                [&]() {
                    const auto state =
                        getFileStream(handle, "fileStreamWrite");

                    std::lock_guard<std::mutex> lock(
                        state->mutex
                    );

                    prepareFileStreamWrite(
                        *state,
                        "fileStreamWrite"
                    );

                    state->stream.write(
                        content.data(),
                        static_cast<std::streamsize>(
                            content.size()
                        )
                    );

                    if (!state->stream) {
                        throw std::runtime_error(
                            "error while writing file stream"
                        );
                    }

                    state->eof = false;
                    state->lastRead = false;
                    state->lastWrite = true;

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileStreamSeek",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileStreamSeek");

            const std::int64_t handle =
                getSizeArgument(arguments, 0, "fileStreamSeek");

            const std::int64_t position =
                getSizeArgument(arguments, 1, "fileStreamSeek");

            return safeFileOperation<bool>(
                "fileStreamSeek",
                false,
                [&]() {
                    const auto state =
                        getFileStream(handle, "fileStreamSeek");

                    std::lock_guard<std::mutex> lock(
                        state->mutex
                    );

                    if (!state->stream.is_open()) {
                        throw std::runtime_error(
                            "file stream is closed"
                        );
                    }

                    const auto offset =
                        static_cast<std::streamoff>(position);

                    state->stream.clear();

                    if (state->readable) {
                        state->stream.seekg(
                            offset,
                            std::ios::beg
                        );

                        if (!state->stream) {
                            throw std::runtime_error(
                                "cannot seek file stream for reading"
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
                                "cannot seek file stream for writing"
                            );
                        }
                    }

                    state->eof = false;
                    state->lastRead = false;
                    state->lastWrite = false;

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileStreamTell",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileStreamTell");

            const std::int64_t handle =
                getSizeArgument(arguments, 0, "fileStreamTell");

            return safeFileOperation<KirSize>(
                "fileStreamTell",
                KirSize{0},
                [&]() {
                    const auto state =
                        getFileStream(handle, "fileStreamTell");

                    std::lock_guard<std::mutex> lock(
                        state->mutex
                    );

                    if (!state->stream.is_open()) {
                        throw std::runtime_error(
                            "file stream is closed"
                        );
                    }

                    state->stream.clear();

                    const std::streampos position =
                        state->lastWrite
                            ? state->stream.tellp()
                            : state->stream.tellg();

                    if (position == std::streampos(-1)) {
                        throw std::runtime_error(
                            "cannot determine file stream position"
                        );
                    }

                    const std::streamoff offset = position;

                    if (
                        offset < 0 ||
                        offset >
                            std::numeric_limits<std::int64_t>::max()
                    ) {
                        throw std::runtime_error(
                            "file stream position exceeds Kir size range"
                        );
                    }

                    return KirSize{
                        static_cast<std::int64_t>(offset)
                    };
                }
            );
        }
    );

    runtime.registerFunction(
        "fileStreamSize",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileStreamSize");

            const std::int64_t handle =
                getSizeArgument(arguments, 0, "fileStreamSize");

            return safeFileOperation<KirSize>(
                "fileStreamSize",
                KirSize{0},
                [&]() {
                    const auto state =
                        getFileStream(handle, "fileStreamSize");

                    std::lock_guard<std::mutex> lock(
                        state->mutex
                    );

                    if (!state->stream.is_open()) {
                        throw std::runtime_error(
                            "file stream is closed"
                        );
                    }

                    if (state->lastWrite) {
                        state->stream.flush();

                        if (!state->stream) {
                            throw std::runtime_error(
                                "cannot flush file stream"
                            );
                        }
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
        }
    );

    runtime.registerFunction(
        "fileStreamEof",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileStreamEof");

            const std::int64_t handle =
                getSizeArgument(arguments, 0, "fileStreamEof");

            return safeFileOperation<bool>(
                "fileStreamEof",
                false,
                [&]() {
                    const auto state =
                        getFileStream(handle, "fileStreamEof");

                    std::lock_guard<std::mutex> lock(
                        state->mutex
                    );

                    if (!state->stream.is_open()) {
                        throw std::runtime_error(
                            "file stream is closed"
                        );
                    }

                    return state->eof;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileStreamFlush",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileStreamFlush");

            const std::int64_t handle =
                getSizeArgument(arguments, 0, "fileStreamFlush");

            return safeFileOperation<bool>(
                "fileStreamFlush",
                false,
                [&]() {
                    const auto state =
                        getFileStream(handle, "fileStreamFlush");

                    std::lock_guard<std::mutex> lock(
                        state->mutex
                    );

                    if (!state->stream.is_open()) {
                        throw std::runtime_error(
                            "file stream is closed"
                        );
                    }

                    if (!state->writable) {
                        throw std::runtime_error(
                            "file stream is not writable"
                        );
                    }

                    state->stream.flush();

                    if (!state->stream) {
                        throw std::runtime_error(
                            "cannot flush file stream"
                        );
                    }

                    return true;
                }
            );
        }
    );

    runtime.registerFunction(
        "fileStreamClose",
        [](VM&, const std::vector<RegisterValue>& arguments)
            -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileStreamClose");

            const std::int64_t handle =
                getSizeArgument(arguments, 0, "fileStreamClose");

            return safeFileOperation<NullValue>(
                "fileStreamClose",
                NullValue{},
                [&]() {
                    std::shared_ptr<FileStreamState> state;

                    {
                        std::lock_guard<std::mutex> lock(
                            fileStreamMutex
                        );

                        const auto iterator =
                            fileStreams.find(handle);

                        if (iterator == fileStreams.end()) {
                            throw std::runtime_error(
                                "fileStreamClose received an unknown or closed handle"
                            );
                        }

                        state = iterator->second;
                        fileStreams.erase(iterator);
                    }

                    std::lock_guard<std::mutex> lock(
                        state->mutex
                    );

                    if (state->stream.is_open()) {
                        state->stream.close();
                    }

                    if (state->stream.fail()) {
                        throw std::runtime_error(
                            "error while closing file stream"
                        );
                    }

                    return NullValue{};
                }
            );
        }
    );
}