#include "module.hpp"

#include "lexer.hpp"
#include "parser.hpp"
#include "path.hpp"
#include "stdlib_archive.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <map>
#include <unordered_set>
#include <utility>

namespace {
    
std::uint8_t readUInt8(
    std::ifstream& input
) {
    std::uint8_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of BKIR file"
        );
    }

    return value;
}

std::uint16_t readUInt16(
    std::ifstream& input
) {
    std::uint16_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of BKIR file"
        );
    }

    return value;
}

std::uint32_t readUInt32(
    std::ifstream& input
) {
    std::uint32_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of BKIR file"
        );
    }

    return value;
}

std::int8_t readInt8(
    std::ifstream& input
) {
    std::int8_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of BKIR file"
        );
    }

    return value;
}

std::int16_t readInt16(
    std::ifstream& input
) {
    std::int16_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of BKIR file"
        );
    }

    return value;
}

std::int32_t readInt32(
    std::ifstream& input
) {
    std::int32_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of BKIR file"
        );
    }

    return value;
}

std::int64_t readInt64(
    std::ifstream& input
) {
    std::int64_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of BKIR file"
        );
    }

    return value;
}

std::uint64_t readUInt64(
    std::ifstream& input
) {
    std::uint64_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of BKIR file"
        );
    }

    return value;
}

double readDouble(
    std::ifstream& input
) {
    double value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of BKIR file"
        );
    }

    return value;
}

char32_t readChar32(
    std::ifstream& input
) {
    char32_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of BKIR file"
        );
    }

    return value;
}

std::string readString(
    std::ifstream& input
) {
    const std::uint32_t size =
        readUInt32(input);

    std::string value(
        size,
        '\0'
    );

    if (size != 0) {
        input.read(
            &value[0],
            static_cast<std::streamsize>(size)
        );
    }

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of BKIR file"
        );
    }

    return value;
}

void skipConstant(
    std::ifstream& input,
    std::uint8_t type
) {
    switch (type) {
        case 0:
            readInt64(input);
            break;

        case 1:
            readDouble(input);
            break;

        case 2:
            readString(input);
            break;

        case 3:
            readUInt8(input);
            break;

        case 4:
            readChar32(input);
            break;

        case 5:
            break;

        case 6:
            readUInt8(input);
            break;

        case 7:
            readInt8(input);
            break;

        case 8:
            readInt16(input);
            break;

        case 9:
            readUInt16(input);
            break;

        case 10:
            readInt32(input);
            break;

        case 11:
            readUInt32(input);
            break;

        case 12:
            readUInt64(input);
            break;

        case 13:
            readInt64(input);
            break;

        case 14:
            readUInt64(input);
            break;

        default:
            throw std::runtime_error(
                "Unknown constant type: " +
                std::to_string(
                    static_cast<unsigned int>(type)
                )
            );
    }
}

Type readFunctionType(
    std::ifstream& input
) {
    const std::uint8_t value =
        readUInt8(input);

    Type type;

    switch (value) {
        case 0:
            type.valueType = ValueType::Int;
            break;

        case 1:
            type.valueType = ValueType::Float;
            break;

        case 2:
            type.valueType = ValueType::Byte;
            break;

        case 3:
            type.valueType = ValueType::String;
            break;

        case 4:
            type.valueType = ValueType::Bool;
            break;

        case 5:
            type.valueType = ValueType::Char;
            break;

        case 6:
            type.valueType = ValueType::Object;
            break;

        case 7:
            type.isArray = true;
            break;

        case 8:
            type.valueType = ValueType::UByte;
            break;

        case 9:
            type.valueType = ValueType::Short;
            break;

        case 10:
            type.valueType = ValueType::UShort;
            break;

        case 11:
            type.valueType = ValueType::UInt;
            break;

        case 12:
            type.valueType = ValueType::Long;
            break;

        case 13:
            type.valueType = ValueType::ULong;
            break;

        case 14:
            type.valueType = ValueType::Size;
            break;

        case 15:
            type.valueType = ValueType::USize;
            break;

        default:
            throw std::runtime_error(
                "Invalid function value type: " +
                std::to_string(
                    static_cast<unsigned int>(value)
                )
            );
    }

    return type;
}

Type readType(
    std::ifstream& input
) {
    Type type;

    const std::uint8_t valueType =
        readUInt8(input);

    if (
        valueType >
        static_cast<std::uint8_t>(
            ValueType::Object
        )
    ) {
        throw std::runtime_error(
            "Invalid value type: " +
            std::to_string(
                static_cast<unsigned int>(valueType)
            )
        );
    }

    type.valueType =
        static_cast<ValueType>(
            valueType
        );

    const std::uint8_t nullable =
        readUInt8(input);

    if (nullable > 1) {
        throw std::runtime_error(
            "Invalid nullable flag"
        );
    }

    type.nullable =
        nullable != 0;

    if (
        type.valueType ==
        ValueType::Object
    ) {
        type.className =
            readString(input);
    }

    return type;
}

