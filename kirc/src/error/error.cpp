#include "error.hpp"

#include <algorithm>
#include <sstream>
#include <string>

CompilerError::CompilerError(
    DiagnosticKind kind,
    int line,
    int column,
    const std::string& message
)
    : std::runtime_error(message),
      kind_(kind),
      line_(line),
      column_(column),
      message_(message) {
}

DiagnosticKind CompilerError::kind() const noexcept {
    return kind_;
}

int CompilerError::line() const noexcept {
    return line_;
}

int CompilerError::column() const noexcept {
    return column_;
}

const std::string& CompilerError::message() const noexcept {
    return message_;
}

const char* diagnosticSeverityName(
    DiagnosticSeverity severity
) noexcept {
    switch (severity) {
        case DiagnosticSeverity::Error:
            return "error";

        case DiagnosticSeverity::Warning:
            return "warning";

        case DiagnosticSeverity::Note:
            return "note";
    }

    return "error";
}

const char* diagnosticKindName(
    DiagnosticKind kind
) noexcept {
    switch (kind) {
        case DiagnosticKind::UnexpectedToken:
            return "unexpected-token";

        case DiagnosticKind::UnexpectedEof:
            return "unexpected-eof";

        case DiagnosticKind::ExpectedToken:
            return "expected-token";

        case DiagnosticKind::ExpectedExpression:
            return "expected-expression";

        case DiagnosticKind::ExpectedType:
            return "expected-type";

        case DiagnosticKind::ExpectedIdentifier:
            return "expected-identifier";

        case DiagnosticKind::ExpectedStatement:
            return "expected-statement";

        case DiagnosticKind::InvalidSyntax:
            return "invalid-syntax";

        case DiagnosticKind::InvalidLiteral:
            return "invalid-literal";

        case DiagnosticKind::InvalidEscape:
            return "invalid-escape";

        case DiagnosticKind::InvalidNumber:
            return "invalid-number";

        case DiagnosticKind::UndefinedVariable:
            return "undefined-variable";

        case DiagnosticKind::UndefinedFunction:
            return "undefined-function";

        case DiagnosticKind::UndefinedClass:
            return "undefined-class";

        case DiagnosticKind::UndefinedEnum:
            return "undefined-enum";

        case DiagnosticKind::UndefinedField:
            return "undefined-field";

        case DiagnosticKind::UndefinedMethod:
            return "undefined-method";

        case DiagnosticKind::UndefinedConstructor:
            return "undefined-constructor";

        case DiagnosticKind::DuplicateVariable:
            return "duplicate-variable";

        case DiagnosticKind::DuplicateFunction:
            return "duplicate-function";

        case DiagnosticKind::DuplicateClass:
            return "duplicate-class";

        case DiagnosticKind::DuplicateEnum:
            return "duplicate-enum";

        case DiagnosticKind::DuplicateField:
            return "duplicate-field";

        case DiagnosticKind::DuplicateMethod:
            return "duplicate-method";

        case DiagnosticKind::DuplicateParameter:
            return "duplicate-parameter";

        case DiagnosticKind::DuplicateGenericParameter:
            return "duplicate-generic-parameter";

        case DiagnosticKind::OutOfScope:
            return "out-of-scope";

        case DiagnosticKind::TypeMismatch:
            return "type-mismatch";

        case DiagnosticKind::InvalidType:
            return "invalid-type";

        case DiagnosticKind::UnknownType:
            return "unknown-type";

        case DiagnosticKind::InvalidArrayType:
            return "invalid-array-type";

        case DiagnosticKind::InvalidGenericType:
            return "invalid-generic-type";

        case DiagnosticKind::WrongTypeArgumentCount:
            return "wrong-type-argument-count";

        case DiagnosticKind::GenericTypeMismatch:
            return "generic-type-mismatch";

        case DiagnosticKind::CannotInferType:
            return "cannot-infer-type";

        case DiagnosticKind::WrongArgumentCount:
            return "wrong-argument-count";

        case DiagnosticKind::NoMatchingOverload:
            return "no-matching-overload";

        case DiagnosticKind::AmbiguousOverload:
            return "ambiguous-overload";

        case DiagnosticKind::InvalidFunctionCall:
            return "invalid-function-call";

        case DiagnosticKind::InvalidMethodCall:
            return "invalid-method-call";

        case DiagnosticKind::InvalidFunctionReturn:
            return "invalid-function-return";

        case DiagnosticKind::MissingReturn:
            return "missing-return";

        case DiagnosticKind::InvalidParameter:
            return "invalid-parameter";

        case DiagnosticKind::NoMatchingConstructor:
            return "no-matching-constructor";

        case DiagnosticKind::AmbiguousConstructor:
            return "ambiguous-constructor";

        case DiagnosticKind::InvalidConstructor:
            return "invalid-constructor";

        case DiagnosticKind::InvalidConstructorCall:
            return "invalid-constructor-call";

        case DiagnosticKind::WrongConstructorArgumentCount:
            return "wrong-constructor-argument-count";

        case DiagnosticKind::InvalidClass:
            return "invalid-class";

        case DiagnosticKind::InvalidFieldAccess:
            return "invalid-field-access";

        case DiagnosticKind::InvalidMethodAccess:
            return "invalid-method-access";

        case DiagnosticKind::PrivateField:
            return "private-field";

        case DiagnosticKind::PrivateMethod:
            return "private-method";

        case DiagnosticKind::PrivateConstructor:
            return "private-constructor";

        case DiagnosticKind::FieldNotFound:
            return "field-not-found";

        case DiagnosticKind::MethodNotFound:
            return "method-not-found";

        case DiagnosticKind::ConstructorNotFound:
            return "constructor-not-found";

        case DiagnosticKind::InvalidThis:
            return "invalid-this";

        case DiagnosticKind::GenericParameterConflict:
            return "generic-parameter-conflict";

        case DiagnosticKind::GenericParameterNotFound:
            return "generic-parameter-not-found";

        case DiagnosticKind::WrongGenericArgumentCount:
            return "wrong-generic-argument-count";

        case DiagnosticKind::InvalidGenericArgument:
            return "invalid-generic-argument";

        case DiagnosticKind::GenericInferenceFailed:
            return "generic-inference-failed";

        case DiagnosticKind::GenericReturnTypeError:
            return "generic-return-type-error";

        case DiagnosticKind::InvalidAssignment:
            return "invalid-assignment";

        case DiagnosticKind::ImmutableVariable:
            return "immutable-variable";

        case DiagnosticKind::VariableAlreadyInitialized:
            return "variable-already-initialized";

        case DiagnosticKind::UninitializedVariable:
            return "uninitialized-variable";

        case DiagnosticKind::InvalidDeclaration:
            return "invalid-declaration";

        case DiagnosticKind::InvalidBinaryOperation:
            return "invalid-binary-operation";

        case DiagnosticKind::InvalidUnaryOperation:
            return "invalid-unary-operation";

        case DiagnosticKind::InvalidComparison:
            return "invalid-comparison";

        case DiagnosticKind::InvalidEquality:
            return "invalid-equality";

        case DiagnosticKind::InvalidArithmetic:
            return "invalid-arithmetic";

        case DiagnosticKind::InvalidLogicalOperation:
            return "invalid-logical-operation";

        case DiagnosticKind::InvalidIndexOperation:
            return "invalid-index-operation";

        case DiagnosticKind::NotAnArray:
            return "not-an-array";

        case DiagnosticKind::InvalidArrayIndex:
            return "invalid-array-index";

        case DiagnosticKind::ArrayIndexNotInteger:
            return "array-index-not-integer";

        case DiagnosticKind::InvalidArrayElement:
            return "invalid-array-element";

        case DiagnosticKind::ArrayElementTypeMismatch:
            return "array-element-type-mismatch";

        case DiagnosticKind::InvalidArrayInitializer:
            return "invalid-array-initializer";

        case DiagnosticKind::InvalidCondition:
            return "invalid-condition";

        case DiagnosticKind::InvalidLoopCondition:
            return "invalid-loop-condition";

        case DiagnosticKind::BreakOutsideLoop:
            return "break-outside-loop";

        case DiagnosticKind::ContinueOutsideLoop:
            return "continue-outside-loop";

        case DiagnosticKind::ReturnOutsideFunction:
            return "return-outside-function";

        case DiagnosticKind::ReturnTypeMismatch:
            return "return-type-mismatch";

        case DiagnosticKind::ReturnValueRequired:
            return "return-value-required";

        case DiagnosticKind::ReturnValueNotAllowed:
            return "return-value-not-allowed";

        case DiagnosticKind::ModuleNotFound:
            return "module-not-found";

        case DiagnosticKind::ImportNotFound:
            return "import-not-found";

        case DiagnosticKind::InvalidImport:
            return "invalid-import";

        case DiagnosticKind::DuplicateImport:
            return "duplicate-import";

        case DiagnosticKind::SymbolNotExported:
            return "symbol-not-exported";

        case DiagnosticKind::InvalidModuleName:
            return "invalid-module-name";

        case DiagnosticKind::AccessDenied:
            return "access-denied";

        case DiagnosticKind::PrivateSymbol:
            return "private-symbol";

        case DiagnosticKind::ProtectedSymbol:
            return "protected-symbol";

        case DiagnosticKind::PublicSymbolRequired:
            return "public-symbol-required";

        case DiagnosticKind::EnumNotFound:
            return "enum-not-found";

        case DiagnosticKind::EnumValueNotFound:
            return "enum-value-not-found";

        case DiagnosticKind::DuplicateEnumValue:
            return "duplicate-enum-value";

        case DiagnosticKind::InvalidEnumValue:
            return "invalid-enum-value";

        case DiagnosticKind::InvalidEnumOperation:
            return "invalid-enum-operation";

        case DiagnosticKind::NativeFunctionError:
            return "native-function-error";

        case DiagnosticKind::NativeSymbolNotFound:
            return "native-symbol-not-found";

        case DiagnosticKind::InvalidNativeDeclaration:
            return "invalid-native-declaration";

        case DiagnosticKind::InvalidFfiType:
            return "invalid-ffi-type";

        case DiagnosticKind::UnsupportedFfiType:
            return "unsupported-ffi-type";

        case DiagnosticKind::FfiSignatureMismatch:
            return "ffi-signature-mismatch";

        case DiagnosticKind::CodegenError:
            return "codegen-error";

        case DiagnosticKind::InvalidBytecode:
            return "invalid-bytecode";

        case DiagnosticKind::InvalidRegister:
            return "invalid-register";

        case DiagnosticKind::RegisterOverflow:
            return "register-overflow";

        case DiagnosticKind::InvalidConstant:
            return "invalid-constant";

        case DiagnosticKind::InvalidOpcode:
            return "invalid-opcode";

        case DiagnosticKind::InvalidBytecodeType:
            return "invalid-bytecode-type";

        case DiagnosticKind::BytecodeLimitExceeded:
            return "bytecode-limit-exceeded";

        case DiagnosticKind::InvalidBytecodeState:
            return "invalid-bytecode-state";

        case DiagnosticKind::InvalidBytecodeReference:
            return "invalid-bytecode-reference";

        case DiagnosticKind::UnsupportedBytecodeFeature:
            return "unsupported-bytecode-feature";

        case DiagnosticKind::InvalidBytecodeOperand:
            return "invalid-bytecode-operand";
    }

    return "unknown";
}

