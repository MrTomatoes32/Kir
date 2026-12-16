#include "kird.hpp"
#include "decoder.hpp"
#include "path.hpp"

#include <cctype>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

namespace kird {
namespace {

std::string quoteString(const std::string& value) {
    std::ostringstream out;
    out << '"';

    for (unsigned char ch : value) {
        switch (ch) {
            case '\\':
                out << "\\\\";
                break;
            case '"':
                out << "\\\"";
                break;
            case '\n':
                out << "\\n";
                break;
            case '\r':
                out << "\\r";
                break;
            case '\t':
                out << "\\t";
                break;
            case '\0':
                out << "\\0";
                break;
            default:
                if (ch < 0x20 || ch == 0x7F) {
                    out << "\\x"
                        << std::hex
                        << std::uppercase
                        << std::setw(2)
                        << std::setfill('0')
                        << static_cast<unsigned int>(ch)
                        << std::dec
                        << std::nouppercase
                        << std::setfill(' ');
                } else {
                    out << static_cast<char>(ch);
                }
                break;
        }
    }

    out << '"';
    return out.str();
}

std::string valueTypeName(ValueType type) {
    switch (type) {
        case ValueType::Byte:   return "byte";
        case ValueType::UByte:  return "ubyte";
        case ValueType::Short:  return "short";
        case ValueType::UShort: return "ushort";
        case ValueType::Int:    return "int";
        case ValueType::UInt:   return "uint";
        case ValueType::Long:   return "long";
        case ValueType::ULong:  return "ulong";
        case ValueType::Size:   return "size";
        case ValueType::USize:  return "usize";
        case ValueType::Float:  return "float";
        case ValueType::String: return "string";
        case ValueType::Bool:   return "bool";
        case ValueType::Char:   return "char";
        case ValueType::Object: return "object";
        case ValueType::Array:  return "array";
    }

    return "unknown";
}

std::string constantTypeName(const Constant& constant) {
    return std::visit(
        [](const auto& value) -> std::string {
            using T = std::decay_t<decltype(value)>;

            if constexpr (std::is_same_v<T, std::int8_t>) {
                return "int8";
            } else if constexpr (std::is_same_v<T, std::uint8_t>) {
                return "uint8";
            } else if constexpr (std::is_same_v<T, std::int16_t>) {
                return "int16";
            } else if constexpr (std::is_same_v<T, std::uint16_t>) {
                return "uint16";
            } else if constexpr (std::is_same_v<T, std::int32_t>) {
                return "int32";
            } else if constexpr (std::is_same_v<T, std::uint32_t>) {
                return "uint32";
            } else if constexpr (std::is_same_v<T, std::int64_t>) {
                return "int64";
            } else if constexpr (std::is_same_v<T, std::uint64_t>) {
                return "uint64";
            } else if constexpr (std::is_same_v<T, KirSize>) {
                return "size";
            } else if constexpr (std::is_same_v<T, KirUSize>) {
                return "usize";
            } else if constexpr (std::is_same_v<T, double>) {
                return "float";
            } else if constexpr (std::is_same_v<T, std::string>) {
                return "string";
            } else if constexpr (std::is_same_v<T, bool>) {
                return "bool";
            } else if constexpr (std::is_same_v<T, char32_t>) {
                return "char";
            } else if constexpr (std::is_same_v<T, NullValue>) {
                return "null";
            } else {
                return "unknown";
            }
        },
        constant
    );
}

std::string formatConstant(const Constant& constant) {
    return std::visit(
        [](const auto& value) -> std::string {
            using T = std::decay_t<decltype(value)>;

            if constexpr (std::is_same_v<T, std::string>) {
                return quoteString(value);
            } else if constexpr (std::is_same_v<T, bool>) {
                return value ? "true" : "false";
            } else if constexpr (std::is_same_v<T, NullValue>) {
                return "null";
            } else if constexpr (std::is_same_v<T, char32_t>) {
                std::ostringstream out;
                out << "U+"
                    << std::uppercase
                    << std::hex
                    << std::setw(4)
                    << std::setfill('0')
                    << static_cast<std::uint32_t>(value);
                return out.str();
            } else if constexpr (std::is_same_v<T, KirSize>) {
                return std::to_string(value.value);
            } else if constexpr (std::is_same_v<T, KirUSize>) {
                return std::to_string(value.value);
            } else if constexpr (std::is_same_v<T, double>) {
                std::ostringstream out;
                out << std::setprecision(17) << value;
                return out.str();
            } else if constexpr (std::is_integral_v<T> && std::is_signed_v<T>) {
                return std::to_string(static_cast<long long>(value));
            } else if constexpr (std::is_integral_v<T>) {
                return std::to_string(static_cast<unsigned long long>(value));
            } else {
                return "<unknown>";
            }
        },
        constant
    );
}

std::string opcodeName(OpCode opcode) {
    switch (opcode) {
        case OpCode::NOP:            return "NOP";
        case OpCode::LOAD_CONST:     return "LOAD_CONST";
        case OpCode::MOVE:           return "MOVE";
        case OpCode::LOAD_GLOBAL:    return "LOAD_GLOBAL";
        case OpCode::STORE_GLOBAL:   return "STORE_GLOBAL";
        case OpCode::ADD:            return "ADD";
        case OpCode::SUB:            return "SUB";
        case OpCode::MUL:            return "MUL";
        case OpCode::DIV:            return "DIV";
        case OpCode::MOD:            return "MOD";
        case OpCode::EQ:             return "EQ";
        case OpCode::NE:             return "NE";
        case OpCode::LT:             return "LT";
        case OpCode::GT:             return "GT";
        case OpCode::LE:             return "LE";
        case OpCode::GE:             return "GE";
        case OpCode::NOT:            return "NOT";
        case OpCode::AND:            return "AND";
        case OpCode::OR:             return "OR";
        case OpCode::IS:             return "IS";
        case OpCode::JUMP:           return "JUMP";
        case OpCode::JUMP_IF_FALSE:  return "JUMP_IF_FALSE";
        case OpCode::CALL:           return "CALL";
        case OpCode::CALL_INDIRECT:  return "CALL_INDIRECT";
        case OpCode::AWAIT:          return "AWAIT";
        case OpCode::HALT:           return "HALT";
        case OpCode::NEW_OBJECT:     return "NEW_OBJECT";
        case OpCode::GET_FIELD:      return "GET_FIELD";
        case OpCode::SET_FIELD:      return "SET_FIELD";
        case OpCode::NEW_ARRAY:      return "NEW_ARRAY";
        case OpCode::GET_INDEX:      return "GET_INDEX";
        case OpCode::SET_INDEX:      return "SET_INDEX";
        case OpCode::ARRAY_LENGTH:   return "ARRAY_LENGTH";
        case OpCode::RETURN:         return "RETURN";
        case OpCode::BIT_AND:        return "BIT_AND";
        case OpCode::BIT_OR:         return "BIT_OR";
        case OpCode::BIT_XOR:        return "BIT_XOR";
        case OpCode::BIT_NOT:        return "BIT_NOT";
        case OpCode::SHIFT_LEFT:     return "SHIFT_LEFT";
        case OpCode::SHIFT_RIGHT:    return "SHIFT_RIGHT";
        case OpCode::NEGATE:         return "NEGATE";
        case OpCode::PUSH_HANDLER:   return "PUSH_HANDLER";
        case OpCode::POP_HANDLER:    return "POP_HANDLER";
        case OpCode::THROW:          return "THROW";
    }

    return "UNKNOWN";
}

std::string functionName(const FunctionInfo& function) {
    std::string result;

    if (!function.ownerClass.empty()) {
        result = function.ownerClass + "::";
    }

    result += function.name;

    if (function.isConstructor) {
        result += " [constructor]";
    }

    return result;
}

std::string functionSignature(const FunctionInfo& function) {
    std::ostringstream out;
    out << '(';

    std::size_t count = function.parameterCount;

    if (function.parameterTypes.size() > count) {
        count = function.parameterTypes.size();
    }

    for (std::size_t i = 0; i < count; ++i) {
        if (i != 0) {
            out << ", ";
        }

        if (i < function.parameterTypes.size()) {
            out << valueTypeName(function.parameterTypes[i]);
        } else {
            out << '?';
        }
    }

    if (function.isVariadic) {
        if (count != 0) {
            out << ", ";
        }

        out << "...";
    }

    out << ')';
    return out.str();
}

void printConstants(const Bytecode& bytecode) {
    const auto& constants = bytecode.constantPool.constants;

    std::cout << "== Constants (" << constants.size() << ") ==\n";

    for (std::size_t i = 0; i < constants.size(); ++i) {
        std::cout
            << "  #" << i
            << " " << constantTypeName(constants[i])
            << " = " << formatConstant(constants[i])
            << '\n';
    }

    std::cout << '\n';
}

void printFunctions(const Bytecode& bytecode) {
    std::cout << "== Functions (" << bytecode.functions.size() << ") ==\n";

    for (std::size_t i = 0; i < bytecode.functions.size(); ++i) {
        const FunctionInfo& function = bytecode.functions[i];

        std::cout
            << "  #" << i
            << " " << functionName(function)
            << "\n      address: " << function.address
            << "\n      parameters: "
            << static_cast<unsigned int>(function.parameterCount)
            << "\n      registers: "
            << static_cast<unsigned int>(function.registerCount);

        std::cout << "\n      parameter types: ";

        if (function.parameterTypes.empty()) {
            std::cout << "(none)";
        } else {
            for (std::size_t j = 0; j < function.parameterTypes.size(); ++j) {
                if (j != 0) {
                    std::cout << ", ";
                }

                std::cout << valueTypeName(function.parameterTypes[j]);
            }
        }

        std::cout << "\n      return type: ";

        if (function.hasReturnType) {
            std::cout << valueTypeName(function.returnType);
        } else {
            std::cout << "(none)";
        }

        std::cout << "\n      extern: " << (function.isExtern ? "yes" : "no");

        if (function.isExtern) {
            std::cout
                << "\n      library: "
                << quoteString(function.externLibraryPath);
        }

        if (function.isVariadic) {
            std::cout << "\n      variadic: yes";
        }

        std::cout << '\n';
    }

    std::cout << '\n';
}

using ImportKey = std::tuple<
    std::string,
    std::string,
    std::string,
    bool,
    std::string
>;

ImportKey makeImportKey(
    const Bytecode& bytecode,
    const BytecodeImport& import
) {
    std::string signature = "(?)";

    if (import.functionIndex < bytecode.functions.size()) {
        signature = functionSignature(
            bytecode.functions[import.functionIndex]
        );
    }

    return {
        import.moduleName,
        import.functionName,
        import.ownerClass,
        import.isConstructor,
        signature
    };
}

void printImports(const Bytecode& bytecode) {
    std::cout << "== Imports (" << bytecode.imports.size() << ") ==\n";

    if (bytecode.imports.empty()) {
        std::cout << "  (none)\n\n";
        return;
    }

    for (std::size_t i = 0; i < bytecode.imports.size(); ++i) {
        const BytecodeImport& import = bytecode.imports[i];

        std::cout
            << "  #" << i
            << " functionIndex=" << import.functionIndex
            << " module=" << quoteString(import.moduleName)
            << " function=";

        if (!import.ownerClass.empty()) {
            std::cout << import.ownerClass << "::";
        }

        std::cout << import.functionName;

        if (import.isConstructor) {
            std::cout << " [constructor]";
        }

        if (import.functionIndex < bytecode.functions.size()) {
            std::cout
                << " -> "
                << functionName(bytecode.functions[import.functionIndex]);
        } else {
            std::cout << " -> <invalid function index>";
        }

        std::cout << '\n';
    }

    std::cout << '\n';
}

void printGlobals(const Bytecode& bytecode) {
    std::cout
        << "== Global variables ("
        << bytecode.globals.size()
        << ") ==\n";

    if (bytecode.globals.empty()) {
        std::cout << "  (none)\n\n";
        return;
    }

    for (std::size_t i = 0; i < bytecode.globals.size(); ++i) {
        const GlobalVariableInfo& global = bytecode.globals[i];

        std::cout
            << "  #" << i
            << " " << global.name
            << ": " << valueTypeName(global.type)
            << "\n      module: "
            << quoteString(global.moduleName)
            << "\n      nullable: "
            << (global.nullable ? "yes" : "no");

        if (!global.className.empty()) {
            std::cout
                << "\n      class: "
                << global.className;
        }

        std::cout << '\n';
    }

    std::cout << '\n';
}

void printRepeatedImports(const Bytecode& bytecode) {
    std::map<ImportKey, std::vector<std::size_t>> occurrences;

    for (std::size_t i = 0; i < bytecode.imports.size(); ++i) {
        occurrences[
            makeImportKey(bytecode, bytecode.imports[i])
        ].push_back(i);
    }

    bool found = false;

    std::cout << "== Repeated imports ==\n";

    for (const auto& [key, indexes] : occurrences) {
        if (indexes.size() < 2) {
            continue;
        }

        found = true;

        const auto& [
            moduleName,
            importedFunction,
            ownerClass,
            isConstructor,
            signature
        ] = key;

        std::cout
            << "  " << quoteString(moduleName)
            << " :: ";

        if (!ownerClass.empty()) {
            std::cout << ownerClass << "::";
        }

        std::cout << importedFunction << signature;

        if (isConstructor) {
            std::cout << " [constructor]";
        }

        std::cout
            << "\n      occurrences: " << indexes.size()
            << "\n      records: ";

        for (std::size_t i = 0; i < indexes.size(); ++i) {
            if (i != 0) {
                std::cout << ", ";
            }

            std::cout << '#' << indexes[i];
        }

        std::cout << '\n';
    }

    if (!found) {
        std::cout << "  (none)\n";
    }

    std::cout << '\n';
}

void printClasses(const Bytecode& bytecode) {
    std::cout << "== Classes (" << bytecode.classes.size() << ") ==\n";

    for (const ClassInfo& classInfo : bytecode.classes) {
        std::cout
            << "  #" << classInfo.id
            << " " << classInfo.name
            << " (" << classInfo.fields.size() << " fields)";

        if (classInfo.hasBaseClass) {
            std::cout
                << " extends #"
                << classInfo.baseClassId;

            if (classInfo.baseClassId < bytecode.classes.size()) {
                std::cout
                    << " "
                    << bytecode.classes[classInfo.baseClassId].name;
            } else {
                std::cout << " <invalid base class>";
            }
        }

        std::cout << '\n';

        for (const FieldInfo& field : classInfo.fields) {
            std::cout
                << "      field #" << field.index
                << " " << field.name
                << ": " << valueTypeName(field.type);

            if (!field.className.empty()) {
                std::cout << " " << field.className;
            }

            if (field.nullable) {
                std::cout << " nullable";
            }

            if (field.isArray) {
                std::cout
                    << "[] element="
                    << valueTypeName(field.elementType);

                if (!field.elementClassName.empty()) {
                    std::cout << " " << field.elementClassName;
                }
            }

            std::cout << '\n';
        }
    }

    std::cout << '\n';
}

void printInstructions(const Bytecode& bytecode) {
    std::cout
        << "== Instructions ("
        << bytecode.instructions.size()
        << ") ==\n";

    for (std::size_t pc = 0; pc < bytecode.instructions.size(); ++pc) {
        const Instruction& instruction = bytecode.instructions[pc];

        std::cout
            << "  " << std::setw(5) << pc
            << "  " << std::left << std::setw(16)
            << opcodeName(instruction.opcode)
            << std::right;

        if (instruction.opcode == OpCode::CALL) {
            const unsigned int argumentCount = instruction.src2;
            const unsigned int firstRegister = instruction.src1;

            if (instruction.operand < bytecode.functions.size()) {
                const FunctionInfo& target =
                    bytecode.functions[instruction.operand];

                std::cout << ' ' << functionName(target) << '(';

                for (unsigned int i = 0; i < argumentCount; ++i) {
                    if (i != 0) {
                        std::cout << ", ";
                    }

                    std::cout << 'r' << (firstRegister + i);
                }

                std::cout << ')';

                if (target.hasReturnType) {
                    std::cout
                        << " -> r"
                        << static_cast<unsigned int>(instruction.dst);
                }

                std::cout << " ; function=#" << instruction.operand;

                if (target.isVariadic) {
                    if (argumentCount < target.parameterCount) {
                        std::cout
                            << " ; warning: expected at least "
                            << static_cast<unsigned int>(
                                target.parameterCount
                            )
                            << " argument(s), got "
                            << argumentCount;
                    }
                } else if (argumentCount != target.parameterCount) {
                    std::cout
                        << " ; warning: expected "
                        << static_cast<unsigned int>(
                            target.parameterCount
                        )
                        << " argument(s), got "
                        << argumentCount;
                }

                if (firstRegister + argumentCount > 65535) {
                    std::cout
                        << " ; warning: argument register range "
                        << "exceeds the 16-bit register range";
                }
            } else {
                std::cout
                    << "<invalid function #"
                    << instruction.operand
                    << ">(";

                for (unsigned int i = 0; i < argumentCount; ++i) {
                    if (i != 0) {
                        std::cout << ", ";
                    }

                    std::cout << 'r' << (firstRegister + i);
                }

                std::cout
                    << ") ; dst=r"
                    << static_cast<unsigned int>(instruction.dst);
            }
        } else {
            std::cout
                << " dst=r"
                << static_cast<unsigned int>(instruction.dst)
                << " src1=r"
                << static_cast<unsigned int>(instruction.src1)
                << " src2=r"
                << static_cast<unsigned int>(instruction.src2)
                << " operand=" << instruction.operand;

            if (instruction.opcode == OpCode::LOAD_CONST) {
                if (
                    instruction.operand <
                    bytecode.constantPool.constants.size()
                ) {
                    const Constant& constant =
                        bytecode.constantPool.constants[
                            instruction.operand
                        ];

                    std::cout
                        << " ; constant="
                        << constantTypeName(constant)
                        << "(" << formatConstant(constant) << ")";
                } else {
                    std::cout
                        << " ; <constant index out of range>";
                }
            } else if (instruction.opcode == OpCode::LOAD_GLOBAL) {
                if (instruction.operand < bytecode.globals.size()) {
                    const GlobalVariableInfo& global =
                        bytecode.globals[instruction.operand];

                    std::cout
                        << " ; global="
                        << global.name
                        << " module="
                        << quoteString(global.moduleName);
                } else {
                    std::cout
                        << " ; <global index out of range>";
                }
            } else if (instruction.opcode == OpCode::STORE_GLOBAL) {
                if (instruction.operand < bytecode.globals.size()) {
                    const GlobalVariableInfo& global =
                        bytecode.globals[instruction.operand];

                    std::cout
                        << " ; global="
                        << global.name
                        << " module="
                        << quoteString(global.moduleName);
                } else {
                    std::cout
                        << " ; <global index out of range>";
                }
            } else if (instruction.opcode == OpCode::IS) {
                std::cout
                    << " dst=r"
                    << static_cast<unsigned int>(instruction.dst)
                    << " value=r"
                    << static_cast<unsigned int>(instruction.src1)
                    << " target-kind=";

                if (
                    instruction.src2 ==
                    static_cast<std::uint8_t>(
                        IsTargetKind::Class
                    )
                ) {
                    std::cout << "Class"
                        << " operand=" << instruction.operand;

                    if (
                        instruction.operand >=
                        bytecode.classes.size()
                    ) {
                        std::cout
                            << " ; <class index out of range>";
                    } else {
                        const ClassInfo& targetClass =
                            bytecode.classes[instruction.operand];

                        if (targetClass.id != instruction.operand) {
                            std::cout
                                << " ; <class metadata id mismatch: "
                                << "expected "
                                << instruction.operand
                                << ", got "
                                << targetClass.id
                                << ">";
                        } else {
                            std::cout
                                << " ; target=class "
                                << targetClass.name
                                << " (#"
                                << instruction.operand
                                << ")";
                        }
                    }
                } else if (
                    instruction.src2 ==
                    static_cast<std::uint8_t>(
                        IsTargetKind::ValueType
                    )
                ) {
                    std::cout << "ValueType"
                        << " operand=" << instruction.operand;

                    if (
                        instruction.operand >
                        static_cast<std::uint16_t>(
                            ValueType::Array
                        )
                    ) {
                        std::cout
                            << " ; <invalid value type #"
                            << instruction.operand
                            << ">";
                    } else {
                        std::cout
                            << " ; target=type "
                            << valueTypeName(
                                static_cast<ValueType>(
                                    instruction.operand
                                )
                            );
                    }
                } else {
                    std::cout
                        << static_cast<unsigned int>(
                            instruction.src2
                        )
                        << " operand=" << instruction.operand
                        << " ; <invalid IS target kind>";
                }
            } else if (
                instruction.opcode == OpCode::CALL_INDIRECT
            ) {
                const unsigned int functionRegister =
                    instruction.src1;

                const unsigned int firstRegister =
                    instruction.src2;

                const unsigned int argumentCount =
                    instruction.operand;

                std::cout
                    << " function=r" << functionRegister
                    << '(';

                for (
                    unsigned int i = 0;
                    i < argumentCount;
                    ++i
                ) {
                    if (i != 0) {
                        std::cout << ", ";
                    }

                    std::cout << 'r' << (firstRegister + i);
                }

                std::cout
                    << ") -> r"
                    << static_cast<unsigned int>(
                        instruction.dst
                    );

                if (firstRegister + argumentCount > 65535) {
                    std::cout
                        << " ; warning: argument register range "
                        << "exceeds the 16-bit register range";
                }
            } else if (
                instruction.opcode == OpCode::AWAIT
            ) {
                std::cout
                    << " task=r"
                    << static_cast<unsigned int>(
                        instruction.src1
                    )
                    << " -> r"
                    << static_cast<unsigned int>(
                        instruction.dst
                    );
            } else if (
                instruction.opcode == OpCode::JUMP ||
                instruction.opcode == OpCode::JUMP_IF_FALSE ||
                instruction.opcode == OpCode::PUSH_HANDLER
            ) {
                if (
                    instruction.operand >=
                    bytecode.instructions.size()
                ) {
                    std::cout
                        << " ; <target out of range>";
                } else {
                    std::cout
                        << " ; target=" << instruction.operand;
                }

                if (instruction.opcode == OpCode::PUSH_HANDLER) {
                    std::cout
                        << " exception-register=r"
                        << static_cast<unsigned int>(
                            instruction.dst
                        );
                }
            } else if (instruction.opcode == OpCode::THROW) {
                std::cout
                    << " ; exception-register=r"
                    << static_cast<unsigned int>(
                        instruction.src1
                    );
            } else if (instruction.opcode == OpCode::NEW_OBJECT) {
                if (instruction.operand < bytecode.classes.size()) {
                    std::cout
                        << " ; class="
                        << bytecode.classes[
                            instruction.operand
                        ].name;
                } else {
                    std::cout
                        << " ; <class index out of range>";
                }
            }
        }

        std::cout << '\n';
    }

    std::cout << '\n';
}

} // namespace

int checkFile(const std::filesystem::path& filePath) {
    std::cout
        << "Checking "
        << KirPath::toUtf8(filePath)
        << "...\n";

    Bytecode bytecode;

    try {
        bytecode = readBytecode(filePath);
    } catch (const std::exception& error) {
        std::cout
            << "Errors: 1\n"
            << "Warnings: 0\n"
            << "  error: " << error.what() << '\n'
            << "Bytecode is invalid.\n";

        return 1;
    }

    std::vector<std::string> errors;
    std::vector<std::string> warnings;

    for (std::size_t i = 0; i < bytecode.functions.size(); ++i) {
        const FunctionInfo& function = bytecode.functions[i];

        if (
            function.parameterTypes.size() !=
            static_cast<std::size_t>(function.parameterCount)
        ) {
            warnings.push_back(
                "function #" + std::to_string(i) + " (" +
                functionName(function) +
                "): parameter count does not match parameter type metadata"
            );
        }
    }

    for (std::size_t i = 0; i < bytecode.imports.size(); ++i) {
        const BytecodeImport& import = bytecode.imports[i];

        if (import.functionIndex >= bytecode.functions.size()) {
            errors.push_back(
                "import #" + std::to_string(i) +
                ": function index " +
                std::to_string(import.functionIndex) +
                " is out of range"
            );
        }
    }

    for (std::size_t pc = 0; pc < bytecode.instructions.size(); ++pc) {
        const Instruction& instruction = bytecode.instructions[pc];
        const std::string location =
            "instruction #" + std::to_string(pc) + ": ";

        if (opcodeName(instruction.opcode) == "UNKNOWN") {
            errors.push_back(
                location + "unknown opcode"
            );
            continue;
        }

        switch (instruction.opcode) {
            case OpCode::LOAD_CONST:
                if (
                    instruction.operand >=
                    bytecode.constantPool.constants.size()
                ) {
                    errors.push_back(
                        location + "constant index " +
                        std::to_string(instruction.operand) +
                        " is out of range"
                    );
                }
                break;

            case OpCode::LOAD_GLOBAL:
            case OpCode::STORE_GLOBAL:
                if (
                    instruction.operand >=
                    bytecode.globals.size()
                ) {
                    errors.push_back(
                        location + "global index " +
                        std::to_string(instruction.operand) +
                        " is out of range"
                    );
                }
                break;

            case OpCode::CALL: {
                if (instruction.operand >= bytecode.functions.size()) {
                    errors.push_back(
                        location + "function index " +
                        std::to_string(instruction.operand) +
                        " is out of range"
                    );
                    break;
                }

                const FunctionInfo& target =
                    bytecode.functions[instruction.operand];

                const unsigned int argumentCount = instruction.src2;
                const unsigned int firstRegister = instruction.src1;

                if (firstRegister + argumentCount > 65535) {
                    errors.push_back(
                        location +
                        "argument register range exceeds the 16-bit register range"
                    );
                }

                if (target.isVariadic) {
                    if (argumentCount < target.parameterCount) {
                        errors.push_back(
                            location + "call to " +
                            functionName(target) +
                            " expects at least " +
                            std::to_string(target.parameterCount) +
                            " argument(s), got " +
                            std::to_string(argumentCount)
                        );
                    }
                } else if (argumentCount != target.parameterCount) {
                    errors.push_back(
                        location + "call to " +
                        functionName(target) +
                        " expects " +
                        std::to_string(target.parameterCount) +
                        " argument(s), got " +
                        std::to_string(argumentCount)
                    );
                }

                break;
            }

            case OpCode::CALL_INDIRECT: {
                const unsigned int firstRegister =
                    instruction.src2;

                const unsigned int argumentCount =
                    instruction.operand;

                if (firstRegister + argumentCount > 65535) {
                    errors.push_back(
                        location +
                        "indirect call argument register range exceeds the 16-bit register range"
                    );
                }

                break;
            }

            case OpCode::IS:
                if (
                    instruction.src2 ==
                    static_cast<std::uint8_t>(
                        IsTargetKind::Class
                    )
                ) {
                    if (
                        instruction.operand >=
                        bytecode.classes.size()
                    ) {
                        errors.push_back(
                            location +
                            "IS class index " +
                            std::to_string(instruction.operand) +
                            " is out of range"
                        );
                    } else if (
                        bytecode.classes[
                            instruction.operand
                        ].id != instruction.operand
                    ) {
                        errors.push_back(
                            location +
                            "IS class metadata ID does not match "
                            "class index"
                        );
                    }
                } else if (
                    instruction.src2 ==
                    static_cast<std::uint8_t>(
                        IsTargetKind::ValueType
                    )
                ) {
                    if (
                        instruction.operand >
                        static_cast<std::uint16_t>(
                            ValueType::Array
                        )
                    ) {
                        errors.push_back(
                            location +
                            "IS value type " +
                            std::to_string(instruction.operand) +
                            " is invalid"
                        );
                    }
                } else {
                    errors.push_back(
                        location +
                        "invalid IS target kind " +
                        std::to_string(
                            static_cast<unsigned int>(
                                instruction.src2
                            )
                        )
                    );
                }

                break;

            case OpCode::JUMP:
            case OpCode::JUMP_IF_FALSE:
            case OpCode::PUSH_HANDLER:
                if (
                    instruction.operand >=
                    bytecode.instructions.size()
                ) {
                    errors.push_back(
                        location + "target " +
                        std::to_string(instruction.operand) +
                        " is out of range"
                    );
                }
                break;

            case OpCode::NEW_OBJECT:
                if (instruction.operand >= bytecode.classes.size()) {
                    errors.push_back(
                        location + "class index " +
                        std::to_string(instruction.operand) +
                        " is out of range"
                    );
                }
                break;

            case OpCode::POP_HANDLER:
            case OpCode::THROW:
                break;

            default:
                break;
        }
    }

    std::map<ImportKey, std::vector<std::size_t>> occurrences;

    for (std::size_t i = 0; i < bytecode.imports.size(); ++i) {
        occurrences[
            makeImportKey(bytecode, bytecode.imports[i])
        ].push_back(i);
    }

    for (const auto& [key, indexes] : occurrences) {
        if (indexes.size() < 2) {
            continue;
        }

        const auto& [
            moduleName,
            importedFunction,
            ownerClass,
            isConstructor,
            signature
        ] = key;

        warnings.push_back(
            "duplicate import: " + quoteString(moduleName) +
            " :: " +
            (ownerClass.empty() ? "" : ownerClass + "::") +
            importedFunction + signature +
            " occurs " + std::to_string(indexes.size()) +
            " times"
        );
    }

    std::cout
        << "Errors: " << errors.size() << '\n'
        << "Warnings: " << warnings.size() << '\n';

    for (const std::string& error : errors) {
        std::cout << "  error: " << error << '\n';
    }

    for (const std::string& warning : warnings) {
        std::cout << "  warning: " << warning << '\n';
    }

    if (errors.empty()) {
        std::cout << "Bytecode is structurally valid.\n";
        return 0;
    }

    std::cout << "Bytecode is invalid.\n";
    return 1;
}

void printHelp(const char* programName) {
    std::cout
        << "kird - Kir bytecode inspector\n\n"
        << "Usage: "
        << (programName ? programName : "kird")
        << " [options] <file.bkir>\n\n"
        << "Options:\n"
        << "  --instructions          Show decoded instructions\n"
        << "  --no-constants          Hide the constant pool\n"
        << "  --no-functions          Hide the function table\n"
        << "  --no-imports            Hide import records\n"
        << "  --no-classes            Hide classes and fields\n"
        << "  --no-repeated-imports   Hide repeated-import report\n"
        << "  -h, --help              Show this help\n";
}

int inspectFile(
    const std::filesystem::path& filePath,
    const Options& options
) {
    try {
        const Bytecode bytecode = readBytecode(filePath);

        std::cout
            << "Kir Bytecode Inspector\n"
            << "File: " << KirPath::toUtf8(filePath) << '\n'
            << "Format: BKIR v1\n"
            << "Constants: " << bytecode.constantPool.constants.size() << '\n'
            << "Functions: " << bytecode.functions.size() << '\n'
            << "Imports: " << bytecode.imports.size() << '\n'
            << "Classes: " << bytecode.classes.size() << '\n'
            << "Globals: " << bytecode.globals.size() << '\n'
            << "Instructions: " << bytecode.instructions.size() << "\n\n";

        if (options.showConstants) {
            printConstants(bytecode);
        }

        if (options.showFunctions) {
            printFunctions(bytecode);
        }

        if (options.showImports) {
            printImports(bytecode);
        }

        printGlobals(bytecode);

        if (options.showRepeatedImports) {
            printRepeatedImports(bytecode);
        }

        if (options.showClasses) {
            printClasses(bytecode);
        }

        if (options.showInstructions) {
            printInstructions(bytecode);
        }

        return 0;
    } catch (const std::exception& error) {
        std::cerr
            << "kird: error: "
            << error.what()
            << '\n';

        return 1;
    }
}

} // namespace kird