#pragma once

#include "opcodes.hpp"
#include "tree.hpp"
#include "error.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <functional>

using RegisterIndex = std::uint16_t;

namespace BytecodeError {

[[noreturn]] inline void error(
    DiagnosticKind kind,
    const std::string& message
) {
    throw CompilerError(
        kind,
        0,
        0,
        "Bytecode error: " + message
    );
}

}

struct NullValue {
    friend bool operator==(
        const NullValue&,
        const NullValue&
    ) {
        return true;
    }

    friend bool operator!=(
        const NullValue&,
        const NullValue&
    ) {
        return false;
    }
};

struct KirSize {
    std::intptr_t value;

    friend bool operator==(
        const KirSize& left,
        const KirSize& right
    ) {
        return left.value == right.value;
    }

    friend bool operator!=(
        const KirSize& left,
        const KirSize& right
    ) {
        return left.value != right.value;
    }
};

struct KirUSize {
    std::uintptr_t value;

    friend bool operator==(
        const KirUSize& left,
        const KirUSize& right
    ) {
        return left.value == right.value;
    }

    friend bool operator!=(
        const KirUSize& left,
        const KirUSize& right
    ) {
        return left.value != right.value;
    }
};

using Constant = std::variant<
    std::int8_t,
    std::uint8_t,
    std::int16_t,
    std::uint16_t,
    std::int32_t,
    std::uint32_t,
    std::int64_t,
    std::uint64_t,
    KirSize,
    KirUSize,
    double,
    std::string,
    bool,
    char32_t,
    NullValue
>;

struct ConstantPool {
    std::vector<Constant> constants;

    std::uint16_t add(Constant constant) {
        if (constants.size() >= 65535) {
            throw std::runtime_error(
                "Constant pool limit exceeded"
            );
        }

        constants.push_back(
            std::move(constant)
        );

        return static_cast<std::uint16_t>(
            constants.size() - 1
        );
    }
};

struct Instruction {
    OpCode opcode;

    RegisterIndex dst = 0;
    RegisterIndex src1 = 0;
    RegisterIndex src2 = 0;

    std::uint16_t operand = 0;
};

struct VariableInfo {
    RegisterIndex reg = 0;
    Type type;
};

struct GlobalVariableInfo {
    std::string name;
    std::string moduleName;
    Type type;
    Visibility visibility = Visibility::Private;
};

struct FunctionInfo {
    std::string name;

    std::string ownerClass;
    bool isConstructor = false;

    std::uint16_t address = 0;

    std::uint8_t parameterCount = 0;
    RegisterIndex registerCount = 0;

    bool isExtern = false;
    bool isVariadic = false;
    bool isAsync = false;

    std::string externLibraryPath;

    std::vector<Type> parameterTypes;

    Type returnType;

    bool hasReturnType = false;

    std::vector<Type> genericArguments;

    std::string specializationKey;

    Visibility visibility = Visibility::Private;
};

inline constexpr char moduleInitializerFunctionName[] =
    "\x01kir.module.init";

struct BytecodeImport {
    std::uint16_t functionIndex = 0;

    std::string moduleName;
    std::string functionName;
    
    std::string ownerClass;
    bool isConstructor = false;
};

struct FieldInfo {
    std::string name;

    std::uint16_t index = 0;

    Type type;

    Visibility visibility = Visibility::Private;
};

struct ClassInfo {
    std::string name;

    std::uint16_t id = 0;

    Visibility visibility = Visibility::Private;

    bool isDeclared = false;

    bool hasBaseClass = false;
    std::uint16_t baseClassId = 0;

    std::vector<FieldInfo> fields;

    std::unordered_map<
        std::string,
        std::uint16_t
    > fieldIndices;

    std::vector<Type> genericArguments;

    std::string specializationKey;
};

inline constexpr char enumVariantFieldName[] =
    "\x01kir.enum.variant";

struct EnumConstantInfo {
    std::string name;

    std::uint16_t index = 0;
};

struct EnumInfo {
    std::string name;
    std::string moduleName;

    std::uint16_t id = 0;

    Visibility visibility = Visibility::Private;

    std::vector<FieldInfo> fields;

    std::unordered_map<
        std::string,
        std::uint16_t
    > fieldIndices;

    std::vector<EnumConstantInfo> constants;

    std::unordered_map<
        std::string,
        std::uint16_t
    > constantIndices;

    std::uint16_t constructorFunctionIndex = 0;
};

struct ArrayTypeInfo {
    Type type;
};

struct ModuleInfo {
    std::string moduleName;

    std::vector<FunctionInfo> functions;