FieldInfo readField(
    std::ifstream& input
) {
    FieldInfo field;

    field.name =
        readString(input);

    field.index =
        readUInt16(input);

    field.type =
        readType(input);

    return field;
}

GlobalVariableInfo readGlobal(
    std::ifstream& input
) {
    GlobalVariableInfo global;

    global.name =
        readString(input);

    global.moduleName =
        readString(input);

    global.type =
        readType(input);

    const std::uint8_t visibility =
        readUInt8(input);

    switch (visibility) {
        case 0:
            global.visibility =
                Visibility::Private;
            break;

        case 1:
            global.visibility =
                Visibility::Public;
            break;

        default:
            throw std::runtime_error(
                "Invalid global variable visibility"
            );
    }

    return global;
}

FunctionInfo readFunction(
    std::ifstream& input
) {
    FunctionInfo function;

    function.name =
        readString(input);

    function.ownerClass =
        readString(input);

    const std::uint8_t isConstructor =
        readUInt8(input);

    if (isConstructor > 1) {
        throw std::runtime_error(
            "Invalid constructor flag"
        );
    }

    function.isConstructor =
        isConstructor != 0;

    function.address =
        readUInt16(input);

    function.parameterCount =
        readUInt8(input);

    function.registerCount =
        readUInt16(input);

    const std::uint8_t isExtern =
        readUInt8(input);

    if (isExtern > 1) {
        throw std::runtime_error(
            "Invalid extern flag"
        );
    }

    function.isExtern =
        isExtern != 0;

    const std::uint8_t functionFlags =
        readUInt8(input);

    if ((functionFlags & 0xFC) != 0) {
        throw std::runtime_error(
            "Invalid function flags"
        );
    }

    function.isVariadic =
        (functionFlags & 0x01) != 0;

    function.isAsync =
        (functionFlags & 0x02) != 0;

    function.externLibraryPath =
        readString(input);

    const std::uint32_t parameterTypeCount =
        readUInt32(input);

    if (
        parameterTypeCount !=
        function.parameterCount
    ) {
        throw std::runtime_error(
            "Function parameter type count mismatch"
        );
    }

    for (
        std::uint32_t i = 0;
        i < parameterTypeCount;
        ++i
    ) {
        function.parameterTypes.push_back(
            readFunctionType(input)
        );
    }

    function.returnType =
        readFunctionType(input);

    const std::uint8_t hasReturnType =
        readUInt8(input);

    if (hasReturnType > 1) {
        throw std::runtime_error(
            "Invalid return type flag"
        );
    }

    function.hasReturnType =
        hasReturnType != 0;

    return function;
}

const std::string& binaryGenericSourceMarker() {
    static const std::string marker =
        std::string(1, '\0') +
        "KIR_GENERIC_SOURCE_V1\n";

    return marker;
}

