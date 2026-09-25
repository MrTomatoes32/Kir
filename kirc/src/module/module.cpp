#include "module.hpp"

#include "lexer.hpp"
#include "parser.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

ModuleLoader::ModuleLoader(
    std::filesystem::path sourceRoot
)
    : sourceRoot(
        std::filesystem::absolute(
            std::move(sourceRoot)
        ).lexically_normal()
    ) {
}

const std::unordered_map<
    std::string,
    std::unique_ptr<Program>
>& ModuleLoader::getModules() const {
    return modules;
}

const std::filesystem::path&
ModuleLoader::getSourceRoot() const {
    return sourceRoot;
}

Program&
ModuleLoader::load(
    const std::filesystem::path& entryFile
) {
    modules.clear();
    filePackages.clear();
    loadingStack.clear();

    std::filesystem::path absolutePath;

    if (entryFile.is_absolute()) {
        absolutePath =
            entryFile.lexically_normal();
    }
    else {
        absolutePath =
            (sourceRoot / entryFile)
                .lexically_normal();
    }

    const std::string moduleName =
        normalizeModuleName(absolutePath);

    if (!std::filesystem::exists(absolutePath)) {
        throw std::runtime_error(
            "Entry module file not found: " +
            absolutePath.string()
        );
    }

    if (!std::filesystem::is_regular_file(absolutePath)) {
        throw std::runtime_error(
            "Entry module path is not a file: " +
            absolutePath.string()
        );
    }

    loadingStack.push_back(moduleName);

    try {
        auto program =
            parseFile(absolutePath);

        validatePackage(
            *program,
            absolutePath
        );

        filePackages[moduleName] =
            program->packageName;

        loadImports(*program);

        auto [iterator, inserted] =
            modules.emplace(
                moduleName,
                std::move(program)
            );

        if (!inserted) {
            throw std::runtime_error(
                "Module is already loaded: " +
                absolutePath.string()
            );
        }

        loadingStack.pop_back();

        return *iterator->second;
    }
    catch (...) {
        loadingStack.pop_back();
        throw;
    }
}

std::filesystem::path
ModuleLoader::resolveModulePath(
    const std::string& importPath
) const {
    if (importPath.empty()) {
        throw std::runtime_error(
            "Import path cannot be empty"
        );
    }

    std::filesystem::path path =
        sourceRoot;

    std::size_t start = 0;

    while (start < importPath.size()) {
        const std::size_t separator =
            importPath.find('/', start);

        const std::size_t length =
            separator == std::string::npos
                ? importPath.size() - start
                : separator - start;

        if (length == 0) {
            throw std::runtime_error(
                "Invalid import path: " +
                importPath
            );
        }

        const std::string component =
            importPath.substr(
                start,
                length
            );

        if (
            component == "." ||
            component == ".."
        ) {
            throw std::runtime_error(
                "Invalid import path: " +
                importPath
            );
        }

        path /= component;

        if (separator == std::string::npos) {
            break;
        }

        start =
            separator + 1;
    }

    return resolveModuleCandidate(path);
}

std::filesystem::path
ModuleLoader::resolveModuleCandidate(
    const std::filesystem::path& path
) const {
    if (!path.extension().empty()) {
        if (
            path.extension() != ".kir" &&
            path.extension() != ".bkir"
        ) {
            throw std::runtime_error(
                "Unsupported module extension: " +
                path.extension().string()
            );
        }

        if (
            std::filesystem::is_regular_file(path)
        ) {
            return path.lexically_normal();
        }

        throw std::runtime_error(
            "Module file not found: " +
            path.string()
        );
    }

    const std::filesystem::path sourcePath =
        path.string() + ".kir";

    if (
        std::filesystem::is_regular_file(
            sourcePath
        )
    ) {
        return sourcePath.lexically_normal();
    }

    const std::filesystem::path binaryPath =
        path.string() + ".bkir";

    if (
        std::filesystem::is_regular_file(
            binaryPath
        )
    ) {
        return binaryPath.lexically_normal();
    }

    throw std::runtime_error(
        "Module file not found: " +
        path.string()
    );
}

std::string
ModuleLoader::normalizeModuleName(
    const std::filesystem::path& path
) const {
    return normalizePath(
        std::filesystem::absolute(
            path
        )
    );
}

std::unique_ptr<Program>
ModuleLoader::parseFile(
    const std::filesystem::path& path
) {
    if (!std::filesystem::exists(path)) {
        throw std::runtime_error(
            "Module file not found: " +
            path.string()
        );
    }

    if (!std::filesystem::is_regular_file(path)) {
        throw std::runtime_error(
            "Module path is not a file: " +
            path.string()
        );
    }

    std::ifstream input(
        path,
        std::ios::binary
    );

    if (!input) {
        throw std::runtime_error(
            "Cannot open module file: " +
            path.string()
        );
    }

    std::ostringstream source;

    source << input.rdbuf();

    const std::string sourceText =
        source.str();

    Lexer lexer(sourceText);

    const std::vector<Token> tokens =
        lexer.tokenize();

    Parser parser(tokens);

    return parser.parse();
}

