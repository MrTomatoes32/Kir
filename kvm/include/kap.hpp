#pragma once

#include <filesystem>

class KapPackage {
public:
    explicit KapPackage(
        const std::filesystem::path& archivePath
    );

    ~KapPackage();

    KapPackage(const KapPackage&) = delete;
    KapPackage& operator=(const KapPackage&) = delete;

    KapPackage(KapPackage&&) = delete;
    KapPackage& operator=(KapPackage&&) = delete;

    const std::filesystem::path& entryPoint() const;

    std::filesystem::path nativeLibraryDirectory() const;

private:
    std::filesystem::path temporaryDirectory;
    std::filesystem::path entry;
};