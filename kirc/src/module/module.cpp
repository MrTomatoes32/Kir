#include "module.hpp"

#include "lexer.hpp"
#include "parser.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

static ModuleInfo createModuleInfo(
    const Program& program,
    const std::string& moduleName
) {
    ModuleInfo info;

    info.moduleName =
        moduleName;

    for (
        const auto& statement :
        program.statements
    ) {
        if (
            const auto* function =
                dynamic_cast<
                    const FunctionDeclaration*
                >(statement.get())
        ) {
            FunctionInfo functionInfo;

            functionInfo.name =
                function->name;

            functionInfo.parameterCount =
                static_cast<std::uint8_t>(
                    function->parameters.size()
                );

            functionInfo.isExtern =
                function->isExtern;

            functionInfo.externLibraryPath =
                function->externLibraryPath;

            functionInfo.parameterTypes.reserve(
                function->parameters.size()
            );

            for (
                const auto& parameter :
                function->parameters
            ) {
                functionInfo.parameterTypes.push_back(
                    parameter.type
                );
            }

            functionInfo.hasReturnType =
                function->hasReturnType;

            if (function->hasReturnType) {
                functionInfo.returnType =
                    function->returnType;
            }

            functionInfo.specializationKey =
                function->name;

            info.functions.push_back(
                std::move(functionInfo)
            );

            continue;
        }

        if (
            const auto* externLibrary =
                dynamic_cast<
                    const ExternLibraryDeclaration*
                >(statement.get())
        ) {
            for (
                const auto& function :
                externLibrary->functions
            ) {
                if (function == nullptr) {
                    continue;
                }

                FunctionInfo functionInfo;

                functionInfo.name =
                    function->name;

                functionInfo.parameterCount =
                    static_cast<std::uint8_t>(
                        function->parameters.size()
                    );

                functionInfo.isExtern =
                    true;

                functionInfo.externLibraryPath =
                    externLibrary->path;

                functionInfo.parameterTypes.reserve(
                    function->parameters.size()
                );

                for (
                    const auto& parameter :
                    function->parameters
                ) {
                    functionInfo.parameterTypes.push_back(
                        parameter.type
                    );
                }

                functionInfo.hasReturnType =
                    function->hasReturnType;

                if (function->hasReturnType) {
                    functionInfo.returnType =
                        function->returnType;
                }

                functionInfo.specializationKey =
                    function->name;

                info.functions.push_back(
                    std::move(functionInfo)
                );
            }

            continue;
        }

        if (
            const auto* classDeclaration =
                dynamic_cast<
                    const ClassDeclaration*
                >(statement.get())
        ) {
            ClassInfo classInfo;

            classInfo.name =
                classDeclaration->name;

            classInfo.genericArguments.reserve(
                classDeclaration->genericParameters.size()
            );

            std::uint16_t fieldIndex = 0;

            for (
                const auto& field :
                classDeclaration->fields
            ) {
                if (field == nullptr) {
                    continue;
                }

                FieldInfo fieldInfo;

                fieldInfo.name =
                    field->name;

                fieldInfo.index =
                    fieldIndex++;

                fieldInfo.type =
                    field->type;

                classInfo.fields.push_back(
                    fieldInfo
                );

                classInfo.fieldIndices.emplace(
                    fieldInfo.name,
                    fieldInfo.index
                );
            }

            classInfo.specializationKey =
                classDeclaration->name;

            info.classes.push_back(
                std::move(classInfo)
            );

            for (
                const auto& method :
                classDeclaration->methods
            ) {
                if (method == nullptr) {
                    continue;
                }

                FunctionInfo functionInfo;

                functionInfo.name =
                    method->name;

                functionInfo.parameterCount =
                    static_cast<std::uint8_t>(
                        method->parameters.size() + 1
                    );

                functionInfo.parameterTypes.push_back(
                    Type{
                        ValueType::Object,
                        false,
                        false,
                        classDeclaration->name
                    }
                );

                for (
                    const auto& parameter :
                    method->parameters
                ) {
                    functionInfo.parameterTypes.push_back(
                        parameter.type
                    );
                }

                functionInfo.hasReturnType =
                    method->hasReturnType;

                if (method->hasReturnType) {
                    functionInfo.returnType =
                        method->returnType;
                }

                functionInfo.specializationKey =
                    classDeclaration->name +
                    "::" +
                    method->name;

                info.functions.push_back(
                    std::move(functionInfo)
                );
            }

            continue;
        }

        if (
            const auto* enumDeclaration =
                dynamic_cast<
                    const EnumDeclaration*
                >(statement.get())
        ) {
            EnumInfo enumInfo;

            enumInfo.name =
                enumDeclaration->name;

            std::uint16_t fieldIndex = 0;

            for (
                const auto& field :
                enumDeclaration->fields
            ) {
                if (field == nullptr) {
                    continue;
                }

                FieldInfo fieldInfo;

                fieldInfo.name =
                    field->name;

                fieldInfo.index =
                    fieldIndex++;

                fieldInfo.type =
                    field->type;

                enumInfo.fields.push_back(
                    fieldInfo
                );

                enumInfo.fieldIndices.emplace(
                    fieldInfo.name,
                    fieldInfo.index
                );
            }

            std::uint16_t constantIndex = 0;

            for (
                const auto& constant :
                enumDeclaration->constants
            ) {
                EnumConstantInfo constantInfo;

                constantInfo.name =
                    constant.name;

                constantInfo.index =
                    constantIndex++;

                enumInfo.constants.push_back(
                    constantInfo
                );

                enumInfo.constantIndices.emplace(
                    constantInfo.name,
                    constantInfo.index
                );
            }

            info.enums.push_back(
                std::move(enumInfo)
            );

            if (
                enumDeclaration->constructor !=
                nullptr
            ) {
                const auto& constructor =
                    enumDeclaration->constructor;

                FunctionInfo functionInfo;

                functionInfo.name =
                    constructor->name;

                functionInfo.parameterCount =
                    static_cast<std::uint8_t>(
                        constructor->parameters.size() + 1
                    );

                functionInfo.parameterTypes.push_back(
                    Type{
                        ValueType::Object,
                        false,
                        false,
                        enumDeclaration->name
                    }
                );

                for (
                    const auto& parameter :
                    constructor->parameters
                ) {
                    functionInfo.parameterTypes.push_back(
                        parameter.type
                    );
                }

                functionInfo.specializationKey =
                    enumDeclaration->name +
                    "::" +
                    constructor->name;

                info.functions.push_back(
                    std::move(functionInfo)
                );
            }

            for (
                const auto& method :
                enumDeclaration->methods
            ) {
                if (method == nullptr) {
                    continue;
                }

                FunctionInfo functionInfo;

                functionInfo.name =
                    method->name;

                functionInfo.parameterCount =
                    static_cast<std::uint8_t>(
                        method->parameters.size() + 1
                    );

                functionInfo.parameterTypes.push_back(
                    Type{
                        ValueType::Object,
                        false,
                        false,
                        enumDeclaration->name
                    }
                );

                for (
                    const auto& parameter :
                    method->parameters
                ) {
                    functionInfo.parameterTypes.push_back(
                        parameter.type
                    );
                }

                functionInfo.hasReturnType =
                    method->hasReturnType;

                if (method->hasReturnType) {
                    functionInfo.returnType =
                        method->returnType;
                }

                functionInfo.specializationKey =
                    enumDeclaration->name +
                    "::" +
                    method->name;

                info.functions.push_back(
                    std::move(functionInfo)
                );
            }
        }
    }

    return info;
}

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

const std::unordered_map<
    std::string,
    ModuleInfo
>& ModuleLoader::getModuleInfos() const {
    return moduleInfos;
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
    moduleInfos.clear();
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

    if (
        absolutePath.extension() != ".kir"
    ) {
        throw std::runtime_error(
            "Entry module must be a .kir source file: " +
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

        moduleInfos[moduleName] =
            createModuleInfo(
                *program,
                moduleName
            );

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

    if (path.extension() != ".kir") {
        throw std::runtime_error(
            "Cannot parse non-source module: " +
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
            if (
                importedPath.extension() == ".bkir"
            ) {
                throw std::runtime_error(
                    "Precompiled module metadata loading "
                    "is not implemented yet: " +
                    importedPath.string()
                );
            }

            auto importedProgram =
                parseFile(importedPath);

            validatePackage(
                *importedProgram,
                importedPath
            );

            filePackages[moduleName] =
                importedProgram->packageName;

            moduleInfos[moduleName] =
                createModuleInfo(
                    *importedProgram,
                    moduleName
                );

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

        moduleInfos[moduleName] =
            createModuleInfo(
                *samePackageProgram,
                moduleName
            );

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