static const char* diagnosticNote(
    DiagnosticKind kind
) noexcept {
    switch (kind) {
        case DiagnosticKind::UnexpectedToken:
            return "expected a valid token or declaration";

        case DiagnosticKind::UnexpectedEof:
            return "expected more input";

        case DiagnosticKind::ExpectedToken:
            return "expected a specific token";

        case DiagnosticKind::ExpectedExpression:
            return "expected an expression";

        case DiagnosticKind::ExpectedType:
            return "expected a type";

        case DiagnosticKind::ExpectedIdentifier:
            return "expected an identifier";

        case DiagnosticKind::ExpectedStatement:
            return "expected a statement";

        case DiagnosticKind::InvalidSyntax:
            return "invalid syntax";

        case DiagnosticKind::InvalidLiteral:
            return "invalid literal";

        case DiagnosticKind::InvalidEscape:
            return "invalid escape sequence";

        case DiagnosticKind::InvalidNumber:
            return "invalid number";

        case DiagnosticKind::UndefinedVariable:
            return "the variable was not declared";

        case DiagnosticKind::UndefinedFunction:
            return "the function was not declared";

        case DiagnosticKind::UndefinedClass:
            return "the class was not declared";

        case DiagnosticKind::UndefinedEnum:
            return "the enum was not declared";

        case DiagnosticKind::UndefinedField:
            return "the field was not declared";

        case DiagnosticKind::UndefinedMethod:
            return "the method was not declared";

        case DiagnosticKind::UndefinedConstructor:
            return "the constructor was not declared";

        case DiagnosticKind::DuplicateVariable:
            return "a variable with this name already exists";

        case DiagnosticKind::DuplicateFunction:
            return "a function with this name already exists";

        case DiagnosticKind::DuplicateClass:
            return "a class with this name already exists";

        case DiagnosticKind::DuplicateEnum:
            return "an enum with this name already exists";

        case DiagnosticKind::DuplicateField:
            return "a field with this name already exists";

        case DiagnosticKind::DuplicateMethod:
            return "a method with this name already exists";

        case DiagnosticKind::DuplicateParameter:
            return "a parameter with this name already exists";

        case DiagnosticKind::DuplicateGenericParameter:
            return "a generic parameter with this name already exists";

        case DiagnosticKind::OutOfScope:
            return "the symbol is outside the current scope";

        case DiagnosticKind::TypeMismatch:
            return "the types are incompatible";

        case DiagnosticKind::InvalidType:
            return "the type is not valid here";

        case DiagnosticKind::UnknownType:
            return "the type could not be resolved";

        case DiagnosticKind::InvalidArrayType:
            return "the array type is invalid";

        case DiagnosticKind::InvalidGenericType:
            return "the generic type is invalid";

        case DiagnosticKind::WrongTypeArgumentCount:
            return "the number of type arguments is incorrect";

        case DiagnosticKind::GenericTypeMismatch:
            return "the generic types do not match";

        case DiagnosticKind::CannotInferType:
            return "the required type could not be inferred";

        case DiagnosticKind::WrongArgumentCount:
            return "the number of arguments is incorrect";

        case DiagnosticKind::NoMatchingOverload:
            return "no matching overload was found";

        case DiagnosticKind::AmbiguousOverload:
            return "more than one overload matches";

        case DiagnosticKind::InvalidFunctionCall:
            return "this function cannot be called here";

        case DiagnosticKind::InvalidMethodCall:
            return "this method cannot be called here";

        case DiagnosticKind::InvalidFunctionReturn:
            return "the function return is invalid";

        case DiagnosticKind::MissingReturn:
            return "the function requires a return value";

        case DiagnosticKind::InvalidParameter:
            return "the parameter declaration is invalid";

        case DiagnosticKind::NoMatchingConstructor:
            return "no matching constructor was found";

        case DiagnosticKind::AmbiguousConstructor:
            return "more than one constructor matches";

        case DiagnosticKind::InvalidConstructor:
            return "the constructor declaration is invalid";

        case DiagnosticKind::InvalidConstructorCall:
            return "the constructor cannot be called this way";

        case DiagnosticKind::WrongConstructorArgumentCount:
            return "the number of constructor arguments is incorrect";

        case DiagnosticKind::InvalidClass:
            return "the class declaration is invalid";

        case DiagnosticKind::InvalidFieldAccess:
            return "the field cannot be accessed this way";

        case DiagnosticKind::InvalidMethodAccess:
            return "the method cannot be accessed this way";

        case DiagnosticKind::PrivateField:
            return "the field is private";

        case DiagnosticKind::PrivateMethod:
            return "the method is private";

        case DiagnosticKind::PrivateConstructor:
            return "the constructor is private";

        case DiagnosticKind::FieldNotFound:
            return "the field could not be found";

        case DiagnosticKind::MethodNotFound:
            return "the method could not be found";

        case DiagnosticKind::ConstructorNotFound:
            return "the constructor could not be found";

        case DiagnosticKind::InvalidThis:
            return "this is not valid in the current context";

        case DiagnosticKind::GenericParameterConflict:
            return "the generic parameter conflicts with another declaration";

        case DiagnosticKind::GenericParameterNotFound:
            return "the generic parameter could not be found";

        case DiagnosticKind::WrongGenericArgumentCount:
            return "the number of generic arguments is incorrect";

        case DiagnosticKind::InvalidGenericArgument:
            return "the generic argument is invalid";

        case DiagnosticKind::GenericInferenceFailed:
            return "generic type inference failed";

        case DiagnosticKind::GenericReturnTypeError:
            return "the generic return type is invalid";

        case DiagnosticKind::InvalidAssignment:
            return "the assignment is invalid";

        case DiagnosticKind::ImmutableVariable:
            return "the variable cannot be modified";

        case DiagnosticKind::VariableAlreadyInitialized:
            return "the variable has already been initialized";

        case DiagnosticKind::UninitializedVariable:
            return "the variable has not been initialized";

        case DiagnosticKind::InvalidDeclaration:
            return "the declaration is invalid";

        case DiagnosticKind::InvalidBinaryOperation:
            return "the binary operation is invalid";

        case DiagnosticKind::InvalidUnaryOperation:
            return "the unary operation is invalid";

        case DiagnosticKind::InvalidComparison:
            return "the comparison operator is invalid";

        case DiagnosticKind::InvalidEquality:
            return "the equality operation is invalid";

        case DiagnosticKind::InvalidArithmetic:
            return "the arithmetic operation is invalid";

        case DiagnosticKind::InvalidLogicalOperation:
            return "the logical operation is invalid";

        case DiagnosticKind::InvalidIndexOperation:
            return "the index operation is invalid";

        case DiagnosticKind::NotAnArray:
            return "the value is not an array";

        case DiagnosticKind::InvalidArrayIndex:
            return "the array index is invalid";

        case DiagnosticKind::ArrayIndexNotInteger:
            return "the array index must be an integer";

        case DiagnosticKind::InvalidArrayElement:
            return "the array element is invalid";

        case DiagnosticKind::ArrayElementTypeMismatch:
            return "the array element type does not match";

        case DiagnosticKind::InvalidArrayInitializer:
            return "the array initializer is invalid";

        case DiagnosticKind::InvalidCondition:
            return "the condition is invalid";

        case DiagnosticKind::InvalidLoopCondition:
            return "the loop condition is invalid";

        case DiagnosticKind::BreakOutsideLoop:
            return "break must be inside a loop";

        case DiagnosticKind::ContinueOutsideLoop:
            return "continue must be inside a loop";

        case DiagnosticKind::ReturnOutsideFunction:
            return "return must be inside a function";

        case DiagnosticKind::ReturnTypeMismatch:
            return "the return type does not match";

        case DiagnosticKind::ReturnValueRequired:
            return "a return value is required";

        case DiagnosticKind::ReturnValueNotAllowed:
            return "a return value is not allowed here";

        case DiagnosticKind::ModuleNotFound:
            return "the module could not be found";

        case DiagnosticKind::ImportNotFound:
            return "the import could not be found";

        case DiagnosticKind::InvalidImport:
            return "the import is invalid";

        case DiagnosticKind::DuplicateImport:
            return "the import was already declared";

        case DiagnosticKind::SymbolNotExported:
            return "the symbol is not exported";

        case DiagnosticKind::InvalidModuleName:
            return "the module name is invalid";

        case DiagnosticKind::AccessDenied:
            return "access to the symbol was denied";

        case DiagnosticKind::PrivateSymbol:
            return "the symbol is private";

        case DiagnosticKind::ProtectedSymbol:
            return "the symbol is protected";

        case DiagnosticKind::PublicSymbolRequired:
            return "a public symbol is required";

        case DiagnosticKind::EnumNotFound:
            return "the enum could not be found";

        case DiagnosticKind::EnumValueNotFound:
            return "the enum value could not be found";

        case DiagnosticKind::DuplicateEnumValue:
            return "the enum value was already declared";

        case DiagnosticKind::InvalidEnumValue:
            return "the enum value is invalid";

        case DiagnosticKind::InvalidEnumOperation:
            return "the enum operation is invalid";

        case DiagnosticKind::NativeFunctionError:
            return "the native function declaration is invalid";

        case DiagnosticKind::NativeSymbolNotFound:
            return "the native symbol could not be found";

        case DiagnosticKind::InvalidNativeDeclaration:
            return "the native declaration is invalid";

        case DiagnosticKind::InvalidFfiType:
            return "the FFI type is invalid";

        case DiagnosticKind::UnsupportedFfiType:
            return "the FFI type is not supported";

        case DiagnosticKind::FfiSignatureMismatch:
            return "the FFI signature does not match";

        case DiagnosticKind::CodegenError:
            return "code generation failed";

        case DiagnosticKind::InvalidBytecode:
            return "the bytecode is invalid";

        case DiagnosticKind::InvalidRegister:
            return "the register is invalid";

        case DiagnosticKind::RegisterOverflow:
            return "the register limit was exceeded";

        case DiagnosticKind::InvalidConstant:
            return "the constant is invalid";

        case DiagnosticKind::InvalidOpcode:
            return "the opcode is invalid";

        case DiagnosticKind::InvalidBytecodeType:
            return "the bytecode type is invalid";

        case DiagnosticKind::BytecodeLimitExceeded:
            return "the bytecode generator exceeded a supported limit";

        case DiagnosticKind::InvalidBytecodeState:
            return "the bytecode generator encountered an invalid internal state";

        case DiagnosticKind::InvalidBytecodeReference:
            return "the referenced bytecode entity could not be resolved";

        case DiagnosticKind::UnsupportedBytecodeFeature:
            return "this language feature is not supported by the bytecode generator";

        case DiagnosticKind::InvalidBytecodeOperand:
            return "the operand is not valid for this bytecode instruction";
    }

    return "see the diagnostic message";
}

