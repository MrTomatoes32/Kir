#pragma once

#include "bytecode.hpp"
#include "tree.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct ModuleInfo {
    std::string moduleName;
    std::vector<FunctionInfo> functions;
    std::vector<ClassInfo> classes;
    std::vector<EnumInfo> enums;
};

class ModuleLoader {
public:
    explicit ModuleLoader(
        std::filesystem::path sourceRoot
    );

    Program& load(
        const std::filesystem::path& entryFile
    );

    const std::unordered_map<
        std::string,
        std::unique_ptr<Program>
    >& getModules() const;

    const std::unordered_map<
        std::string,
        ModuleInfo
    >& getBinaryModules() const;

    const std::filesystem::path& getSourceRoot() const;

private:
    std::filesystem::path sourceRoot;

    std::unordered_map<
        std::string,
        std::unique_ptr<Program>
    > modules;
    
    std::unordered_map<
        std::string,
        ModuleInfo
    > binaryModules;

    std::unordered_map<
        std::string,
        std::string
    > filePackages;

    std::vector<std::string> loadingStack;

    std::filesystem::path resolveModulePath(
        const std::string& importPath
    ) const;

    std::string normalizeModuleName(
        const std::filesystem::path& path
    ) const;

    std::unique_ptr<Program> parseFile(
        const std::filesystem::path& path
    );
    
    ModuleInfo loadBinaryModule(
        const std::filesystem::path& path
    );

    void loadImports(
        Program& program
    );

    void loadSamePackage(
        Program& program,
        const std::filesystem::path& path
    );

    void validatePackage(
        const Program& program,
        const std::filesystem::path& path
    ) const;

    void validateImport(
        const ImportDeclaration& import
    ) const;

    static std::string packageFromPath(
        const std::filesystem::path& path
    );

    static std::string normalizePath(
        const std::filesystem::path& path
    );
};