    std::vector<GlobalVariableInfo> globals;

    std::vector<ClassInfo> classes;

    std::vector<EnumInfo> enums;
};

std::vector<const ClassInfo*> findBinaryClassHierarchy(
    const ModuleInfo& module,
    const std::string& className
);

struct Bytecode {
    ConstantPool constantPool;

    std::vector<Instruction> instructions;

    std::vector<FunctionInfo> functions;

    std::vector<GlobalVariableInfo> globals;

    std::vector<ClassInfo> classes;

    std::vector<EnumInfo> enums;

    std::vector<ArrayTypeInfo> arrayTypes;

    std::vector<BytecodeImport> imports;

    std::string genericSource;
};

class BytecodeGenerator {
public:
    BytecodeGenerator() = default;

    Bytecode generate(
        const Program& program
    );

    Bytecode generate(
        const Program& program,
        const std::unordered_map<
            std::string,
            std::unique_ptr<Program>
        >& modules,
        const std::unordered_map<
            std::string,
            ModuleInfo
        >& binaryModules
    );

    Bytecode generate(
        const Program& program,
        const std::unordered_map<
            std::string,
            std::unique_ptr<Program>
        >& modules,
        const std::unordered_map<
            std::string,
            ModuleInfo
        >& binaryModules,
        const std::string& moduleName
    );
    
    static std::string typeName(
        const Type& type
    );

private:
    struct LoopContext {
        std::vector<std::size_t> breakJumps;
        std::vector<std::size_t> continueJumps;
        std::size_t tryDepth = 0;
    };

    struct TryContext {
        const std::vector<
            std::unique_ptr<Statement>
        >* finallyBody = nullptr;
    };

    struct ExpressionInfo {
        Type type;
        bool isNullLiteral = false;
        std::optional<std::int64_t> integerLiteral;
    };

    struct BinaryMethodResolution {
        const ModuleInfo* module = nullptr;
        const ::FunctionInfo* function = nullptr;
    };
    
    using SmartCastTable =
        std::unordered_map<std::string, Type>;

    struct ConditionFacts {
        SmartCastTable whenTrue;
        SmartCastTable whenFalse;
    };

    struct DeclarationLocation {
        std::string packageName;
        std::string moduleName;
    };

    std::unordered_map<
        std::string,
        std::vector<const CustomPrimitiveDeclaration*>
    > customPrimitiveDeclarations;

    std::unordered_map<
        const CustomPrimitiveDeclaration*,
        DeclarationLocation
    > customPrimitiveLocations;

    struct FunctionSpecialization {
        const FunctionDeclaration* declaration = nullptr;
        std::vector<Type> genericArguments;
        std::uint16_t functionIndex = 0;
        std::string key;
        const ClassDeclaration* classDeclaration = nullptr;
    };

    struct ClassSpecialization {
        const ClassDeclaration* declaration = nullptr;
        std::vector<Type> genericArguments;
        std::uint16_t classIndex = 0;
        std::string key;
    };

    Bytecode bytecode;

    RegisterIndex nextRegister = 0;

    std::unordered_map<
        std::string,
        VariableInfo
    > variables;
    
    std::unordered_map<
        std::string,
        std::uint16_t
    > globalVariables;
    
    std::vector<SmartCastTable> smartCastScopes;

    std::unordered_map<
        std::string,
        std::uint16_t
    > functions;

    std::unordered_map<
        std::string,
        const FunctionDeclaration*
    > functionDeclarations;

    std::unordered_map<
        const VariableDeclaration*,
        std::uint16_t
    > globalVariableIndices;

    std::unordered_map<
        const VariableDeclaration*,
        DeclarationLocation
    > globalVariableLocations;

    std::unordered_map<
        const FunctionDeclaration*,
        DeclarationLocation
    > functionLocations;

    std::unordered_map<
        const FunctionDeclaration*,
        std::uint16_t
    > functionIndices;

    std::unordered_map<
        std::string,
        std::uint16_t
    > specializedFunctions;

    std::unordered_map<
        std::string,
        FunctionSpecialization
    > functionSpecializations;

    std::vector<
        std::string
    > pendingFunctionSpecializations;

    std::vector<
        std::string
    > pendingMethodSpecializations;

    std::unordered_map<
        std::string,
        std::uint16_t
    > methods;

    std::unordered_map<
        std::string,
        const FunctionDeclaration*
    > methodDeclarations;

    std::unordered_map<
        const FunctionDeclaration*,
        std::uint16_t
    > methodIndices;

    std::unordered_map<
        std::string,
        std::uint16_t
    > specializedMethods;