std::string formatDiagnostic(
    const Diagnostic& diagnostic
) {
    return formatDiagnostic(
        diagnostic.severity,
        diagnostic.kind,
        diagnostic.message,
        diagnostic.file,
        diagnostic.sourceLine,
        diagnostic.line,
        diagnostic.column,
        diagnostic.length
    );
}

std::string formatDiagnostic(
    DiagnosticSeverity severity,
    DiagnosticKind kind,
    const std::string& message,
    const std::string& file,
    const std::string& sourceLine,
    int line,
    int column,
    int length
) {
    std::ostringstream output;

    output
        << diagnosticSeverityName(severity)
        << ": "
        << message
        << '\n';

    if (!file.empty() && line > 0 && column > 0) {
        output
            << " --> "
            << file
            << ':'
            << line
            << ':'
            << column
            << '\n';

        if (!sourceLine.empty()) {
            output << "  |\n";

            output
                << line
                << " | "
                << sourceLine
                << '\n';

            const int safeColumn =
                std::max(1, column);

            const int safeLength =
                std::max(1, length);

            output
                << "  | "
                << std::string(
                    static_cast<std::size_t>(
                        safeColumn - 1
                    ),
                    ' '
                )
                << '^'
                << std::string(
                    static_cast<std::size_t>(
                        safeLength - 1
                    ),
                    '^'
                )
                << '\n';

            output << "  |";
        }
    }

    if (kind != DiagnosticKind::InvalidSyntax) {
        output
            << "\n  = "
            << diagnosticSeverityName(
                DiagnosticSeverity::Note
            )
            << ": "
            << diagnosticNote(kind);
    }

    return output.str();
}