void ModuleLoader::loadImports(
    Program& program
) {
    for (
        const std::unique_ptr<ImportDeclaration>& import :
        program.imports
    ) {
        validateImport(*import);

        const std::filesystem::path importedPath =
            resolveModulePath(
                import->path
            );

        const std::string moduleName =
            normalizeModuleName(
                importedPath
            );

        if (
            std::find(
                loadingStack.begin(),
                loadingStack.end(),
                moduleName
            ) != loadingStack.end()
        ) {
            throw std::runtime_error(
                "Circular module import: " +
                import->path
            );
        }

        if (
            modules.find(moduleName) !=
            modules.end()
        ) {
            continue;
        }

        loadingStack.push_back(
            moduleName
        );

        try {
            auto importedProgram =
                parseFile(importedPath);

            validatePackage(
                *importedProgram,
                importedPath
            );

            filePackages[moduleName] =
                importedProgram->packageName;

            loadImports(
                *importedProgram
            );

            modules.emplace(
                moduleName,
                std::move(importedProgram)
            );

            loadingStack.pop_back();
        }
        catch (...) {
            loadingStack.pop_back();
            throw;
        }
    }
}

void ModuleLoader::loadSamePackage(
    Program& program,
    const std::filesystem::path& path
) {
    const std::filesystem::path directory =
        path.parent_path();

    for (
        const std::filesystem::directory_entry& entry :
        std::filesystem::directory_iterator(directory)
    ) {
        if (!entry.is_regular_file()) {
            continue;
        }

        const std::filesystem::path candidate =
            entry.path();

        if (
            candidate.extension() != ".kir"
        ) {
            continue;
        }

        const std::string moduleName =
            normalizeModuleName(candidate);

        const std::string currentModuleName =
            normalizeModuleName(path);

        if (moduleName == currentModuleName) {
            continue;
        }

        if (
            modules.find(moduleName) !=
            modules.end()
        ) {
            continue;
        }

        if (
            std::find(
                loadingStack.begin(),
                loadingStack.end(),
                moduleName
            ) != loadingStack.end()
        ) {
            continue;
        }

        auto samePackageProgram =
            parseFile(candidate);

        validatePackage(
            *samePackageProgram,
            candidate
        );

        if (
            samePackageProgram->packageName !=
            program.packageName
        ) {
            continue;
        }

        filePackages[moduleName] =
            samePackageProgram->packageName;

        loadingStack.push_back(
            moduleName
        );

        try {
            loadImports(
                *samePackageProgram
            );

            loadSamePackage(
                *samePackageProgram,
                candidate
            );

            modules.emplace(
                moduleName,
                std::move(samePackageProgram)
            );

            loadingStack.pop_back();
        }
        catch (...) {
            loadingStack.pop_back();
            throw;
        }
    }
}

void ModuleLoader::validatePackage(
    const Program& program,
    const std::filesystem::path& path
) const {
    const std::filesystem::path absolutePath =
        std::filesystem::absolute(
            path
        ).lexically_normal();

    if (program.packageName.empty()) {
        return;
    }

    std::size_t start = 0;

    while (start < program.packageName.size()) {
        const std::size_t separator =
            program.packageName.find(
                '.',
                start
            );

        const std::size_t length =
            separator == std::string::npos
                ? program.packageName.size() - start
                : separator - start;

        if (length == 0) {
            throw std::runtime_error(
                "Invalid package declaration in '" +
                absolutePath.string() +
                "'"
            );
        }

        const std::string component =
            program.packageName.substr(
                start,
                length
            );

        if (
            component == "." ||
            component == ".." ||
            component.find('/') !=
                std::string::npos ||
            component.find('\\') !=
                std::string::npos
        ) {
            throw std::runtime_error(
                "Invalid package declaration '" +
                program.packageName +
                "' in '" +
                absolutePath.string() +
                "'"
            );
        }

        if (separator == std::string::npos) {
            break;
        }

        start = separator + 1;
    }
}

void ModuleLoader::validateImport(
    const ImportDeclaration& import
) const {
    if (import.path.empty()) {
        throw std::runtime_error(
            "Import path cannot be empty"
        );
    }

    if (
        import.path.front() == '/' ||
        import.path.back() == '/'
    ) {
        throw std::runtime_error(
            "Invalid import path: " +
            import.path
        );
    }

    if (
        import.path.find("//") !=
        std::string::npos
    ) {
        throw std::runtime_error(
            "Invalid import path: " +
            import.path
        );
    }

    if (
        import.path.find('\\') !=
        std::string::npos
    ) {
        throw std::runtime_error(
            "Invalid import path: " +
            import.path
        );
    }

    std::size_t start = 0;

    while (start < import.path.size()) {
        const std::size_t separator =
            import.path.find('/', start);

        const std::size_t length =
            separator == std::string::npos
                ? import.path.size() - start
                : separator - start;

        const std::string component =
            import.path.substr(
                start,
                length
            );

        if (
            component.empty() ||
            component == "." ||
            component == ".."
        ) {
            throw std::runtime_error(
                "Invalid import path: " +
                import.path
            );
        }

        if (separator == std::string::npos) {
            break;
        }

        start = separator + 1;
    }
}

std::string
ModuleLoader::packageFromPath(
    const std::filesystem::path& path
) {
    std::filesystem::path parent =
        path.parent_path();

    if (
        parent.empty() ||
        parent == "."
    ) {
        return "";
    }

    std::ostringstream output;

    bool first = true;

    for (
        const auto& component :
        parent
    ) {
        const std::string value =
            component.string();

        if (
            value.empty() ||
            value == "."
        ) {
            continue;
        }

        if (!first) {
            output << '.';
        }

        output << value;

        first = false;
    }

    return output.str();
}

std::string
ModuleLoader::normalizePath(
    const std::filesystem::path& path
) {
    return path
        .lexically_normal()
        .generic_string();
}