    std::unordered_map<
        std::string,
        FunctionSpecialization
    > methodSpecializations;

    std::unordered_map<
        const ConstructorDeclaration*,
        DeclarationLocation
    > constructorLocations;

    std::unordered_map<
        const ConstructorDeclaration*,
        std::uint16_t
    > constructorIndices;

    std::vector<
        std::unique_ptr<ConstructorDeclaration>
    > implicitConstructors;

    std::unordered_map<
        const ClassDeclaration*,
        const ConstructorDeclaration*
    > implicitConstructorDeclarations;

    std::unordered_map<
        std::string,
        std::uint16_t
    > classes;

    std::unordered_map<
        std::string,
        const ClassDeclaration*
    > classDeclarations;

    std::unordered_map<
        const ClassDeclaration*,
        DeclarationLocation
    > classLocations;

    std::unordered_map<
        const ClassDeclaration*,
        std::uint16_t
    > classIndices;

    std::unordered_map<
        std::string,
        std::uint16_t
    > specializedClasses;

    std::unordered_map<
        std::string,
        ClassSpecialization
    > classSpecializations;

    std::unordered_map<
        std::string,
        std::uint16_t
    > enums;

    std::unordered_map<
        std::string,
        EnumInfo
    > importedEnums;

    std::unordered_map<
        std::string,
        const EnumDeclaration*
    > enumDeclarations;

    std::unordered_map<
        const EnumDeclaration*,
        DeclarationLocation
    > enumLocations;

    std::unordered_map<
        const EnumDeclaration*,
        std::uint16_t
    > enumIndices;

    std::vector<LoopContext> loopStack;

    std::vector<TryContext> tryStack;

    bool insideFunction = false;

    std::uint16_t currentFunctionIndex = 0;

    const FunctionDeclaration* currentFunction =
        nullptr;

    const ConstructorDeclaration* currentConstructor =
        nullptr;

    const ClassDeclaration* currentClass =
        nullptr;

    const CustomPrimitiveDeclaration* currentCustomPrimitive =
        nullptr;

    const EnumDeclaration* currentEnum =
        nullptr;

    const std::unordered_map<
        std::string,
        std::unique_ptr<Program>
    >* moduleGraph = nullptr;
    
    const std::unordered_map<
        std::string,
        ModuleInfo
    >* binaryModuleGraph = nullptr;

    std::unordered_map<
        std::string,
        std::string
    > currentImportAliases;

    void setModuleContext(
        const Program& program,
        const std::string& moduleName
    );

    void setDeclarationModuleContext(
        const DeclarationLocation& location
    );

    std::string resolveImportedModuleName(
        const std::string& importPath
    ) const;

    const Program& resolveImportedModule(
        const std::string& moduleName
    ) const;

    const FunctionDeclaration& resolveImportedFunction(
        const Program& module,
        const std::string& name,
        const std::vector<ExpressionInfo>& arguments,
        const std::vector<Type>& typeArguments
    ) const;

    RegisterIndex thisRegister = 0;

    std::string currentPackageName;

    std::string currentModuleName;

    std::unordered_set<
        std::string
    > currentImports;

    RegisterIndex allocateRegister();

    void reset();

    static std::string globalVariableKey(
        const std::string& moduleName,
        const std::string& variableName
    );

    static std::string enumConstantGlobalName(
        const std::string& enumName,
        const std::string& constantName
    );

    std::optional<std::uint16_t> resolveGlobalVariableIndex(
        const std::string& name
    ) const;

    std::uint16_t registerGlobalVariable(
        const VariableDeclaration& declaration,
        const std::string& moduleName
    );

    void collectGlobalVariables(
        const Program& program,
        const std::string& moduleName
    );

    void collectDeclarations(
        const Program& program,
        const std::string& moduleName
    );

    void collectFunctions(
        const Program& program,
        const std::string& moduleName
    );

    void collectClasses(
        const Program& program,
        const std::string& moduleName
    );

    void collectConstructors(
        const Program& program,
        const std::string& moduleName
    );

    void collectEnums(
        const Program& program,
        const std::string& moduleName
    );

    void generateModule(
        const Program& program,
        const std::string& moduleName
    );

    void generateModuleInitializer(
        const Program& program,
        const std::string& moduleName
    );

    void registerModuleInitializerImports();

    void generateStatement(
        const Statement& statement
    );

    void generateExpressionStatement(
        const ExpressionStatement& statement
    );

    RegisterIndex generateExpression(
        const Expression& expression,
        const Type* expectedType = nullptr
    );

    RegisterIndex generateIntegerLiteral(
        const IntegerLiteral& expression,
        const Type* expectedType
    );