std::filesystem::path getKirHomePath() {
#ifdef _WIN32
    const wchar_t* value = _wgetenv(L"KIR_HOME");

    if (value == nullptr || *value == L'\0') {
        return {};
    }

    return std::filesystem::path(value);
#else
    const char* value = std::getenv("KIR_HOME");

    if (value == nullptr || *value == '\0') {
        return {};
    }

    return KirPath::fromUtf8(value);
#endif
}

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
>& ModuleLoader::getBinaryModules() const {
    return binaryModules;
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
    binaryModules.clear();
    filePackages.clear();
    loadingStack.clear();

    std::filesystem::path absolutePath;

    if (entryFile.is_absolute()) {
        absolutePath = entryFile.lexically_normal();
    }
    else {
        absolutePath = (
            sourceRoot / entryFile
        ).lexically_normal();
    }

    const std::string moduleName =
        normalizeModuleName(absolutePath);

    if (!std::filesystem::exists(absolutePath)) {
        throw std::runtime_error(
            "Entry module file not found: " +
            KirPath::toUtf8(absolutePath)
        );
    }

    if (!std::filesystem::is_regular_file(absolutePath)) {
        throw std::runtime_error(
            "Entry module path is not a file: " +
            KirPath::toUtf8(absolutePath)
        );
    }

    loadingStack.push_back(moduleName);

    try {
        auto program = parseFile(absolutePath);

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
                KirPath::toUtf8(absolutePath)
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

    std::filesystem::path relativePath;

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
                "Invalid import path: " + importPath
            );
        }

        const std::string component =
            importPath.substr(start, length);

        if (component == "." || component == "..") {
            throw std::runtime_error(
                "Invalid import path: " + importPath
            );
        }

        relativePath /= KirPath::fromUtf8(component);

        if (separator == std::string::npos) {
            break;
        }

        start = separator + 1;
    }

    auto resolveFromRoot =
        [&](const std::filesystem::path& root)
        -> std::filesystem::path {
            const std::filesystem::path path =
                root / relativePath;

            std::filesystem::path sourcePath = path;
            sourcePath += ".kir";

            if (std::filesystem::exists(sourcePath)) {
                return sourcePath.lexically_normal();
            }

            std::filesystem::path binaryPath = path;
            binaryPath += ".bkir";

            if (std::filesystem::exists(binaryPath)) {
                return binaryPath.lexically_normal();
            }

            return {};
        };

    const std::filesystem::path localRoots[] = {
        sourceRoot,
        sourceRoot / "src"
    };

    for (const std::filesystem::path& localRoot : localRoots) {
        const std::filesystem::path localPath =
            resolveFromRoot(localRoot);

        if (!localPath.empty()) {
            return localPath;
        }
    }

    const std::filesystem::path kirHome =
        getKirHomePath();

    if (!kirHome.empty()) {
        const std::filesystem::path stdlibRoot =
            KirStdlibArchive::getStdlibRoot();

        if (!stdlibRoot.empty()) {
            const std::filesystem::path stdlibPath =
                resolveFromRoot(stdlibRoot);

            if (!stdlibPath.empty()) {
                return stdlibPath;
            }
        }
    }

    std::filesystem::path fallbackPath =
        sourceRoot / relativePath;

    fallbackPath += ".kir";

    return fallbackPath.lexically_normal();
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
            KirPath::toUtf8(path)
        );
    }

    if (!std::filesystem::is_regular_file(path)) {
        throw std::runtime_error(
            "Module path is not a file: " +
            KirPath::toUtf8(path)
        );
    }

    std::ifstream input(
        path,
        std::ios::binary
    );

    if (!input) {
        throw std::runtime_error(
            "Cannot open module file: " +
            KirPath::toUtf8(path)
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

    std::unique_ptr<Program> program =
        parser.parse();

    program->sourceText = sourceText;

    return program;
}

ModuleInfo ModuleLoader::loadBinaryModule(
    const std::filesystem::path& path,
    std::unique_ptr<Program>& genericProgram
) {
    std::ifstream input(
        path,
        std::ios::binary
    );

    if (!input) {
        throw std::runtime_error(
            "Cannot open binary module file: " +
            KirPath::toUtf8(path)
        );
    }

    genericProgram.reset();

    char magic[4];

    input.read(
        magic,
        sizeof(magic)
    );

    if (
        !input ||
        magic[0] != 'B' ||
        magic[1] != 'K' ||
        magic[2] != 'I' ||
        magic[3] != 'R'
    ) {
        throw std::runtime_error(
            "Invalid BKIR file: " +
            KirPath::toUtf8(path)
        );
    }

    const std::uint16_t version =
        readUInt16(input);

    if (version != 1) {
        throw std::runtime_error(
            "Unsupported BKIR version: " +
            std::to_string(version)
        );
    }

    ModuleInfo module;

    module.moduleName =
        normalizeModuleName(path);

    const std::uint32_t constantCount =
        readUInt32(input);

    std::string genericSource;

    bool genericSourceFound = false;

    const std::string& genericSourceMarker =
        binaryGenericSourceMarker();

    for (
        std::uint32_t i = 0;
        i < constantCount;
        ++i
    ) {
        const std::uint8_t type =
            readUInt8(input);

        if (type != 2) {
            skipConstant(
                input,
                type
            );

            continue;
        }

        const std::string value =
            readString(input);

        if (
            value.size() >= genericSourceMarker.size() &&
            value.compare(
                0,
                genericSourceMarker.size(),
                genericSourceMarker
            ) == 0
        ) {
            if (genericSourceFound) {
                throw std::runtime_error(
                    "Duplicate Generic source section in BKIR file"
                );
            }

            genericSourceFound = true;

            genericSource =
                value.substr(
                    genericSourceMarker.size()
                );
        }
    }

    const std::uint32_t functionCount =
        readUInt32(input);

    module.functions.reserve(
        functionCount
    );

    for (
        std::uint32_t i = 0;
        i < functionCount;
        ++i
    ) {
        module.functions.push_back(
            readFunction(
                input
            )
        );
    }

    const std::uint32_t importCount =
        readUInt32(input);

    for (
        std::uint32_t i = 0;
        i < importCount;
        ++i
    ) {
        readUInt16(input);
        readString(input);
        readString(input);
        readString(input);

        const std::uint8_t isConstructor =
            readUInt8(input);

        if (isConstructor > 1) {
            throw std::runtime_error(
                "Invalid constructor flag"
            );
        }
    }

    const std::uint32_t classCount =
        readUInt32(input);

    module.classes.reserve(
        classCount
    );

    for (
        std::uint32_t i = 0;
        i < classCount;
        ++i
    ) {
        ClassInfo classInfo;

        classInfo.name =
            readString(input);

        classInfo.id =
            readUInt16(input);

        const std::uint8_t hasBaseClass =
            readUInt8(input);

        if (hasBaseClass > 1) {
            throw std::runtime_error(
                "Invalid base class flag"
            );
        }

        classInfo.hasBaseClass =
            hasBaseClass != 0;

        if (classInfo.hasBaseClass) {
            classInfo.baseClassId =
                readUInt16(input);

            if (
                classInfo.baseClassId >= classCount ||
                classInfo.baseClassId == classInfo.id
            ) {
                throw std::runtime_error(
                    "Invalid base class id"
                );
            }
        }

        const std::uint32_t fieldCount =
            readUInt32(input);

        classInfo.fields.reserve(
            fieldCount
        );

        for (
            std::uint32_t j = 0;
            j < fieldCount;
            ++j
        ) {
            FieldInfo field =
                readField(input);

            classInfo.fieldIndices.emplace(
                field.name,
                field.index
            );

            classInfo.fields.push_back(
                std::move(field)
            );
        }

        module.classes.push_back(
            std::move(classInfo)
        );
    }

    const std::uint32_t instructionCount =
        readUInt32(input);

    for (
        std::uint32_t i = 0;
        i < instructionCount;
        ++i
    ) {
        readUInt8(input);

        if (version == 1) {
            readUInt16(input);
            readUInt16(input);
            readUInt16(input);
        } else {
            readUInt8(input);
            readUInt8(input);
            readUInt8(input);
        }

        readUInt16(input);
    }

    if (
        input.peek() !=
        std::char_traits<char>::eof()
    ) {
        const std::uint32_t globalCount =
            readUInt32(input);

        module.globals.reserve(
            globalCount
        );

        for (
            std::uint32_t i = 0;
            i < globalCount;
            ++i
        ) {
            module.globals.push_back(
                readGlobal(input)
            );
        }
    }
    else if (input.bad()) {
        throw std::runtime_error(
            "Failed while reading global variables"
        );
    }

    if (
        input.peek() !=
        std::char_traits<char>::eof()
    ) {
        char enumMetadataMagic[4];

        input.read(
            enumMetadataMagic,
            sizeof(enumMetadataMagic)
        );

        if (
            !input ||
            enumMetadataMagic[0] != 'K' ||
            enumMetadataMagic[1] != 'I' ||
            enumMetadataMagic[2] != 'R' ||
            enumMetadataMagic[3] != 'E'
        ) {
            throw std::runtime_error(
                "Invalid BKIR enum metadata section: " +
                KirPath::toUtf8(path)
            );
        }

        const std::uint32_t enumCount =
            readUInt32(input);

        module.enums.reserve(
            enumCount
        );

        for (
            std::uint32_t i = 0;
            i < enumCount;
            ++i
        ) {
            EnumInfo enumInfo;

            enumInfo.name =
                readString(input);

            enumInfo.moduleName =
                module.moduleName;

            enumInfo.id =
                readUInt16(input);

            if (
                enumInfo.id >=
                module.classes.size()
            ) {
                throw std::runtime_error(
                    "Invalid enum class id for '" +
                    enumInfo.name +
                    "'"
                );
            }

            if (
                module.classes[enumInfo.id].name !=
                enumInfo.name
            ) {
                throw std::runtime_error(
                    "Enum/class metadata mismatch for '" +
                    enumInfo.name +
                    "'"
                );
            }

            const std::uint8_t visibility =
                readUInt8(input);

            switch (visibility) {
                case 0:
                    enumInfo.visibility =
                        Visibility::Private;
                    break;

                case 1:
                    enumInfo.visibility =
                        Visibility::Public;
                    break;

                default:
                    throw std::runtime_error(
                        "Invalid enum visibility"
                    );
            }

            enumInfo.constructorFunctionIndex =
                readUInt16(input);

            const std::uint32_t fieldCount =
                readUInt32(input);

            enumInfo.fields.reserve(
                fieldCount
            );

            for (
                std::uint32_t j = 0;
                j < fieldCount;
                ++j
            ) {
                FieldInfo field =
                    readField(input);

                if (
                    field.index >= fieldCount
                ) {
                    throw std::runtime_error(
                        "Invalid field index in enum '" +
                        enumInfo.name +
                        "'"
                    );
                }

                const bool inserted =
                    enumInfo.fieldIndices.emplace(
                        field.name,
                        field.index
                    ).second;

                if (!inserted) {
                    throw std::runtime_error(
                        "Duplicate field in enum '" +
                        enumInfo.name +
                        "'"
                    );
                }

                enumInfo.fields.push_back(
                    std::move(field)
                );
            }

            const std::uint32_t constantCount =
                readUInt32(input);

            enumInfo.constants.reserve(
                constantCount
            );

            for (
                std::uint32_t j = 0;
                j < constantCount;
                ++j
            ) {
                EnumConstantInfo constant;

                constant.name =
                    readString(input);

                constant.index =
                    readUInt16(input);

                if (
                    constant.index >= constantCount
                ) {
                    throw std::runtime_error(
                        "Invalid constant index in enum '" +
                        enumInfo.name +
                        "'"
                    );
                }

                const bool inserted =
                    enumInfo.constantIndices.emplace(
                        constant.name,
                        constant.index
                    ).second;

                if (!inserted) {
                    throw std::runtime_error(
                        "Duplicate constant in enum '" +
                        enumInfo.name +
                        "'"
                    );
                }

                enumInfo.constants.push_back(
                    std::move(constant)
                );
            }

            module.enums.push_back(
                std::move(enumInfo)
            );
        }
    }
    else if (input.bad()) {
        throw std::runtime_error(
            "Failed while reading enum metadata"
        );
    }

    if (
        input.peek() !=
        std::char_traits<char>::eof()
    ) {
        char functionMetadataMagic[4];

        input.read(
            functionMetadataMagic,
            sizeof(functionMetadataMagic)
        );

        if (
            !input ||
            functionMetadataMagic[0] != 'K' ||
            functionMetadataMagic[1] != 'I' ||
            functionMetadataMagic[2] != 'R' ||
            functionMetadataMagic[3] != 'F'
        ) {
            throw std::runtime_error(
                "Invalid BKIR function metadata section: " +
                KirPath::toUtf8(path)
            );
        }

        const std::uint32_t functionMetadataCount =
            readUInt32(input);

        if (
            functionMetadataCount !=
            module.functions.size()
        ) {
            throw std::runtime_error(
                "Function visibility metadata count mismatch: " +
                KirPath::toUtf8(path)
            );
        }

        for (
            std::uint32_t i = 0;
            i < functionMetadataCount;
            ++i
        ) {
            const std::uint8_t visibility =
                readUInt8(input);

            switch (visibility) {
                case 0:
                    module.functions[i].visibility =
                        Visibility::Private;
                    break;

                case 1:
                    module.functions[i].visibility =
                        Visibility::Public;
                    break;

                default:
                    throw std::runtime_error(
                        "Invalid function visibility in BKIR file: " +
                        KirPath::toUtf8(path)
                    );
            }
        }
    }
    else if (input.bad()) {
        throw std::runtime_error(
            "Failed while reading function visibility metadata"
        );
    }

    if (
        input.peek() !=
        std::char_traits<char>::eof()
    ) {
        char visibilityMetadataMagic[4];

        input.read(
            visibilityMetadataMagic,
            sizeof(visibilityMetadataMagic)
        );

        if (
            !input ||
            visibilityMetadataMagic[0] != 'K' ||
            visibilityMetadataMagic[1] != 'I' ||
            visibilityMetadataMagic[2] != 'R' ||
            visibilityMetadataMagic[3] != 'V'
        ) {
            throw std::runtime_error(
                "Invalid BKIR visibility metadata section: " +
                KirPath::toUtf8(path)
            );
        }

        const std::uint32_t classMetadataCount =
            readUInt32(input);

        if (
            classMetadataCount !=
            module.classes.size()
        ) {
            throw std::runtime_error(
                "Class visibility metadata count mismatch: " +
                KirPath::toUtf8(path)
            );
        }

        for (
            std::uint32_t i = 0;
            i < classMetadataCount;
            ++i
        ) {
            const std::uint8_t visibility =
                readUInt8(input);

            switch (visibility) {
                case 0:
                    module.classes[i].visibility =
                        Visibility::Private;
                    break;

                case 1:
                    module.classes[i].visibility =
                        Visibility::Public;
                    break;

                default:
                    throw std::runtime_error(
                        "Invalid class visibility in BKIR file: " +
                        KirPath::toUtf8(path)
                    );
            }

            const std::uint32_t fieldCount =
                readUInt32(input);

            if (
                fieldCount !=
                module.classes[i].fields.size()
            ) {
                throw std::runtime_error(
                    "Class field visibility metadata count mismatch: " +
                    KirPath::toUtf8(path)
                );
            }

            for (
                std::uint32_t j = 0;
                j < fieldCount;
                ++j
            ) {
                const std::uint8_t fieldVisibility =
                    readUInt8(input);

                switch (fieldVisibility) {
                    case 0:
                        module.classes[i].fields[j].visibility =
                            Visibility::Private;
                        break;

                    case 1:
                        module.classes[i].fields[j].visibility =
                            Visibility::Public;
                        break;

                    default:
                        throw std::runtime_error(
                            "Invalid class field visibility in BKIR file: " +
                            KirPath::toUtf8(path)
                        );
                }
            }
        }

        const std::uint32_t enumMetadataCount =
            readUInt32(input);

        if (
            enumMetadataCount !=
            module.enums.size()
        ) {
            throw std::runtime_error(
                "Enum visibility metadata count mismatch: " +
                KirPath::toUtf8(path)
            );
        }

        for (
            std::uint32_t i = 0;
            i < enumMetadataCount;
            ++i
        ) {
            const std::uint32_t fieldCount =
                readUInt32(input);

            if (
                fieldCount !=
                module.enums[i].fields.size()
            ) {
                throw std::runtime_error(
                    "Enum field visibility metadata count mismatch: " +
                    KirPath::toUtf8(path)
                );
            }

            for (
                std::uint32_t j = 0;
                j < fieldCount;
                ++j
            ) {
                const std::uint8_t fieldVisibility =
                    readUInt8(input);

                switch (fieldVisibility) {
                    case 0:
                        module.enums[i].fields[j].visibility =
                            Visibility::Private;
                        break;

                    case 1:
                        module.enums[i].fields[j].visibility =
                            Visibility::Public;
                        break;

                    default:
                        throw std::runtime_error(
                            "Invalid enum field visibility in BKIR file: " +
                            KirPath::toUtf8(path)
                        );
                }
            }
        }
    }
    else if (input.bad()) {
        throw std::runtime_error(
            "Failed while reading visibility metadata"
        );
    }

    bool declaredClassMetadataFound = false;

    if (
        input.peek() !=
        std::char_traits<char>::eof()
    ) {
        char declaredClassMetadataMagic[4];

        input.read(
            declaredClassMetadataMagic,
            sizeof(declaredClassMetadataMagic)
        );

        if (
            !input ||
            declaredClassMetadataMagic[0] != 'K' ||
            declaredClassMetadataMagic[1] != 'I' ||
            declaredClassMetadataMagic[2] != 'R' ||
            declaredClassMetadataMagic[3] != 'D'
        ) {
            throw std::runtime_error(
                "Invalid BKIR declared class metadata section: " +
                KirPath::toUtf8(path)
            );
        }

        declaredClassMetadataFound = true;

        const std::uint32_t declaredClassCount =
            readUInt32(input);

        if (
            declaredClassCount >
            module.classes.size()
        ) {
            throw std::runtime_error(
                "Invalid declared class count: " +
                KirPath::toUtf8(path)
            );
        }

        std::unordered_set<std::uint16_t>
            enumClassIds;

        for (
            const EnumInfo& enumInfo :
            module.enums
        ) {
            enumClassIds.insert(
                enumInfo.id
            );
        }

        std::unordered_set<std::uint16_t>
            declaredClassIds;

        for (
            std::uint32_t i = 0;
            i < declaredClassCount;
            ++i
        ) {
            const std::uint16_t classId =
                readUInt16(input);

            if (
                classId >=
                module.classes.size()
            ) {
                throw std::runtime_error(
                    "Invalid declared class ID: " +
                    KirPath::toUtf8(path)
                );
            }

            if (
                module.classes[classId].id !=
                classId
            ) {
                throw std::runtime_error(
                    "Declared class ID mismatch: " +
                    KirPath::toUtf8(path)
                );
            }

            if (
                enumClassIds.contains(
                    classId
                )
            ) {
                throw std::runtime_error(
                    "Enum runtime class cannot be declared as a regular class: " +
                    KirPath::toUtf8(path)
                );
            }

            const bool inserted =
                declaredClassIds.insert(
                    classId
                ).second;

            if (!inserted) {
                throw std::runtime_error(
                    "Duplicate declared class ID: " +
                    KirPath::toUtf8(path)
                );
            }

            module.classes[
                classId
            ].isDeclared = true;
        }
    }
    else if (input.bad()) {
        throw std::runtime_error(
            "Failed while reading declared class metadata"
        );
    }

    if (!declaredClassMetadataFound) {
        std::unordered_set<std::uint16_t>
            enumClassIds;

        for (
            const EnumInfo& enumInfo :
            module.enums
        ) {
            enumClassIds.insert(
                enumInfo.id
            );
        }

        for (
            ClassInfo& classInfo :
            module.classes
        ) {
            if (
                enumClassIds.find(
                    classInfo.id
                ) != enumClassIds.end()
            ) {
                continue;
            }

            classInfo.isDeclared = true;
        }
    }

    if (genericSourceFound) {
        Lexer lexer(genericSource);

        const std::vector<Token> tokens =
            lexer.tokenize();

        Parser parser(tokens);

        genericProgram =
            parser.parse();

        genericProgram->sourceText =
            genericSource;

        genericProgram->binaryModuleName =
            module.moduleName;
    }

    return module;
}


void ModuleLoader::expandFacadeImports(
    Program& program
) {
    static constexpr const char* marker = "%{*}";


    const bool hasFacadeImport =
        std::any_of(
            program.imports.begin(),
            program.imports.end(),
            [](const std::unique_ptr<ImportDeclaration>& import) {
                return import != nullptr &&
                    import->path.find("%{*}") != std::string::npos;
            }
        );

    if (!hasFacadeImport) {
        return;
    }

    static constexpr std::size_t markerLength = 4;

    std::unordered_set<std::string> existingImports;

    for (const auto& import : program.imports) {
        if (import == nullptr) {
            continue;
        }

        if (import->path.find(marker) == std::string::npos) {
            existingImports.insert(import->path);
        }
    }

    std::vector<std::unique_ptr<ImportDeclaration>>
        expandedImports;

    expandedImports.reserve(program.imports.size());

    for (std::unique_ptr<ImportDeclaration>& import : program.imports) {
        if (import == nullptr) {
            continue;
        }

        const std::size_t markerPosition =
            import->path.find(marker);

        if (markerPosition == std::string::npos) {
            expandedImports.push_back(std::move(import));
            continue;
        }


        validateImport(*import);

        if (
            markerPosition != import->path.rfind(marker) ||
            markerPosition + markerLength != import->path.size() ||
            markerPosition == 0 ||
            import->path[markerPosition - 1] != '/'
        ) {
            throw std::runtime_error(
                "Invalid facade import: " + import->path
            );
        }

        if (import->hasAlias) {
            throw std::runtime_error(
                "Facade imports cannot have aliases: " +
                import->path
            );
        }

        const std::string directoryName =
            import->path.substr(0, markerPosition - 1);


        const std::filesystem::path relativeDirectory =
            KirPath::fromUtf8(directoryName);

        std::filesystem::path targetDirectory;

        const std::filesystem::path kirHome =
            getKirHomePath();


        if (!kirHome.empty()) {
            const std::filesystem::path stdlibRoot =
                KirStdlibArchive::getStdlibRoot();

            if (!stdlibRoot.empty()) {
                const std::filesystem::path stdlibDirectory =
                    stdlibRoot / relativeDirectory;

                if (std::filesystem::is_directory(stdlibDirectory)) {
                    targetDirectory = stdlibDirectory;
                }
            }
        }

        if (targetDirectory.empty()) {
            const std::filesystem::path localRoots[] = {
                sourceRoot,
                sourceRoot / "src"
            };

            for (const std::filesystem::path& localRoot : localRoots) {
                const std::filesystem::path localDirectory =
                    localRoot / relativeDirectory;

                if (std::filesystem::is_directory(localDirectory)) {
                    targetDirectory = localDirectory;
                    break;
                }
            }
        }

        if (targetDirectory.empty()) {
            throw std::runtime_error(
                "Facade import directory not found: " +
                directoryName
            );
        }


        std::map<std::string, std::filesystem::path>
            discoveredModules;

        for (
            const std::filesystem::directory_entry& entry :
            std::filesystem::directory_iterator(targetDirectory)
        ) {
            if (!entry.is_regular_file()) {
                continue;
            }

            const std::filesystem::path& path = entry.path();
            const std::filesystem::path extension = path.extension();

            if (extension != ".kir" && extension != ".bkir") {
                continue;
            }

            const std::string moduleName =
                KirPath::toUtf8(path.stem());


            auto iterator = discoveredModules.find(moduleName);

            if (iterator == discoveredModules.end()) {
                discoveredModules.emplace(moduleName, path);
                continue;
            }

            if (
                extension == ".bkir" &&
                iterator->second.extension() != ".bkir"
            ) {
                iterator->second = path;
            }
        }


        if (discoveredModules.empty()) {
            throw std::runtime_error(
                "Facade import contains no modules: " +
                directoryName
            );
        }

        for (const auto& [moduleName, modulePath] : discoveredModules) {
            const std::string expandedPath =
                directoryName + "/" + moduleName;


            if (!existingImports.insert(expandedPath).second) {
                continue;
            }

            auto expandedImport =
                std::make_unique<ImportDeclaration>();

            expandedImport->path = expandedPath;

            expandedImports.push_back(
                std::move(expandedImport)
            );
        }
    }

    program.imports = std::move(expandedImports);

}

void ModuleLoader::loadImports(
    Program& program
) {
    struct Frame {
        Program* program;
        std::size_t nextImport;
        bool ownsLoadingStackEntry;
    };

    const std::size_t initialStackSize =
        loadingStack.size();

    std::vector<Frame> stack;

    stack.push_back({
        &program,
        0,
        false
    });

    try {
        expandFacadeImports(program);

        while (!stack.empty()) {
            Frame& frame = stack.back();

            if (
                frame.nextImport >=
                frame.program->imports.size()
            ) {
                const bool ownsEntry =
                    frame.ownsLoadingStackEntry;

                stack.pop_back();

                if (ownsEntry) {
                    if (loadingStack.empty()) {
                        throw std::runtime_error(
                            "Module loading stack is corrupted"
                        );
                    }

                    loadingStack.pop_back();
                }

                continue;
            }

            const ImportDeclaration* import =
                frame.program->imports[
                    frame.nextImport
                ].get();

            ++frame.nextImport;

            if (import == nullptr) {
                continue;
            }

            validateImport(*import);

            const std::filesystem::path importedPath =
                resolveModulePath(import->path);

            if (
                !std::filesystem::exists(importedPath) ||
                !std::filesystem::is_regular_file(importedPath)
            ) {
                throw std::runtime_error(
                    "Imported module file not found: " +
                    import->path
                );
            }

            const std::string moduleName =
                normalizeModuleName(importedPath);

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

            if (
                binaryModules.find(moduleName) !=
                binaryModules.end()
            ) {
                continue;
            }

            loadingStack.push_back(moduleName);

            if (
                importedPath.extension() == ".bkir"
            ) {
                std::unique_ptr<Program> genericProgram;

                ModuleInfo binaryModule =
                    loadBinaryModule(
                        importedPath,
                        genericProgram
                    );

                if (genericProgram == nullptr) {
                    // BKIR without embedded source: only the binary metadata.
                    binaryModules.emplace(
                        moduleName,
                        std::move(binaryModule)
                    );

                    loadingStack.pop_back();
                    continue;
                }

                validatePackage(
                    *genericProgram,
                    importedPath
                );

                // Handled exactly like a source module from here on.
                genericProgram->binaryModuleName.clear();

                filePackages[moduleName] =
                    genericProgram->packageName;

                auto [moduleIterator, moduleInserted] =
                    modules.emplace(
                        moduleName,
                        std::move(genericProgram)
                    );

                if (!moduleInserted) {
                    loadingStack.pop_back();

                    throw std::runtime_error(
                        "Generic module is already loaded: " +
                        KirPath::toUtf8(importedPath)
                    );
                }

                Program* importedProgram =
                    moduleIterator->second.get();

                expandFacadeImports(
                    *importedProgram
                );

                stack.push_back({
                    importedProgram,
                    0,
                    true
                });

                continue;
            }

            auto importedProgram =
                parseFile(importedPath);

            validatePackage(
                *importedProgram,
                importedPath
            );

            filePackages[moduleName] =
                importedProgram->packageName;

            auto [moduleIterator, moduleInserted] =
                modules.emplace(
                    moduleName,
                    std::move(importedProgram)
                );

            if (!moduleInserted) {
                loadingStack.pop_back();

                throw std::runtime_error(
                    "Module is already loaded: " +
                    KirPath::toUtf8(importedPath)
                );
            }

            Program* loadedProgram =
                moduleIterator->second.get();

            expandFacadeImports(
                *loadedProgram
            );

            stack.push_back({
                loadedProgram,
                0,
                true
            });
        }
    }
    catch (...) {
        loadingStack.resize(initialStackSize);
        throw;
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
                KirPath::toUtf8(absolutePath) +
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
                KirPath::toUtf8(absolutePath) +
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

    for (const auto& component : parent) {
        const std::string value =
            KirPath::toUtf8(component);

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
    return KirPath::toGenericUtf8(
        path.lexically_normal()
    );
}