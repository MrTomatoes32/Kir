#pragma once

#include <stdexcept>
#include <string>

enum class DiagnosticSeverity {
    Error,
    Warning,
    Note
};

enum class DiagnosticKind {
    UnexpectedToken,
    UnexpectedEof,
    ExpectedToken,
    ExpectedExpression,
    ExpectedType,
    ExpectedIdentifier,
    ExpectedStatement,
    InvalidSyntax,
    InvalidLiteral,
    InvalidEscape,
    InvalidNumber,

    UndefinedVariable,
    UndefinedFunction,
    UndefinedClass,
    UndefinedEnum,
    UndefinedField,
    UndefinedMethod,
    UndefinedConstructor,

    DuplicateVariable,
    DuplicateFunction,
    DuplicateClass,
    DuplicateEnum,
    DuplicateField,
    DuplicateMethod,
    DuplicateParameter,
    DuplicateGenericParameter,
    OutOfScope,

    TypeMismatch,
    InvalidType,
    UnknownType,
    InvalidArrayType,
    InvalidGenericType,
    WrongTypeArgumentCount,
    GenericTypeMismatch,
    CannotInferType,

    WrongArgumentCount,
    NoMatchingOverload,
    AmbiguousOverload,
    InvalidFunctionCall,
    InvalidMethodCall,
    InvalidFunctionReturn,
    MissingReturn,
    InvalidParameter,

    NoMatchingConstructor,
    AmbiguousConstructor,
    InvalidConstructor,
    InvalidConstructorCall,
    WrongConstructorArgumentCount,

    InvalidClass,
    InvalidFieldAccess,
    InvalidMethodAccess,
    PrivateField,
    PrivateMethod,
    PrivateConstructor,
    FieldNotFound,
    MethodNotFound,
    ConstructorNotFound,
    InvalidThis,

    GenericParameterConflict,
    GenericParameterNotFound,
    WrongGenericArgumentCount,
    InvalidGenericArgument,
    GenericInferenceFailed,
    GenericReturnTypeError,

    InvalidAssignment,
    ImmutableVariable,
    VariableAlreadyInitialized,
    UninitializedVariable,
    InvalidDeclaration,

    InvalidBinaryOperation,
    InvalidUnaryOperation,
    InvalidComparison,
    InvalidEquality,
    InvalidArithmetic,
    InvalidLogicalOperation,
    InvalidIndexOperation,

    NotAnArray,
    InvalidArrayIndex,
    ArrayIndexNotInteger,
    InvalidArrayElement,
    ArrayElementTypeMismatch,
    InvalidArrayInitializer,

    InvalidCondition,
    InvalidLoopCondition,
    BreakOutsideLoop,
    ContinueOutsideLoop,
    ReturnOutsideFunction,

    ReturnTypeMismatch,
    ReturnValueRequired,
    ReturnValueNotAllowed,

    ModuleNotFound,
    ImportNotFound,
    InvalidImport,
    DuplicateImport,
    SymbolNotExported,
    InvalidModuleName,

    AccessDenied,
    PrivateSymbol,
    ProtectedSymbol,
    PublicSymbolRequired,

    EnumNotFound,
    EnumValueNotFound,
    DuplicateEnumValue,
    InvalidEnumValue,
    InvalidEnumOperation,

    NativeFunctionError,
    NativeSymbolNotFound,
    InvalidNativeDeclaration,
    InvalidFfiType,
    UnsupportedFfiType,
    FfiSignatureMismatch,

    CodegenError,
    InvalidBytecode,
    InvalidRegister,
    RegisterOverflow,
    InvalidConstant,
    InvalidOpcode,
    InvalidBytecodeType,
    
    BytecodeLimitExceeded,
    InvalidBytecodeState,
    InvalidBytecodeReference,
    UnsupportedBytecodeFeature,
    InvalidBytecodeOperand
};

struct Diagnostic {
    DiagnosticSeverity severity;
    DiagnosticKind kind;
    std::string message;
    std::string file;
    std::string sourceLine;
    int line;
    int column;
    int length;
};

class CompilerError : public std::runtime_error {
public:
    CompilerError(
        DiagnosticKind kind,
        int line,
        int column,
        const std::string& message
    );

    DiagnosticKind kind() const noexcept;
    int line() const noexcept;
    int column() const noexcept;
    const std::string& message() const noexcept;

private:
    DiagnosticKind kind_;
    int line_;
    int column_;
    std::string message_;
};

const char* diagnosticSeverityName(
    DiagnosticSeverity severity
) noexcept;

const char* diagnosticKindName(
    DiagnosticKind kind
) noexcept;

std::string formatDiagnostic(
    const Diagnostic& diagnostic
);

std::string formatDiagnostic(
    DiagnosticSeverity severity,
    DiagnosticKind kind,
    const std::string& message,
    const std::string& file,
    const std::string& sourceLine,
    int line,
    int column,
    int length = 1
);
