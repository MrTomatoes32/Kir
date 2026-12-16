#pragma once

#include "path.hpp"

#include <archive.h>
#include <archive_entry.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <system_error>

namespace KirStdlibArchive {

namespace fs = std::filesystem;

inline fs::path getKirHomePath() {
#ifdef _WIN32
    const wchar_t* value = _wgetenv(L"KIR_HOME");

    if (value == nullptr || *value == L'\0') {
        return {};
    }

    return fs::path(value);
#else
    const char* value = std::getenv("KIR_HOME");

    if (value == nullptr || *value == '\0') {
        return {};
    }

    return KirPath::fromUtf8(value);
#endif
}

inline std::string normalizeEntryName(const char* rawName) {
    if (rawName == nullptr) {
        throw std::runtime_error("Kir standard library archive contains an invalid entry name");
    }

    std::string name(rawName);
    std::replace(name.begin(), name.end(), '\\', '/');

    if (name.empty() || name.front() == '/' || (name.size() >= 2 && name[1] == ':')) {
        throw std::runtime_error("Kir standard library archive contains an absolute path");
    }

    const fs::path relative = KirPath::fromUtf8(name);

    if (relative.is_absolute() || relative.has_root_name() || relative.has_root_directory()) {
        throw std::runtime_error("Kir standard library archive contains an invalid path");
    }

    for (const fs::path& component : relative) {
        if (component == ".." || component == ".") {
            throw std::runtime_error("Kir standard library archive contains a path traversal entry");
        }
    }

    return KirPath::toGenericUtf8(relative.lexically_normal());
}

inline void extractArchive(const fs::path& archivePath, const fs::path& destination) {
    archive* reader = archive_read_new();

    if (reader == nullptr) {
        throw std::runtime_error("Cannot allocate Kir standard library ZIP reader");
    }

    archive_read_support_filter_all(reader);
    archive_read_support_format_zip(reader);

    const std::string archiveFilename = KirPath::toUtf8(archivePath);

    if (archive_read_open_filename(reader, archiveFilename.c_str(), 10240) != ARCHIVE_OK) {
        const char* rawMessage = archive_error_string(reader);
        const std::string message = rawMessage != nullptr ? rawMessage : "Unknown ZIP error";
        archive_read_free(reader);
        throw std::runtime_error("Cannot open Kir standard library archive '" + archiveFilename + "': " + message);
    }

    try {
        archive_entry* entry = nullptr;
        int status = ARCHIVE_OK;

        while ((status = archive_read_next_header(reader, &entry)) == ARCHIVE_OK) {
            const char* rawName = archive_entry_pathname_utf8(entry);
            if (rawName == nullptr) {
                rawName = archive_entry_pathname(entry);
            }

            const std::string entryName = normalizeEntryName(rawName);
            const fs::path outputPath = destination / KirPath::fromUtf8(entryName);
            const auto fileType = archive_entry_filetype(entry);

            if (fileType == AE_IFDIR) {
                fs::create_directories(outputPath);
                archive_read_data_skip(reader);
                continue;
            }

            if (fileType != AE_IFREG) {
                throw std::runtime_error("Unsupported entry in Kir standard library archive: " + entryName);
            }

            fs::create_directories(outputPath.parent_path());
            if (fs::exists(outputPath)) {
                throw std::runtime_error("Duplicate entry in Kir standard library archive: " + entryName);
            }

            std::ofstream output(outputPath, std::ios::binary | std::ios::out);
            if (!output) {
                throw std::runtime_error("Cannot create extracted standard library file: " + KirPath::toUtf8(outputPath));
            }

            char buffer[16384];
            for (;;) {
                const la_ssize_t bytesRead = archive_read_data(reader, buffer, sizeof(buffer));
                if (bytesRead == 0) {
                    break;
                }
                if (bytesRead < 0) {
                    const char* rawMessage = archive_error_string(reader);
                    throw std::runtime_error("Cannot extract '" + entryName + "': " + (rawMessage != nullptr ? rawMessage : "ZIP read error"));
                }

                output.write(buffer, static_cast<std::streamsize>(bytesRead));
                if (!output) {
                    throw std::runtime_error("Cannot write extracted standard library file: " + KirPath::toUtf8(outputPath));
                }
            }

            output.close();
            if (!output) {
                throw std::runtime_error("Cannot finish extracted standard library file: " + KirPath::toUtf8(outputPath));
            }
        }

        if (status != ARCHIVE_EOF) {
            const char* rawMessage = archive_error_string(reader);
            throw std::runtime_error("Cannot read Kir standard library archive: " + std::string(rawMessage != nullptr ? rawMessage : "Unknown ZIP error"));
        }
    }
    catch (...) {
        archive_read_free(reader);
        throw;
    }

    archive_read_free(reader);
}

inline fs::path getStdlibRoot() {
    const fs::path kirHome = getKirHomePath();
    if (kirHome.empty()) {
        return {};
    }

    const fs::path archivePath = kirHome / "lib" / "kir.kl";
    std::error_code error;
    if (!fs::is_regular_file(archivePath, error) || error) {
        return {};
    }

    const fs::path cacheRoot = kirHome / "cache" / "kir_stdlib";
    const fs::path markerPath = cacheRoot / ".kir-stdlib-cache";
    const auto archiveSize = fs::file_size(archivePath, error);
    if (error) {
        throw std::runtime_error("Cannot read Kir standard library archive size: " + error.message());
    }

    const auto archiveTime = fs::last_write_time(archivePath, error);
    if (error) {
        throw std::runtime_error("Cannot read Kir standard library archive timestamp: " + error.message());
    }

    const std::string marker = std::to_string(archiveSize) + "\n" + std::to_string(archiveTime.time_since_epoch().count()) + "\n";

    if (fs::is_regular_file(markerPath, error) && !error) {
        std::ifstream input(markerPath, std::ios::binary);
        std::string cachedMarker((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        if (input.good() || input.eof()) {
            if (cachedMarker == marker) {
                return cacheRoot;
            }
        }
    }

    fs::create_directories(cacheRoot.parent_path());
    const fs::path temporaryRoot = cacheRoot.string() + ".tmp";
    fs::remove_all(temporaryRoot, error);
    error.clear();
    fs::create_directories(temporaryRoot);

    try {
        extractArchive(archivePath, temporaryRoot);

        std::ofstream markerOutput(temporaryRoot / ".kir-stdlib-cache", std::ios::binary | std::ios::out | std::ios::trunc);
        markerOutput << marker;
        markerOutput.close();
        if (!markerOutput) {
            throw std::runtime_error("Cannot write Kir standard library cache marker");
        }

        fs::remove_all(cacheRoot, error);
        error.clear();
        fs::rename(temporaryRoot, cacheRoot);
    }
    catch (...) {
        fs::remove_all(temporaryRoot, error);
        throw;
    }

    return cacheRoot;
}

} // namespace KirStdlibArchive