    RegisterIndex generateFloatLiteral(
        const FloatLiteral& expression
    );

    RegisterIndex generateStringLiteral(
        const StringLiteral& expression
    );

    RegisterIndex generateInterpolatedString(
        const InterpolatedString& expression
    );

    RegisterIndex generateCharLiteral(
        const CharLiteral& expression
    );

    RegisterIndex generateBoolLiteral(
        const BoolLiteral& expression
    );

    RegisterIndex generateNullLiteral(
        const NullLiteral& expression
    );

    RegisterIndex generateIdentifier(
        const Identifier& expression
    );

    RegisterIndex generateMemberAccessExpression(
        const MemberAccessExpression& expression
    );

    RegisterIndex generateIndexExpression(
        const IndexExpression& expression
    );

    RegisterIndex generateThisExpression(
        const ThisExpression& expression
    );

    RegisterIndex generateClassMethodExpression(
        const ClassMethodExpression& expression
    );

    RegisterIndex generateNewExpression(
        const NewExpression& expression
    );

    RegisterIndex generateNewArrayExpression(
        const NewArrayExpression& expression
    );

    RegisterIndex generateArrayLiteralExpression(
        const ArrayLiteralExpression& expression,
        const Type* expectedType
    );

    RegisterIndex generateBinaryExpression(
        const BinaryExpression& expression
    );

    RegisterIndex generateComparisonExpression(
        const ComparisonExpression& expression
    );

    RegisterIndex generateLogicalExpression(
        const LogicalExpression& expression
    );

    RegisterIndex generateUnaryExpression(
        const UnaryExpression& expression,
        const Type* expectedType
    );

    RegisterIndex generateAwaitExpression(
        const AwaitExpression& expression
    );

    RegisterIndex generateIsExpression(
        const IsExpression& expression
    );

    RegisterIndex generateRangeExpression(
        const RangeExpression& expression
    );

    RegisterIndex generateCallExpression(
        const CallExpression& expression,
        bool allowNoReturn = false
    );

    void generateVariableDeclaration(
        const VariableDeclaration& statement
    );

    void generateAssignment(
        const Assignment& statement
    );

    void generateIf(
        const IfStatement& statement
    );

    void generateWhile(
        const WhileStatement& statement
    );

    void generateFor(
        const ForStatement& statement
    );

    void generateReturn(
        const ReturnStatement& statement
    );

    void generateThrow(
        const ThrowStatement& statement
    );

    void generateTry(
        const TryStatement& statement
    );

    void emitControlExit(
        std::size_t targetTryDepth
    );

    void generateFunction(
        const FunctionDeclaration& statement,
        std::uint16_t functionIndex,
        const ClassDeclaration* classDeclaration,
        const EnumDeclaration* enumDeclaration = nullptr,
        const std::vector<Type>* genericArguments = nullptr,
        const CustomPrimitiveDeclaration* customPrimitiveDeclaration = nullptr
    );

    void generateConstructor(
        const ConstructorDeclaration& statement,
        std::uint16_t functionIndex,
        const ClassDeclaration& classDeclaration
    );

    void generateClass(
        const ClassDeclaration& classDeclaration
    );

    void generateFieldInitializers(
        const ClassDeclaration& classDeclaration
    );

    void generateEnum(
        const EnumDeclaration& enumDeclaration
    );

    void generateBreak();

    void generateContinue();

    ExpressionInfo expressionInfo(
        const Expression& expression
    ) const;

    BinaryMethodResolution resolveBinaryMethod(
        const std::string& className,
        const std::string& methodName,
        const std::vector<ExpressionInfo>& arguments
    ) const;

    ConditionFacts collectConditionFacts(
        const Expression& expression
    ) const;

    SmartCastTable mergeSmartCastFacts(
        const SmartCastTable& left,
        const SmartCastTable& right
    ) const;

    SmartCastTable intersectSmartCastFacts(
        const SmartCastTable& left,
        const SmartCastTable& right
    ) const;

    void applySmartCastFacts(
        const SmartCastTable& facts
    );

    void invalidateSmartCast(
        const std::string& name
    );

    bool isTypeAssignable(
        const Type& target,
        const Type& value
    ) const;

    const FunctionDeclaration& resolveFunction(
        const std::string& name,
        const std::vector<ExpressionInfo>& arguments,
        const std::vector<Type>& typeArguments
    ) const;

    const FunctionDeclaration& resolveMethod(
        const ClassDeclaration& classDeclaration,
        const Type& objectType,
        const std::string& name,
        const std::vector<ExpressionInfo>& arguments,
        const std::vector<Type>& typeArguments
    ) const;

