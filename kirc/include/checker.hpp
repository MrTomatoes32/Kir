#pragma once

#include "tree.hpp"
#include "module.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class TypeChecker {
public:
    TypeChecker() = default;

    void check(
        const Program& program
    );

    void check(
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

private:
    struct ExpressionInfo {
        Type type;
        bool isNullLiteral = false;
        std::optional<std::int64_t> integerLiteral;
    };

    struct BinaryMethodResolution {
        const ModuleInfo* module = nullptr;
        const ::FunctionInfo* function = nullptr;
    };

    struct SmartCastInfo {
        Type type;
        std::size_t scopeIndex = 0;
    };

    using SmartCastTable =
        std::unordered_map<std::string, SmartCastInfo>;
        
    struct ConditionFacts {
        SmartCastTable whenTrue;
        SmartCastTable whenFalse;
    };

    struct DeclarationLocation {
        std::string packageName;
        std::string moduleName;
    };

    struct ClassInfo {
        const ClassDeclaration* declaration = nullptr;
        DeclarationLocation location;
    };

    struct CustomPrimitiveInfo {
        const CustomPrimitiveDeclaration* declaration = nullptr;
        DeclarationLocation location;
    };

    struct BinaryClassInfo {
        const ::ClassInfo* declaration = nullptr;
        const ModuleInfo* module = nullptr;
        DeclarationLocation location;
    };

    struct ConstructorInfo {
        const ConstructorDeclaration* declaration = nullptr;
        DeclarationLocation location;
    };

    struct EnumInfo {
        const EnumDeclaration* declaration = nullptr;
        const ::EnumInfo* binaryDeclaration = nullptr;
        Visibility visibility = Visibility::Private;
        DeclarationLocation location;
    };

    struct FunctionInfo {
        const FunctionDeclaration* declaration = nullptr;
        DeclarationLocation location;
    };

    struct GlobalVariableInfo {
        const VariableDeclaration* declaration = nullptr;
        Type type;
        Visibility visibility = Visibility::Private;
        DeclarationLocation location;
    };

    struct VariableInfo {
        Type type;
        bool isMutable = true;
    };

    using VariableTable =
        std::unordered_map<std::string, VariableInfo>;

    using GenericParameterTable =
        std::unordered_set<std::string>;

    std::unordered_map<
        std::string,
        std::vector<FunctionInfo>
    > functions;

    std::unordered_map<
        std::string,
        std::vector<ClassInfo>
    > classes;

    std::unordered_map<
        std::string,
        std::vector<CustomPrimitiveInfo>
    > customPrimitives;

    std::unordered_map<
        std::string,
        std::vector<BinaryClassInfo>
    > binaryClasses;

    std::unordered_map<
        const ClassDeclaration*,
        const ClassDeclaration*
    > classBaseDeclarations;

    std::unordered_map<
        std::string,
        std::vector<ConstructorInfo>
    > constructors;

    std::unordered_map<
        std::string,
        std::vector<EnumInfo>
    > enums;

    std::unordered_map<
        std::string,
        std::vector<GlobalVariableInfo>
    > globalVariables;

    std::unordered_map<
        const FunctionDeclaration*,
        DeclarationLocation
    > functionLocations;

    std::unordered_map<
        const ClassDeclaration*,
        DeclarationLocation
    > classLocations;

    std::unordered_map<
        const ConstructorDeclaration*,
        DeclarationLocation
    > constructorLocations;

    std::unordered_map<
        const EnumDeclaration*,
        DeclarationLocation
    > enumLocations;

    std::unordered_map<
        const VariableDeclaration*,
        DeclarationLocation
    > variableLocations;

    std::vector<VariableTable> scopes;

    std::vector<SmartCastTable> smartCastScopes;

    const FunctionDeclaration* currentFunction = nullptr;
    const ConstructorDeclaration* currentConstructor = nullptr;
    const ClassDeclaration* currentClass = nullptr;
    const CustomPrimitiveDeclaration* currentCustomPrimitive = nullptr;
    const EnumDeclaration* currentEnum = nullptr;
    const Program* currentProgram = nullptr;

    std::string currentPackageName;
    std::string currentModuleName;

    std::unordered_set<std::string> currentImports;

    std::unordered_map<
        std::string,
        std::string
    > currentImportAliases;

    GenericParameterTable currentClassGenericParameters;
    GenericParameterTable currentFunctionGenericParameters;
    
    std::unordered_map<
        const ClassDeclaration*,
        GenericParameterTable
    > classGenericParameterRegistry;

    const std::unordered_map<
        std::string,
        std::unique_ptr<Program>
    >* moduleGraph = nullptr;
    
    const std::unordered_map<
        std::string,
        ModuleInfo
    >* binaryModuleGraph = nullptr;

    void checkProgram(
        const Program& program
    );

    void prepareModules(
        const std::unordered_map<
            std::string,
            std::unique_ptr<Program>
        >& modules
    );

    void prepareClassHierarchy(
        const Program& program,
        const std::string& moduleName
    );

    void validateClassHierarchy() const;

    const ClassDeclaration& lookupBaseClass(
        const ClassDeclaration& classDeclaration
    ) const;

    void collectFunctions(
        const Program& program,
        const std::string& moduleName
    );

    void collectClasses(
        const Program& program,
        const std::string& moduleName
    );

    void collectCustomPrimitives(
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

    void collectGlobalVariables(
        const Program& program,
        const std::string& moduleName
    );

    void checkTopLevelStatement(
        const Statement& statement
    );

    void checkStatement(
        const Statement& statement
    );

    ExpressionInfo checkExpression(
        const Expression& expression
    );

    ExpressionInfo checkExpression(
        const Expression& expression,
        const Type* expectedType
    );

    void checkExpressionStatement(
        const ExpressionStatement& statement
    );

    void checkVariableDeclaration(
        const VariableDeclaration& statement
    );

    void checkAssignment(
        const Assignment& statement
    );

    void checkIf(
        const IfStatement& statement
    );

    void checkWhile(
        const WhileStatement& statement
    );

    void checkFor(
        const ForStatement& statement
    );

    void checkBreak(
        const BreakStatement& statement
    );

    void checkContinue(
        const ContinueStatement& statement
    );

    void checkReturn(
        const ReturnStatement& statement
    );

    void checkThrow(
        const ThrowStatement& statement
    );

    void checkTry(
        const TryStatement& statement
    );

    void checkFunction(
        const FunctionDeclaration& statement
    );

    void checkExternLibrary(
        const ExternLibraryDeclaration& statement
    );

    void checkConstructor(
        const ConstructorDeclaration& statement
    );

    void checkClass(
        const ClassDeclaration& statement
    );

    void checkCustomPrimitive(
        const CustomPrimitiveDeclaration& declaration
    );

    const CustomPrimitiveInfo* lookupCustomPrimitive(
        const std::string& name
    ) const;

    Type customPrimitiveBaseType(
        const CustomPrimitiveDeclaration& declaration
    ) const;

    const FunctionDeclaration& resolveCustomPrimitiveMethod(
        const CustomPrimitiveInfo& primitive,
        const std::string& name,
        const std::vector<ExpressionInfo>& arguments
    ) const;

    void checkEnum(
        const EnumDeclaration& statement
    );

    void checkEnumConstant(
        const EnumDeclaration& enumDeclaration,
        const EnumConstant& constant
    );

    ExpressionInfo checkIntegerLiteral(
        const IntegerLiteral& expression,
        const Type* expectedType
    );

    ExpressionInfo checkFloatLiteral(
        const FloatLiteral& expression
    );

    ExpressionInfo checkStringLiteral(
        const StringLiteral& expression
    );

    ExpressionInfo checkInterpolatedString(
        const InterpolatedString& expression
    );

    ExpressionInfo checkCharLiteral(
        const CharLiteral& expression
    );

    ExpressionInfo checkBoolLiteral(
        const BoolLiteral& expression
    );

    ExpressionInfo checkNullLiteral(
        const NullLiteral& expression
    );

    ExpressionInfo checkIdentifier(
        const Identifier& expression
    );

    ExpressionInfo checkMemberAccessExpression(
        const MemberAccessExpression& expression
    );

    ExpressionInfo checkIndexExpression(
        const IndexExpression& expression
    );

    ExpressionInfo checkThisExpression(
        const ThisExpression& expression
    );

    ExpressionInfo checkNewExpression(
        const NewExpression& expression
    );

    ExpressionInfo checkNewArrayExpression(
        const NewArrayExpression& expression
    );

    ExpressionInfo checkArrayLiteralExpression(
        const ArrayLiteralExpression& expression,
        const Type* expectedType
    );

    ExpressionInfo checkBinaryExpression(
        const BinaryExpression& expression,
        const Type* expectedType
    );

    ExpressionInfo checkComparisonExpression(
        const ComparisonExpression& expression
    );

    ExpressionInfo checkLogicalExpression(
        const LogicalExpression& expression
    );

    ExpressionInfo checkUnaryExpression(
        const UnaryExpression& expression,
        const Type* expectedType
    );

    ExpressionInfo checkAwaitExpression(
        const AwaitExpression& expression
    );

    ExpressionInfo checkIsExpression(
        const IsExpression& expression
    );

    ExpressionInfo checkRangeExpression(
        const RangeExpression& expression
    );

    ExpressionInfo checkCallExpression(
        const CallExpression& expression
    );

    ExpressionInfo checkFunctionCallResult(
        const FunctionDeclaration& function,
        const std::vector<Type>& typeArguments
    ) const;

    BinaryMethodResolution resolveBinaryMethod(
        const std::string& className,
        const std::string& methodName,
        const std::vector<ExpressionInfo>& arguments
    ) const;

    BinaryMethodResolution resolveBinaryEnumMethod(
        const ::EnumInfo& enumInfo,
        const std::string& methodName,
        const std::vector<ExpressionInfo>& arguments
    ) const;

    const ::FunctionInfo& resolveBinaryFunction(
        const std::string& name,
        const std::vector<ExpressionInfo>& arguments,
        const std::string& moduleName
    ) const;

    const FunctionDeclaration& resolveFunction(
        const std::string& name,
        const std::vector<ExpressionInfo>& arguments,
        const std::vector<Type>& typeArguments,
        const std::string& moduleName = ""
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
        const std::vector<ExpressionInfo>& arguments,
        const std::vector<Type>& typeArguments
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

    const VariableDeclaration& lookupField(
        const ClassDeclaration& classDeclaration,
        const std::string& name
    ) const;

    const VariableDeclaration& lookupEnumField(
        const EnumDeclaration& enumDeclaration,
        const std::string& name
    ) const;

    const EnumConstant& lookupEnumConstant(
        const EnumDeclaration& enumDeclaration,
        const std::string& name
    ) const;

    const ClassDeclaration& lookupClass(
        const std::string& name
    ) const;

    const BinaryClassInfo* lookupBinaryClass(
        const std::string& name
    ) const;

    bool hasAccessibleClass(
        const std::string& name
    ) const;

    bool isSubclassOf(
        const std::string& className,
        const std::string& baseClassName
    ) const;

    const EnumInfo& lookupEnumInfo(
        const std::string& name
    ) const;

    const EnumDeclaration& lookupEnum(
        const std::string& name
    ) const;

    Type lookupGlobalVariable(
        const std::string& name
    ) const;

    void declareVariable(
        const std::string& name,
        const Type& type,
        bool isMutable = true
    );

    Type lookupVariable(
        const std::string& name
    ) const;

    Type resolveType(
        const Type& type
    ) const;

    void validateType(
        const Type& type
    ) const;

    void validateGenericArguments(
        const Type& type
    ) const;

    bool isGenericParameter(
        const std::string& name
    ) const;

    bool isClassGenericParameter(
        const std::string& name
    ) const;

    bool isFunctionGenericParameter(
        const std::string& name
    ) const;

    const GenericParameter& lookupClassGenericParameter(
        const std::string& name
    ) const;

    const GenericParameter& lookupFunctionGenericParameter(
        const std::string& name
    ) const;

    void enterClassGenericParameters(
        const ClassDeclaration& classDeclaration
    );

    void enterFunctionGenericParameters(
        const FunctionDeclaration& functionDeclaration
    );

    void clearGenericParameters();

    static Type makeGenericParameterType(
        const std::string& name
    );

    static bool sameGenericParameters(
        const std::vector<GenericParameter>& left,
        const std::vector<GenericParameter>& right
    );

    static bool sameGenericArguments(
        const std::vector<Type>& left,
        const std::vector<Type>& right
    );

    static bool sameTypeIgnoringNullability(
        const Type& left,
        const Type& right
    );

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

    static std::string moduleNameFromPath(
        const std::string& modulePath
    );

    static std::string moduleNameFromProgram(
        const Program& program,
        const std::string& modulePath
    );

    std::string resolveImportedModuleName(
        const ImportDeclaration& import
    ) const;

    static bool sameSignature(
        const FunctionDeclaration& left,
        const FunctionDeclaration& right
    );

    static bool sameConstructorSignature(
        const ConstructorDeclaration& left,
        const ConstructorDeclaration& right
    );

    void pushScope();

    void popScope();

    void invalidateSmartCast(
        const std::string& name
    );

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

    static bool sameType(
        const Type& left,
        const Type& right
    );

    bool isAssignable(
        const Type& target,
        const ExpressionInfo& value
    ) const;

    static bool isByteLiteralInRange(
        const IntegerLiteral& expression
    );

    static std::string typeName(
        const Type& type
    );

    static std::string signatureName(
        const std::string& name,
        const std::vector<Type>& parameters
    );

    static std::string constructorSignatureName(
        const std::string& className,
        const std::vector<Type>& parameters
    );

    [[noreturn]] static void error(
        const std::string& message
    );
};