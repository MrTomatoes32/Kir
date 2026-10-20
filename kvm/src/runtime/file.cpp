#include "runtime.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;

std::string lastFileError;

struct DirectoryState {
    fs::directory_iterator iterator;
    fs::directory_iterator end;
    bool started = false;
    bool currentValid = false;
};

std::unordered_map<std::int64_t, DirectoryState> directories;
std::int64_t nextDirectoryHandle = 1;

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
    const auto* value = std::get_if<std::string>(&arguments.at(index));
    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) + " expects a string argument"
        );
    }
    return *value;
}

std::int64_t getSizeArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value = std::get_if<KirSize>(&arguments.at(index));
    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) + " expects a size argument"
        );
    }
    if (value->value < 0) {
        throw std::runtime_error(
            std::string(functionName) + " does not accept a negative value"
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
    clearFileError();
    try {
        return action();
    } catch (const std::exception& error) {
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
            std::string(functionName) + " received an invalid directory handle"
        );
    }

    const auto iterator = directories.find(handle);
    if (iterator == directories.end()) {
        throw std::runtime_error(
            std::string(functionName) + " received an unknown or closed directory handle"
        );
    }

    return iterator->second;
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

} // namespace

void registerRuntimeFile(Runtime& runtime) {
    runtime.registerFunction(
        "fileExists",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileExists");
            const auto& path = getStringArgument(arguments, 0, "fileExists");
            return safeFileOperation<bool>("fileExists", false, [&]() {
                return fs::exists(fs::path(path));
            });
        }
    );

    runtime.registerFunction(
        "fileIsFile",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileIsFile");
            const auto& path = getStringArgument(arguments, 0, "fileIsFile");
            return safeFileOperation<bool>("fileIsFile", false, [&]() {
                return fs::is_regular_file(fs::path(path));
            });
        }
    );

    runtime.registerFunction(
        "fileIsDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileIsDirectory");
            const auto& path = getStringArgument(arguments, 0, "fileIsDirectory");
            return safeFileOperation<bool>("fileIsDirectory", false, [&]() {
                return fs::is_directory(fs::path(path));
            });
        }
    );

    runtime.registerFunction(
        "fileIsReadable",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileIsReadable");
            const auto& path = getStringArgument(arguments, 0, "fileIsReadable");
            return safeFileOperation<bool>("fileIsReadable", false, [&]() {
                const fs::file_status status = fs::status(fs::path(path));
                if (!fs::exists(status)) {
                    return false;
                }
                return permissionReadable(status.permissions());
            });
        }
    );

    runtime.registerFunction(
        "fileIsWritable",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileIsWritable");
            const auto& path = getStringArgument(arguments, 0, "fileIsWritable");
            return safeFileOperation<bool>("fileIsWritable", false, [&]() {
                const fs::file_status status = fs::status(fs::path(path));
                if (!fs::exists(status)) {
                    return false;
                }
                return permissionWritable(status.permissions());
            });
        }
    );

    runtime.registerFunction(
        "fileSize",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileSize");
            const auto& path = getStringArgument(arguments, 0, "fileSize");
            return safeFileOperation<KirSize>("fileSize", KirSize{0}, [&]() {
                const std::uintmax_t value = fs::file_size(fs::path(path));
                if (value > static_cast<std::uintmax_t>(
                                std::numeric_limits<std::int64_t>::max())) {
                    throw std::runtime_error("file size exceeds Kir size range");
                }
                return KirSize{static_cast<std::int64_t>(value)};
            });
        }
    );

    runtime.registerFunction(
        "fileReadText",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileReadText");
            const auto& path = getStringArgument(arguments, 0, "fileReadText");
            return safeFileOperation<std::string>("fileReadText", std::string{}, [&]() {
                std::ifstream input(fs::path(path), std::ios::binary);
                if (!input) {
                    throw std::runtime_error("cannot open file for reading");
                }
                std::ostringstream contents;
                contents << input.rdbuf();
                if (input.bad()) {
                    throw std::runtime_error("error while reading file");
                }
                return contents.str();
            });
        }
    );

    runtime.registerFunction(
        "fileWriteText",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileWriteText");
            const auto& path = getStringArgument(arguments, 0, "fileWriteText");
            const auto& content = getStringArgument(arguments, 1, "fileWriteText");
            return safeFileOperation<bool>("fileWriteText", false, [&]() {
                std::ofstream output(fs::path(path), std::ios::binary | std::ios::trunc);
                if (!output) {
                    throw std::runtime_error("cannot open file for writing");
                }
                output.write(content.data(), static_cast<std::streamsize>(content.size()));
                output.close();
                if (!output) {
                    throw std::runtime_error("error while writing file");
                }
                return true;
            });
        }
    );

    runtime.registerFunction(
        "fileAppendText",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileAppendText");
            const auto& path = getStringArgument(arguments, 0, "fileAppendText");
            const auto& content = getStringArgument(arguments, 1, "fileAppendText");
            return safeFileOperation<bool>("fileAppendText", false, [&]() {
                std::ofstream output(fs::path(path), std::ios::binary | std::ios::app);
                if (!output) {
                    throw std::runtime_error("cannot open file for appending");
                }
                output.write(content.data(), static_cast<std::streamsize>(content.size()));
                output.close();
                if (!output) {
                    throw std::runtime_error("error while appending to file");
                }
                return true;
            });
        }
    );

    runtime.registerFunction(
        "fileCreateFile",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileCreateFile");
            const auto& path = getStringArgument(arguments, 0, "fileCreateFile");
            return safeFileOperation<bool>("fileCreateFile", false, [&]() {
                std::ofstream output(fs::path(path), std::ios::binary | std::ios::app);
                if (!output) {
                    throw std::runtime_error("cannot create file");
                }
                output.close();
                if (!output) {
                    throw std::runtime_error("error while closing created file");
                }
                return true;
            });
        }
    );

    runtime.registerFunction(
        "fileCreateDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileCreateDirectory");
            const auto& path = getStringArgument(arguments, 0, "fileCreateDirectory");
            return safeFileOperation<bool>("fileCreateDirectory", false, [&]() {
                return fs::create_directory(fs::path(path));
            });
        }
    );

    runtime.registerFunction(
        "fileCreateDirectories",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileCreateDirectories");
            const auto& path = getStringArgument(arguments, 0, "fileCreateDirectories");
            return safeFileOperation<bool>("fileCreateDirectories", false, [&]() {
                return fs::create_directories(fs::path(path));
            });
        }
    );

    runtime.registerFunction(
        "fileDelete",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileDelete");
            const auto& path = getStringArgument(arguments, 0, "fileDelete");
            return safeFileOperation<bool>("fileDelete", false, [&]() {
                return fs::remove(fs::path(path));
            });
        }
    );

    runtime.registerFunction(
        "fileCopy",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileCopy");
            const auto& source = getStringArgument(arguments, 0, "fileCopy");
            const auto& destination = getStringArgument(arguments, 1, "fileCopy");
            return safeFileOperation<bool>("fileCopy", false, [&]() {
                return fs::copy_file(
                    fs::path(source), fs::path(destination),
                    fs::copy_options::overwrite_existing
                );
            });
        }
    );

    runtime.registerFunction(
        "fileMove",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileMove");
            const auto& source = getStringArgument(arguments, 0, "fileMove");
            const auto& destination = getStringArgument(arguments, 1, "fileMove");
            return safeFileOperation<bool>("fileMove", false, [&]() {
                fs::rename(fs::path(source), fs::path(destination));
                return true;
            });
        }
    );

    runtime.registerFunction(
        "fileAbsolutePath",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileAbsolutePath");
            const auto& path = getStringArgument(arguments, 0, "fileAbsolutePath");
            return safeFileOperation<std::string>("fileAbsolutePath", std::string{}, [&]() {
                return fs::absolute(fs::path(path)).lexically_normal().string();
            });
        }
    );

    runtime.registerFunction(
        "fileParentPath",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileParentPath");
            const auto& path = getStringArgument(arguments, 0, "fileParentPath");
            return safeFileOperation<std::string>("fileParentPath", std::string{}, [&]() {
                return fs::path(path).parent_path().string();
            });
        }
    );

    runtime.registerFunction(
        "fileName",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileName");
            const auto& path = getStringArgument(arguments, 0, "fileName");
            return safeFileOperation<std::string>("fileName", std::string{}, [&]() {
                return fs::path(path).filename().string();
            });
        }
    );

    runtime.registerFunction(
        "fileExtension",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileExtension");
            const auto& path = getStringArgument(arguments, 0, "fileExtension");
            return safeFileOperation<std::string>("fileExtension", std::string{}, [&]() {
                return fs::path(path).extension().string();
            });
        }
    );

    runtime.registerFunction(
        "fileStem",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileStem");
            const auto& path = getStringArgument(arguments, 0, "fileStem");
            return safeFileOperation<std::string>("fileStem", std::string{}, [&]() {
                return fs::path(path).stem().string();
            });
        }
    );

    runtime.registerFunction(
        "fileJoinPath",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "fileJoinPath");
            const auto& directory = getStringArgument(arguments, 0, "fileJoinPath");
            const auto& name = getStringArgument(arguments, 1, "fileJoinPath");
            return safeFileOperation<std::string>("fileJoinPath", std::string{}, [&]() {
                return (fs::path(directory) / fs::path(name)).lexically_normal().string();
            });
        }
    );

    runtime.registerFunction(
        "fileLastError",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 0, "fileLastError");
            return lastFileError;
        }
    );

    runtime.registerFunction(
        "fileOpenDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileOpenDirectory");
            const auto& path = getStringArgument(arguments, 0, "fileOpenDirectory");
            return safeFileOperation<KirSize>("fileOpenDirectory", KirSize{0}, [&]() {
                if (nextDirectoryHandle <= 0 ||
                    nextDirectoryHandle == std::numeric_limits<std::int64_t>::max()) {
                    throw std::runtime_error("directory handle limit exceeded");
                }

                DirectoryState state;
                state.iterator = fs::directory_iterator(fs::path(path));
                state.started = false;
                state.currentValid = false;

                const std::int64_t handle = nextDirectoryHandle++;
                const auto [iterator, inserted] = directories.emplace(handle, std::move(state));
                if (!inserted) {
                    throw std::runtime_error("failed to allocate directory handle");
                }
                return KirSize{handle};
            });
        }
    );

    runtime.registerFunction(
        "fileDirectoryNext",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileDirectoryNext");
            const std::int64_t handle = getSizeArgument(arguments, 0, "fileDirectoryNext");
            return safeFileOperation<bool>("fileDirectoryNext", false, [&]() {
                DirectoryState& directory = getDirectory(handle, "fileDirectoryNext");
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
            });
        }
    );

    runtime.registerFunction(
        "fileDirectoryEntryName",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileDirectoryEntryName");
            const std::int64_t handle = getSizeArgument(arguments, 0, "fileDirectoryEntryName");
            return safeFileOperation<std::string>("fileDirectoryEntryName", std::string{}, [&]() {
                DirectoryState& directory = getDirectory(handle, "fileDirectoryEntryName");
                if (!directory.currentValid || directory.iterator == directory.end) {
                    throw std::runtime_error("there is no current directory entry; call next() first");
                }
                return directory.iterator->path().filename().string();
            });
        }
    );

    runtime.registerFunction(
        "fileDirectoryEntryIsFile",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileDirectoryEntryIsFile");
            const std::int64_t handle = getSizeArgument(arguments, 0, "fileDirectoryEntryIsFile");
            return safeFileOperation<bool>("fileDirectoryEntryIsFile", false, [&]() {
                DirectoryState& directory = getDirectory(handle, "fileDirectoryEntryIsFile");
                if (!directory.currentValid || directory.iterator == directory.end) {
                    throw std::runtime_error("there is no current directory entry; call next() first");
                }
                return directory.iterator->is_regular_file();
            });
        }
    );

    runtime.registerFunction(
        "fileDirectoryEntryIsDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileDirectoryEntryIsDirectory");
            const std::int64_t handle = getSizeArgument(arguments, 0, "fileDirectoryEntryIsDirectory");
            return safeFileOperation<bool>("fileDirectoryEntryIsDirectory", false, [&]() {
                DirectoryState& directory = getDirectory(handle, "fileDirectoryEntryIsDirectory");
                if (!directory.currentValid || directory.iterator == directory.end) {
                    throw std::runtime_error("there is no current directory entry; call next() first");
                }
                return directory.iterator->is_directory();
            });
        }
    );

    runtime.registerFunction(
        "fileCloseDirectory",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "fileCloseDirectory");
            const std::int64_t handle = getSizeArgument(arguments, 0, "fileCloseDirectory");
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
}