    const FunctionDeclaration& resolveClassMethod(
        const ClassMethodExpression& expression,
        const std::vector<ExpressionInfo>& arguments
    ) const;

    const ConstructorDeclaration& resolveConstructor(
        const ClassDeclaration& classDeclaration,
        const std::vector<ExpressionInfo>& arguments,
        const std::vector<Type>& typeArguments
    ) const;

    const FunctionDeclaration& resolveEnumMethod(
        const EnumDeclaration& enumDeclaration,
        const std::string& name,
        const std::vector<ExpressionInfo>& arguments
    ) const;

    const ClassDeclaration& lookupClass(
        const std::string& name
    ) const;

    const CustomPrimitiveDeclaration& lookupCustomPrimitive(
        const std::string& name
    ) const;

    const FunctionDeclaration& resolveCustomPrimitiveMethod(
        const CustomPrimitiveDeclaration& declaration,
        const std::string& name,
        const std::vector<ExpressionInfo>& arguments
    ) const;

    const EnumDeclaration& lookupEnum(
        const std::string& name
    ) const;

    const ClassInfo& getClassInfo(
        const std::string& name
    ) const;

    const FieldInfo& getFieldInfo(
        const ClassInfo& classInfo,
        const std::string& name
    ) const;

    const EnumInfo& getEnumInfo(
        const std::string& name
    ) const;

    const FieldInfo& getEnumFieldInfo(
        const EnumInfo& enumInfo,
        const std::string& name
    ) const;

    const EnumConstantInfo& getEnumConstantInfo(
        const EnumInfo& enumInfo,
        const std::string& name
    ) const;

    std::uint16_t registerClass(
        const ClassDeclaration& classDeclaration
    );

    std::uint16_t registerConstructor(
        const ClassDeclaration& classDeclaration,
        const ConstructorDeclaration& constructor,
        std::uint16_t index
    );

    std::uint16_t registerEnum(
        const EnumDeclaration& enumDeclaration
    );

    void registerFunction(
        const FunctionDeclaration& function,
        std::uint16_t index,
        const std::string& moduleName
    );

    void registerMethod(
        const ClassDeclaration& classDeclaration,
        const FunctionDeclaration& function,
        std::uint16_t index
    );

    void registerEnumMethod(
        const EnumDeclaration& enumDeclaration,
        const FunctionDeclaration& function,
        std::uint16_t index
    );

    std::uint16_t specializeFunction(
        const FunctionDeclaration& function,
        const std::vector<Type>& typeArguments
    );

    std::uint16_t specializeMethod(
        const ClassDeclaration& classDeclaration,
        const FunctionDeclaration& function,
        const std::vector<Type>& typeArguments
    );

    std::uint16_t specializeClass(
        const ClassDeclaration& classDeclaration,
        const std::vector<Type>& typeArguments
    );

    std::string specializationKey(
        const std::string& name,
        const std::vector<Type>& typeArguments
    ) const;

    std::vector<Type> substituteGenericTypes(
        const std::vector<Type>& types,
        const std::vector<GenericParameter>& parameters,
        const std::vector<Type>& arguments
    ) const;

    Type substituteGenericType(
        const Type& type,
        const std::vector<GenericParameter>& parameters,
        const std::vector<Type>& arguments
    ) const;

    bool canAccess(
        Visibility visibility,
        const std::string& declarationPackage,
        const std::string& declarationModule,
        const ClassDeclaration* declarationClass
    ) const;

    bool canAccessBinaryFunction(
        const ::FunctionInfo& function,
        const ModuleInfo& module
    ) const;

    bool canAccessEnum(
        Visibility visibility,
        const std::string& declarationPackage,
        const std::string& declarationModule,
        const EnumDeclaration* declarationEnum
    ) const;

    static std::string moduleImportName(
        const Program& program,
        const std::string& moduleName
    );

    static std::string packageToPath(
        const std::string& packageName
    );

    static std::string functionKey(
        const std::string& name,
        const std::vector<Type>& parameters
    );

    static std::string methodKey(
        const std::string& className,
        const std::string& name,
        const std::vector<Type>& parameters
    );

    static std::string constructorKey(
        const std::string& className,
        const std::vector<Type>& parameters
    );

    static std::string enumMethodKey(
        const std::string& enumName,
        const std::string& name,
        const std::vector<Type>& parameters
    );

    static bool sameType(
        const Type& left,
        const Type& right
    );

    bool isAssignable(
        const Type& target,
        const ExpressionInfo& value
    ) const;

    static std::string signatureName(
        const std::string& name,
        const std::vector<Type>& parameters
    );
};