#include "bytecode.hpp"

#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

std::uint16_t instructionAddress(
    std::size_t value
) {
    if (
        value >
        std::numeric_limits<std::uint16_t>::max()
    ) {
        throw std::runtime_error(
            "Instruction address limit exceeded"
        );
    }

    return static_cast<std::uint16_t>(
        value
    );
}

OpCode compoundOpcode(
    BinaryOperator operatorType
) {
    switch (operatorType) {
        case BinaryOperator::Add:
            return OpCode::ADD;

        case BinaryOperator::Subtract:
            return OpCode::SUB;

        case BinaryOperator::Multiply:
            return OpCode::MUL;

        case BinaryOperator::Divide:
            return OpCode::DIV;

        case BinaryOperator::Modulo:
            return OpCode::MOD;

        case BinaryOperator::BitAnd:
        case BinaryOperator::BitOr:
        case BinaryOperator::BitXor:
        case BinaryOperator::ShiftLeft:
        case BinaryOperator::ShiftRight:
            break;
    }

    throw std::runtime_error(
        "Unsupported compound assignment operator"
    );
}

}

Bytecode BytecodeGenerator::generate(
    const Program& program
) {
    static const std::unordered_map<
        std::string,
        std::unique_ptr<Program>
    > emptyModules;

    return generate(
        program,
        emptyModules
    );
}

Bytecode BytecodeGenerator::generate(
    const Program& program,
    const std::unordered_map<
        std::string,
        std::unique_ptr<Program>
    >& modules
) {
    bytecode = {};

    nextRegister = 0;

    variables.clear();

    functions.clear();
    functionDeclarations.clear();
    functionLocations.clear();
    functionIndices.clear();

    methods.clear();
    methodDeclarations.clear();
    methodIndices.clear();

    classes.clear();
    classDeclarations.clear();
    classLocations.clear();
    classIndices.clear();

    loopStack.clear();

    insideFunction = false;
    currentFunctionIndex = 0;

    currentFunction = nullptr;
    currentClass = nullptr;

    thisRegister = 0;

    auto registerClassesFromProgram =
        [this](const Program& module) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* classDeclaration =
                    dynamic_cast<
                        const ClassDeclaration*
                    >(statement.get());

                if (classDeclaration == nullptr) {
                    continue;
                }

                if (
                    classIndices.contains(
                        classDeclaration
                    )
                ) {
                    continue;
                }

                registerClass(
                    *classDeclaration
                );

                classIndices.emplace(
                    classDeclaration,
                    classes.at(
                        classDeclaration->name
                    )
                );
            }
        };

    for (
        const auto& [moduleName, module] :
        modules
    ) {
        if (module == nullptr) {
            continue;
        }

        if (module.get() == &program) {
            continue;
        }

        registerClassesFromProgram(
            *module
        );
    }

    registerClassesFromProgram(
        program
    );

    auto registerFunctionsFromProgram =
        [this](const Program& module) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* function =
                    dynamic_cast<
                        const FunctionDeclaration*
                    >(statement.get());

                if (function == nullptr) {
                    continue;
                }

                if (
                    functionIndices.contains(
                        function
                    )
                ) {
                    continue;
                }

                if (
                    bytecode.functions.size() >=
                    std::numeric_limits<std::uint16_t>::max()
                ) {
                    throw std::runtime_error(
                        "Function count limit exceeded"
                    );
                }

                const std::uint16_t index =
                    static_cast<std::uint16_t>(
                        bytecode.functions.size()
                    );

                registerFunction(
                    *function,
                    index
                );

                FunctionInfo info;

                info.name =
                    function->name;

                info.address = 0;

                if (
                    function->parameters.size() >
                    std::numeric_limits<std::uint8_t>::max()
                ) {
                    throw std::runtime_error(
                        "Too many function parameters"
                    );
                }

                info.parameterCount =
                    static_cast<std::uint8_t>(
                        function->parameters.size()
                    );

                info.registerCount = 0;

                bytecode.functions.push_back(
                    std::move(info)
                );

                functionIndices.emplace(
                    function,
                    index
                );
            }
        };

    for (
        const auto& [moduleName, module] :
        modules
    ) {
        if (module == nullptr) {
            continue;
        }

        if (module.get() == &program) {
            continue;
        }

        registerFunctionsFromProgram(
            *module
        );
    }

    registerFunctionsFromProgram(
        program
    );

    auto registerMethodsFromProgram =
        [this](const Program& module) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* classDeclaration =
                    dynamic_cast<
                        const ClassDeclaration*
                    >(statement.get());

                if (classDeclaration == nullptr) {
                    continue;
                }

                for (
                    const auto& method :
                    classDeclaration->methods
                ) {
                    if (
                        methodIndices.contains(
                            method.get()
                        )
                    ) {
                        continue;
                    }

                    if (
                        bytecode.functions.size() >=
                        std::numeric_limits<std::uint16_t>::max()
                    ) {
                        throw std::runtime_error(
                            "Function count limit exceeded"
                        );
                    }

                    if (
                        method->parameters.size() >=
                        std::numeric_limits<std::uint8_t>::max()
                    ) {
                        throw std::runtime_error(
                            "Too many method parameters"
                        );
                    }

                    const std::uint16_t index =
                        static_cast<std::uint16_t>(
                            bytecode.functions.size()
                        );

                    registerMethod(
                        *classDeclaration,
                        *method,
                        index
                    );

                    FunctionInfo info;

                    info.name =
                        method->name;

                    info.address = 0;

                    info.parameterCount =
                        static_cast<std::uint8_t>(
                            method->parameters.size() + 1
                        );

                    info.registerCount = 0;

                    bytecode.functions.push_back(
                        std::move(info)
                    );

                    methodIndices.emplace(
                        method.get(),
                        index
                    );
                }
            }
        };

    for (
        const auto& [moduleName, module] :
        modules
    ) {
        if (module == nullptr) {
            continue;
        }

        if (module.get() == &program) {
            continue;
        }

        registerMethodsFromProgram(
            *module
        );
    }

    registerMethodsFromProgram(
        program
    );

    const std::size_t jumpToMain =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    auto generateFunctionsFromProgram =
        [this](const Program& module) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* function =
                    dynamic_cast<
                        const FunctionDeclaration*
                    >(statement.get());

                if (function == nullptr) {
                    continue;
                }

                const auto functionIt =
                    functionIndices.find(
                        function
                    );

                if (
                    functionIt ==
                    functionIndices.end()
                ) {
                    throw std::runtime_error(
                        "Internal error: function not registered"
                    );
                }

                generateFunction(
                    *function,
                    functionIt->second,
                    nullptr
                );
            }
        };

    for (
        const auto& [moduleName, module] :
        modules
    ) {
        if (module == nullptr) {
            continue;
        }

        if (module.get() == &program) {
            continue;
        }

        generateFunctionsFromProgram(
            *module
        );
    }

    generateFunctionsFromProgram(
        program
    );

    auto generateMethodsFromProgram =
        [this](const Program& module) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* classDeclaration =
                    dynamic_cast<
                        const ClassDeclaration*
                    >(statement.get());

                if (classDeclaration == nullptr) {
                    continue;
                }

                for (
                    const auto& method :
                    classDeclaration->methods
                ) {
                    const auto methodIt =
                        methodIndices.find(
                            method.get()
                        );

                    if (
                        methodIt ==
                        methodIndices.end()
                    ) {
                        throw std::runtime_error(
                            "Internal error: method not registered"
                        );
                    }

                    generateFunction(
                        *method,
                        methodIt->second,
                        classDeclaration
                    );
                }
            }
        };

    for (
        const auto& [moduleName, module] :
        modules
    ) {
        if (module == nullptr) {
            continue;
        }

        if (module.get() == &program) {
            continue;
        }

        generateMethodsFromProgram(
            *module
        );
    }

    generateMethodsFromProgram(
        program
    );

    const std::size_t mainAddress =
        bytecode.instructions.size();

    bytecode.instructions[jumpToMain].operand =
        instructionAddress(
            mainAddress
        );

    for (
        const auto& statement :
        program.statements
    ) {
        if (
            dynamic_cast<
                const FunctionDeclaration*
            >(statement.get()) != nullptr
        ) {
            continue;
        }

        if (
            dynamic_cast<
                const ClassDeclaration*
            >(statement.get()) != nullptr
        ) {
            continue;
        }

        generateStatement(
            *statement
        );
    }

    bytecode.instructions.push_back({
        OpCode::RETURN
    });

    return std::move(bytecode);
}

std::uint16_t BytecodeGenerator::registerClass(
    const ClassDeclaration& classDeclaration
) {
    if (classes.contains(classDeclaration.name)) {
        throw std::runtime_error(
            "Class '" +
            classDeclaration.name +
            "' already declared"
        );
    }

    if (
        bytecode.classes.size() >=
        std::numeric_limits<std::uint16_t>::max()
    ) {
        throw std::runtime_error(
            "Class count limit exceeded"
        );
    }

    const std::uint16_t classId =
        static_cast<std::uint16_t>(
            bytecode.classes.size()
        );

    ClassInfo info;

    info.name =
        classDeclaration.name;

    info.id =
        classId;

    if (
        classDeclaration.fields.size() >
        std::numeric_limits<std::uint16_t>::max()
    ) {
        throw std::runtime_error(
            "Too many fields in class '" +
            classDeclaration.name +
            "'"
        );
    }

    for (
        std::size_t i = 0;
        i < classDeclaration.fields.size();
        ++i
    ) {
        const VariableDeclaration& field =
            *classDeclaration.fields[i];

        const std::uint16_t fieldIndex =
            static_cast<std::uint16_t>(i);

        if (
            info.fieldIndices.contains(
                field.name
            )
        ) {
            throw std::runtime_error(
                "Field '" +
                classDeclaration.name +
                "." +
                field.name +
                "' already declared"
            );
        }

        info.fields.push_back({
            field.name,
            fieldIndex,
            field.type
        });

        info.fieldIndices.emplace(
            field.name,
            fieldIndex
        );
    }

    classes.emplace(
        classDeclaration.name,
        classId
    );

    classDeclarations.emplace(
        classDeclaration.name,
        &classDeclaration
    );

    bytecode.classes.push_back(
        std::move(info)
    );

    return classId;
}

void BytecodeGenerator::registerFunction(
    const FunctionDeclaration& function,
    std::uint16_t index
) {
    std::vector<Type> parameterTypes;

    parameterTypes.reserve(
        function.parameters.size()
    );

    for (
        const auto& parameter :
        function.parameters
    ) {
        parameterTypes.push_back(
            parameter.type
        );
    }

    const std::string key =
        functionKey(
            function.name,
            parameterTypes
        );

    if (functions.contains(key)) {
        throw std::runtime_error(
            "Function '" +
            signatureName(
                function.name,
                parameterTypes
            ) +
            "' already declared"
        );
    }

    functions.emplace(
        key,
        index
    );

    functionDeclarations.emplace(
        key,
        &function
    );
}

void BytecodeGenerator::registerMethod(
    const ClassDeclaration& classDeclaration,
    const FunctionDeclaration& function,
    std::uint16_t index
) {
    std::vector<Type> parameterTypes;

    parameterTypes.reserve(
        function.parameters.size()
    );

    for (
        const auto& parameter :
        function.parameters
    ) {
        parameterTypes.push_back(
            parameter.type
        );
    }

    const std::string key =
        methodKey(
            classDeclaration.name,
            function.name,
            parameterTypes
        );

    if (methods.contains(key)) {
        throw std::runtime_error(
            "Method '" +
            classDeclaration.name +
            "." +
            signatureName(
                function.name,
                parameterTypes
            ) +
            "' already declared"
        );
    }

    methods.emplace(
        key,
        index
    );

    methodDeclarations.emplace(
        key,
        &function
    );
}

std::string BytecodeGenerator::functionKey(
    const std::string& name,
    const std::vector<Type>& parameters
) {
    return signatureName(
        name,
        parameters
    );
}

std::string BytecodeGenerator::methodKey(
    const std::string& className,
    const std::string& name,
    const std::vector<Type>& parameters
) {
    return (
        className +
        "::" +
        signatureName(
            name,
            parameters
        )
    );
}

std::uint8_t BytecodeGenerator::allocateRegister() {
    if (
        nextRegister >=
        std::numeric_limits<std::uint8_t>::max()
    ) {
        throw std::runtime_error(
            "Register limit exceeded"
        );
    }

    return nextRegister++;
}

void BytecodeGenerator::generateExpressionStatement(
    const ExpressionStatement& statement
) {
    if (statement.expression == nullptr) {
        throw std::runtime_error(
            "Expression statement requires an expression"
        );
    }

    if (
        const auto* call =
            dynamic_cast<const CallExpression*>(
                statement.expression.get()
            )
    ) {
        generateCallExpression(
            *call,
            true
        );

        return;
    }

    generateExpression(
        *statement.expression
    );
}

void BytecodeGenerator::generateStatement(
    const Statement& statement
) {
    if (
        const auto* variable =
            dynamic_cast<const VariableDeclaration*>(
                &statement
            )
    ) {
        generateVariableDeclaration(
            *variable
        );

        return;
    }

    if (
        const auto* assignment =
            dynamic_cast<const Assignment*>(
                &statement
            )
    ) {
        generateAssignment(
            *assignment
        );

        return;
    }

    if (
        const auto* println =
            dynamic_cast<const Println*>(
                &statement
            )
    ) {
        for (
            const auto& argument :
            println->arguments
        ) {
            const std::uint8_t registerValue =
                generateExpression(
                    *argument
                );

            bytecode.instructions.push_back({
                OpCode::PRINTLN,
                registerValue
            });
        }

        return;
    }

    if (
        const auto* expression =
            dynamic_cast<const ExpressionStatement*>(
                &statement
            )
    ) {
        generateExpressionStatement(
            *expression
        );

        return;
    }

    if (
        const auto* ifStatement =
            dynamic_cast<const IfStatement*>(
                &statement
            )
    ) {
        generateIf(*ifStatement);
        return;
    }

    if (
        const auto* whileStatement =
            dynamic_cast<const WhileStatement*>(
                &statement
            )
    ) {
        generateWhile(*whileStatement);
        return;
    }

    if (
        const auto* forStatement =
            dynamic_cast<const ForStatement*>(
                &statement
            )
    ) {
        generateFor(*forStatement);
        return;
    }

    if (
        const auto* returnStatement =
            dynamic_cast<const ReturnStatement*>(
                &statement
            )
    ) {
        generateReturn(*returnStatement);
        return;
    }

    if (
        dynamic_cast<const BreakStatement*>(
            &statement
        ) != nullptr
    ) {
        generateBreak();
        return;
    }

    if (
        dynamic_cast<const ContinueStatement*>(
            &statement
        ) != nullptr
    ) {
        generateContinue();
        return;
    }

    if (
        dynamic_cast<const FunctionDeclaration*>(
            &statement
        ) != nullptr
    ) {
        throw std::runtime_error(
            "Nested functions are not supported"
        );
    }

    if (
        dynamic_cast<const ClassDeclaration*>(
            &statement
        ) != nullptr
    ) {
        return;
    }

    throw std::runtime_error(
        "Unsupported statement in bytecode generator"
    );
}

std::uint8_t BytecodeGenerator::generateExpression(
    const Expression& expression,
    const Type* expectedType
) {
    if (
        const auto* value =
            dynamic_cast<const IntegerLiteral*>(
                &expression
            )
    ) {
        return generateIntegerLiteral(
            *value,
            expectedType
        );
    }

    if (
        const auto* value =
            dynamic_cast<const FloatLiteral*>(
                &expression
            )
    ) {
        return generateFloatLiteral(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const StringLiteral*>(
                &expression
            )
    ) {
        return generateStringLiteral(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const CharLiteral*>(
                &expression
            )
    ) {
        return generateCharLiteral(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const BoolLiteral*>(
                &expression
            )
    ) {
        return generateBoolLiteral(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const NullLiteral*>(
                &expression
            )
    ) {
        return generateNullLiteral(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const Identifier*>(
                &expression
            )
    ) {
        return generateIdentifier(*value);
    }

    if (
        const auto* value =
            dynamic_cast<
                const MemberAccessExpression*
            >(&expression)
    ) {
        return generateMemberAccessExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<const IndexExpression*>(
                &expression
            )
    ) {
        return generateIndexExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<const ThisExpression*>(
                &expression
            )
    ) {
        return generateThisExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const NewExpression*>(
                &expression
            )
    ) {
        return generateNewExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const NewArrayExpression*>(
                &expression
            )
    ) {
        return generateNewArrayExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const ArrayLiteralExpression*>(
                &expression
            )
    ) {
        return generateArrayLiteralExpression(
            *value,
            expectedType
        );
    }

    if (
        const auto* value =
            dynamic_cast<const BinaryExpression*>(
                &expression
            )
    ) {
        return generateBinaryExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const ComparisonExpression*>(
                &expression
            )
    ) {
        return generateComparisonExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const LogicalExpression*>(
                &expression
            )
    ) {
        return generateLogicalExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const UnaryExpression*>(
                &expression
            )
    ) {
        return generateUnaryExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const IsExpression*>(
                &expression
            )
    ) {
        return generateIsExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const RangeExpression*>(
                &expression
            )
    ) {
        return generateRangeExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const CallExpression*>(
                &expression
            )
    ) {
        return generateCallExpression(*value);
    }

    throw std::runtime_error(
        "Unsupported expression in bytecode generator"
    );
}

std::uint8_t BytecodeGenerator::generateIntegerLiteral(
    const IntegerLiteral& expression,
    const Type* expectedType
) {
    const std::uint8_t destination =
        allocateRegister();

    if (
        expectedType != nullptr &&
        expectedType->valueType ==
            ValueType::Byte &&
        !expectedType->nullable &&
        !expectedType->isArray
    ) {
        if (
            expression.value < 0 ||
            expression.value > 255
        ) {
            throw std::runtime_error(
                "Integer literal is out of byte range"
            );
        }

        const std::uint16_t constantIndex =
            bytecode.constantPool.add(
                static_cast<std::uint8_t>(
                    expression.value
                )
            );

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            destination,
            0,
            0,
            constantIndex
        });

        return destination;
    }

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(
            static_cast<std::int64_t>(
                expression.value
            )
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        constantIndex
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateFloatLiteral(
    const FloatLiteral& expression
) {
    const std::uint8_t destination =
        allocateRegister();

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(
            expression.value
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        constantIndex
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateStringLiteral(
    const StringLiteral& expression
) {
    const std::uint8_t destination =
        allocateRegister();

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(
            expression.value
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        constantIndex
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateCharLiteral(
    const CharLiteral& expression
) {
    const std::uint8_t destination =
        allocateRegister();

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(
            expression.value
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        constantIndex
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateBoolLiteral(
    const BoolLiteral& expression
) {
    const std::uint8_t destination =
        allocateRegister();

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(
            expression.value
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        constantIndex
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateNullLiteral(
    const NullLiteral&
) {
    const std::uint8_t destination =
        allocateRegister();

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(
            NullValue{}
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        constantIndex
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateIdentifier(
    const Identifier& expression
) {
    const auto it =
        variables.find(
            expression.name
        );

    if (it == variables.end()) {
        throw std::runtime_error(
            "Undefined variable '" +
            expression.name +
            "'"
        );
    }

    return it->second.reg;
}

std::uint8_t BytecodeGenerator::generateMemberAccessExpression(
    const MemberAccessExpression& expression
) {
    if (expression.object == nullptr) {
        throw std::runtime_error(
            "Member access requires an object"
        );
    }

    const ExpressionInfo objectInfo =
        expressionInfo(
            *expression.object
        );

    if (expression.member == "length") {
        if (!objectInfo.type.isArray) {
            throw std::runtime_error(
                "Property 'length' requires an array"
            );
        }

        const std::uint8_t objectRegister =
            generateExpression(
                *expression.object
            );

        const std::uint8_t destination =
            allocateRegister();

        bytecode.instructions.push_back({
            OpCode::ARRAY_LENGTH,
            destination,
            objectRegister
        });

        return destination;
    }

    if (
        objectInfo.type.valueType !=
        ValueType::Object ||
        objectInfo.type.isArray
    ) {
        throw std::runtime_error(
            "Member access requires an object"
        );
    }

    if (objectInfo.type.nullable) {
        throw std::runtime_error(
            "Cannot access member on nullable object"
        );
    }

    const ClassInfo& classInfo =
        getClassInfo(
            objectInfo.type.className
        );

    const FieldInfo& field =
        getFieldInfo(
            classInfo,
            expression.member
        );

    const std::uint8_t objectRegister =
        generateExpression(
            *expression.object
        );

    const std::uint8_t destination =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::GET_FIELD,
        destination,
        objectRegister,
        0,
        field.index
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateIndexExpression(
    const IndexExpression& expression
) {
    if (
        expression.object == nullptr ||
        expression.index == nullptr
    ) {
        throw std::runtime_error(
            "Invalid index expression"
        );
    }

    const ExpressionInfo objectInfo =
        expressionInfo(
            *expression.object
        );

    if (!objectInfo.type.isArray) {
        throw std::runtime_error(
            "Indexing requires an array"
        );
    }

    const ExpressionInfo indexInfo =
        expressionInfo(
            *expression.index
        );

    if (
        indexInfo.type.valueType !=
            ValueType::Int ||
        indexInfo.type.nullable ||
        indexInfo.type.isArray
    ) {
        throw std::runtime_error(
            "Array index must be a non-nullable int"
        );
    }

    const std::uint8_t objectRegister =
        generateExpression(
            *expression.object
        );

    const std::uint8_t indexRegister =
        generateExpression(
            *expression.index
        );

    const std::uint8_t destination =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::GET_INDEX,
        destination,
        objectRegister,
        indexRegister
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateThisExpression(
    const ThisExpression&
) {
    if (
        !insideFunction ||
        currentClass == nullptr
    ) {
        throw std::runtime_error(
            "'this' is only available inside a method"
        );
    }

    return thisRegister;
}

std::uint8_t BytecodeGenerator::generateNewExpression(
    const NewExpression& expression
) {
    if (!expression.arguments.empty()) {
        throw std::runtime_error(
            "Constructors are not implemented"
        );
    }

    const ClassInfo& classInfo =
        getClassInfo(
            expression.className
        );

    const std::uint8_t objectRegister =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::NEW_OBJECT,
        objectRegister,
        0,
        0,
        classInfo.id
    });

    const ClassDeclaration& classDeclaration =
        lookupClass(
            classInfo.name
        );

    for (
        const FieldInfo& field :
        classInfo.fields
    ) {
        const VariableDeclaration& declaration =
            *classDeclaration.fields[field.index];

        if (declaration.initializer == nullptr) {
            continue;
        }

        const std::uint8_t valueRegister =
            generateExpression(
                *declaration.initializer,
                &field.type
            );

        bytecode.instructions.push_back({
            OpCode::SET_FIELD,
            0,
            objectRegister,
            valueRegister,
            field.index
        });
    }

    return objectRegister;
}

std::uint8_t BytecodeGenerator::generateNewArrayExpression(
    const NewArrayExpression& expression
) {
    if (expression.dimensions.empty()) {
        throw std::runtime_error(
            "Array creation requires at least one dimension"
        );
    }

    for (const auto& dimension : expression.dimensions) {
        if (dimension == nullptr) {
            throw std::runtime_error(
                "Invalid array dimension"
            );
        }

        const ExpressionInfo dimensionInfo =
            expressionInfo(*dimension);

        if (
            dimensionInfo.type.valueType != ValueType::Int ||
            dimensionInfo.type.nullable ||
            dimensionInfo.type.isArray
        ) {
            throw std::runtime_error(
                "Array dimension must be a non-nullable int"
            );
        }
    }

    Type arrayElementType =
        expression.elementType;

    for (
        std::size_t i = 1;
        i < expression.dimensions.size();
        ++i
    ) {
        Type nestedArrayType;

        nestedArrayType.valueType =
            arrayElementType.valueType;

        nestedArrayType.nullable = false;

        nestedArrayType.isArray = true;

        nestedArrayType.className =
            arrayElementType.className;

        nestedArrayType.elementType =
            std::make_shared<Type>(
                arrayElementType
            );

        arrayElementType =
            std::move(nestedArrayType);
    }

    if (
        bytecode.arrayTypes.size() >=
        std::numeric_limits<std::uint16_t>::max()
    ) {
        throw std::runtime_error(
            "Array type count limit exceeded"
        );
    }

    const std::uint16_t arrayTypeIndex =
        static_cast<std::uint16_t>(
            bytecode.arrayTypes.size()
        );

    bytecode.arrayTypes.push_back({
        arrayElementType
    });

    if (expression.dimensions.size() == 1) {
        const Type* sizeExpectedType = nullptr;

        const std::uint8_t sizeRegister =
            generateExpression(
                *expression.dimensions[0],
                sizeExpectedType
            );

        const std::uint8_t destination =
            allocateRegister();

        bytecode.instructions.push_back({
            OpCode::NEW_ARRAY,
            destination,
            sizeRegister,
            0,
            arrayTypeIndex
        });

        return destination;
    }

    const auto* outerSizeLiteral =
        dynamic_cast<const IntegerLiteral*>(
            expression.dimensions[0].get()
        );

    if (outerSizeLiteral == nullptr) {
        throw std::runtime_error(
            "Multidimensional array outer dimension must currently be an integer literal"
        );
    }

    if (outerSizeLiteral->value < 0) {
        throw std::runtime_error(
            "Array dimension cannot be negative"
        );
    }

    const Type* outerSizeExpectedType = nullptr;

    const std::uint8_t outerSizeRegister =
        generateExpression(
            *expression.dimensions[0],
            outerSizeExpectedType
        );

    const std::uint8_t outerRegister =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::NEW_ARRAY,
        outerRegister,
        outerSizeRegister,
        0,
        arrayTypeIndex
    });

    const std::size_t outerSize =
        static_cast<std::size_t>(
            outerSizeLiteral->value
        );

    for (std::size_t index = 0; index < outerSize; ++index) {
        NewArrayExpression innerExpression;

        innerExpression.elementType =
            expression.elementType;

        for (
            std::size_t dimensionIndex = 1;
            dimensionIndex < expression.dimensions.size();
            ++dimensionIndex
        ) {
            const auto* literal =
                dynamic_cast<const IntegerLiteral*>(
                    expression.dimensions[dimensionIndex].get()
                );

            if (literal == nullptr) {
                throw std::runtime_error(
                    "Multidimensional array dimensions must currently be integer literals"
                );
            }

            auto copiedLiteral =
                std::make_unique<IntegerLiteral>();

            copiedLiteral->value =
                literal->value;

            innerExpression.dimensions.push_back(
                std::move(copiedLiteral)
            );
        }

        const std::uint8_t innerRegister =
            generateNewArrayExpression(
                innerExpression
            );

        const auto indexConstant =
            bytecode.constantPool.add(
                static_cast<std::int64_t>(index)
            );

        const std::uint8_t indexRegister =
            allocateRegister();

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            indexRegister,
            0,
            0,
            indexConstant
        });

        bytecode.instructions.push_back({
            OpCode::SET_INDEX,
            innerRegister,
            outerRegister,
            indexRegister,
            0
        });
    }

    return outerRegister;
}

std::uint8_t BytecodeGenerator::generateArrayLiteralExpression(
    const ArrayLiteralExpression& expression,
    const Type* expectedType
) {
    if (
        expectedType != nullptr &&
        !expectedType->isArray
    ) {
        throw std::runtime_error(
            "Array literal requires an array type"
        );
    }

    if (
        expression.elements.size() >
        std::numeric_limits<std::uint16_t>::max()
    ) {
        throw std::runtime_error(
            "Array literal is too large"
        );
    }

    if (
        expectedType != nullptr &&
        expectedType->elementType == nullptr
    ) {
        throw std::runtime_error(
            "Invalid expected array type"
        );
    }

    Type elementType;

    if (expectedType != nullptr) {
        elementType =
            *expectedType->elementType;
    }
    else if (!expression.elements.empty()) {
        elementType =
            expressionInfo(
                *expression.elements.front()
            ).type;
    }
    else {
        throw std::runtime_error(
            "Cannot infer type of empty array literal"
        );
    }

    if (
        bytecode.arrayTypes.size() >=
        std::numeric_limits<std::uint16_t>::max()
    ) {
        throw std::runtime_error(
            "Array type count limit exceeded"
        );
    }

    const std::uint16_t arrayTypeIndex =
        static_cast<std::uint16_t>(
            bytecode.arrayTypes.size()
        );

    bytecode.arrayTypes.push_back({
        elementType
    });

    const std::uint16_t sizeConstant =
        bytecode.constantPool.add(
            static_cast<std::int64_t>(
                expression.elements.size()
            )
        );

    const std::uint8_t sizeRegister =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        sizeRegister,
        0,
        0,
        sizeConstant
    });

    const std::uint8_t arrayRegister =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::NEW_ARRAY,
        arrayRegister,
        sizeRegister,
        0,
        arrayTypeIndex
    });

    for (
        std::size_t i = 0;
        i < expression.elements.size();
        ++i
    ) {
        const auto& element =
            expression.elements[i];

        if (element == nullptr) {
            throw std::runtime_error(
                "Invalid array literal element"
            );
        }

        const std::int64_t indexValue =
            static_cast<std::int64_t>(i);

        const std::uint16_t indexConstant =
            bytecode.constantPool.add(
                indexValue
            );

        const std::uint8_t indexRegister =
            allocateRegister();

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            indexRegister,
            0,
            0,
            indexConstant
        });

        const std::uint8_t valueRegister =
            generateExpression(
                *element,
                &elementType
            );

        bytecode.instructions.push_back({
            OpCode::SET_INDEX,
            valueRegister,
            arrayRegister,
            indexRegister,
            0
        });
    }

    return arrayRegister;
}

std::uint8_t BytecodeGenerator::generateBinaryExpression(
    const BinaryExpression& expression
) {
    const std::uint8_t leftRegister =
        generateExpression(
            *expression.left
        );

    const std::uint8_t rightRegister =
        generateExpression(
            *expression.right
        );

    const std::uint8_t destination =
        allocateRegister();

    OpCode opcode;

    switch (expression.operatorType) {
        case BinaryOperator::Add:
            opcode = OpCode::ADD;
            break;

        case BinaryOperator::Subtract:
            opcode = OpCode::SUB;
            break;

        case BinaryOperator::Multiply:
            opcode = OpCode::MUL;
            break;

        case BinaryOperator::Divide:
            opcode = OpCode::DIV;
            break;

        case BinaryOperator::Modulo:
            opcode = OpCode::MOD;
            break;

        case BinaryOperator::BitAnd:
            opcode = OpCode::BIT_AND;
            break;

        case BinaryOperator::BitOr:
            opcode = OpCode::BIT_OR;
            break;

        case BinaryOperator::BitXor:
            opcode = OpCode::BIT_XOR;
            break;

        case BinaryOperator::ShiftLeft:
            opcode = OpCode::SHIFT_LEFT;
            break;

        case BinaryOperator::ShiftRight:
            opcode = OpCode::SHIFT_RIGHT;
            break;
    }

    bytecode.instructions.push_back({
        opcode,
        destination,
        leftRegister,
        rightRegister
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateComparisonExpression(
    const ComparisonExpression& expression
) {
    const std::uint8_t leftRegister =
        generateExpression(
            *expression.left
        );

    const std::uint8_t rightRegister =
        generateExpression(
            *expression.right
        );

    const std::uint8_t destination =
        allocateRegister();

    OpCode opcode;

    switch (expression.operatorType) {
        case ComparisonOperator::Equal:
            opcode = OpCode::EQ;
            break;

        case ComparisonOperator::NotEqual:
            opcode = OpCode::NE;
            break;

        case ComparisonOperator::Less:
            opcode = OpCode::LT;
            break;

        case ComparisonOperator::Greater:
            opcode = OpCode::GT;
            break;

        case ComparisonOperator::LessEqual:
            opcode = OpCode::LE;
            break;

        case ComparisonOperator::GreaterEqual:
            opcode = OpCode::GE;
            break;
    }

    bytecode.instructions.push_back({
        opcode,
        destination,
        leftRegister,
        rightRegister
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateLogicalExpression(
    const LogicalExpression& expression
) {
    const std::uint8_t destination =
        allocateRegister();

    if (
        expression.operatorType ==
        LogicalOperator::And
    ) {
        const std::uint8_t leftRegister =
            generateExpression(
                *expression.left
            );

        const std::size_t jumpIfFalseLeft =
            bytecode.instructions.size();

        bytecode.instructions.push_back({
            OpCode::JUMP_IF_FALSE,
            0,
            leftRegister,
            0,
            0
        });

        const std::uint8_t rightRegister =
            generateExpression(
                *expression.right
            );

        const std::size_t jumpIfFalseRight =
            bytecode.instructions.size();

        bytecode.instructions.push_back({
            OpCode::JUMP_IF_FALSE,
            0,
            rightRegister,
            0,
            0
        });

        const auto trueConstant =
            bytecode.constantPool.add(
                true
            );

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            destination,
            0,
            0,
            trueConstant
        });

        const std::size_t jumpToEnd =
            bytecode.instructions.size();

        bytecode.instructions.push_back({
            OpCode::JUMP,
            0,
            0,
            0,
            0
        });

        const std::size_t falseTarget =
            bytecode.instructions.size();

        const auto falseConstant =
            bytecode.constantPool.add(
                false
            );

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            destination,
            0,
            0,
            falseConstant
        });

        const std::size_t end =
            bytecode.instructions.size();

        bytecode.instructions[
            jumpIfFalseLeft
        ].operand =
            instructionAddress(
                falseTarget
            );

        bytecode.instructions[
            jumpIfFalseRight
        ].operand =
            instructionAddress(
                falseTarget
            );

        bytecode.instructions[
            jumpToEnd
        ].operand =
            instructionAddress(
                end
            );

        return destination;
    }

    const std::uint8_t leftRegister =
        generateExpression(
            *expression.left
        );

    const std::size_t jumpIfFalse =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP_IF_FALSE,
        0,
        leftRegister,
        0,
        0
    });

    const auto trueConstant =
        bytecode.constantPool.add(
            true
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        trueConstant
    });

    const std::size_t jumpToEnd =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    const std::size_t evaluateRight =
        bytecode.instructions.size();

    const std::uint8_t rightRegister =
        generateExpression(
            *expression.right
        );

    const std::size_t jumpIfFalseRight =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP_IF_FALSE,
        0,
        rightRegister,
        0,
        0
    });

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        trueConstant
    });

    const std::size_t jumpRightToEnd =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    const std::size_t falseTarget =
        bytecode.instructions.size();

    const auto falseConstant =
        bytecode.constantPool.add(
            false
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        falseConstant
    });

    const std::size_t end =
        bytecode.instructions.size();

    bytecode.instructions[
        jumpIfFalse
    ].operand =
        instructionAddress(
            evaluateRight
        );

    bytecode.instructions[
        jumpIfFalseRight
    ].operand =
        instructionAddress(
            falseTarget
        );

    bytecode.instructions[
        jumpToEnd
    ].operand =
        instructionAddress(
            end
        );

    bytecode.instructions[
        jumpRightToEnd
    ].operand =
        instructionAddress(
            end
        );

    return destination;
}

std::uint8_t BytecodeGenerator::generateUnaryExpression(
    const UnaryExpression& expression
) {
    const std::uint8_t operandRegister =
        generateExpression(
            *expression.operand
        );

    if (
        expression.operatorType ==
        UnaryOperator::Plus
    ) {
        return operandRegister;
    }

    const std::uint8_t destination =
        allocateRegister();

    switch (expression.operatorType) {
        case UnaryOperator::Not:
            bytecode.instructions.push_back({
                OpCode::NOT,
                destination,
                operandRegister
            });
            break;

        case UnaryOperator::Tilde:
            bytecode.instructions.push_back({
                OpCode::BIT_NOT,
                destination,
                operandRegister
            });
            break;

        case UnaryOperator::Minus:
            bytecode.instructions.push_back({
                OpCode::NEGATE,
                destination,
                operandRegister
            });
            break;

        case UnaryOperator::Plus:
            break;
    }

    return destination;
}

std::uint8_t BytecodeGenerator::generateIsExpression(
    const IsExpression& expression
) {
    const std::uint8_t valueRegister =
        generateExpression(
            *expression.value
        );

    const std::uint8_t destination =
        allocateRegister();

    if (expression.type.isArray) {
        throw std::runtime_error(
            "Array type checks are not yet implemented in bytecode"
        );
    }

    std::uint16_t typeCode;

    switch (expression.type.valueType) {
        case ValueType::Int:
            typeCode = 0;
            break;

        case ValueType::Float:
            typeCode = 1;
            break;

        case ValueType::String:
            typeCode = 2;
            break;

        case ValueType::Bool:
            typeCode = 3;
            break;

        case ValueType::Char:
            typeCode = 4;
            break;

        case ValueType::Byte:
            typeCode = 5;
            break;

        case ValueType::Object:
            throw std::runtime_error(
                "Object type checks are not yet implemented in bytecode"
            );
    }

    bytecode.instructions.push_back({
        OpCode::IS,
        destination,
        valueRegister,
        0,
        typeCode
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateRangeExpression(
    const RangeExpression& expression
) {
    if (
        expression.start == nullptr ||
        expression.end == nullptr
    ) {
        throw std::runtime_error(
            "Invalid range expression"
        );
    }

    const std::uint8_t startRegister =
        generateExpression(
            *expression.start
        );

    generateExpression(
        *expression.end
    );

    return startRegister;
}

std::uint8_t BytecodeGenerator::generateCallExpression(
    const CallExpression& expression,
    bool allowNoReturn
) {
    const auto* identifier =
        dynamic_cast<const Identifier*>(
            expression.callee.get()
        );

    const auto* memberAccess =
        dynamic_cast<const MemberAccessExpression*>(
            expression.callee.get()
        );

    if (
        identifier == nullptr &&
        memberAccess == nullptr
    ) {
        throw std::runtime_error(
            "Only named functions and methods can be called"
        );
    }

    std::vector<ExpressionInfo> argumentInfo;

    argumentInfo.reserve(
        expression.arguments.size()
    );

    for (
        const auto& argument :
        expression.arguments
    ) {
        argumentInfo.push_back(
            expressionInfo(*argument)
        );
    }

    std::uint16_t functionIndex = 0;

    const FunctionDeclaration* function =
        nullptr;

    if (identifier != nullptr) {
        const FunctionDeclaration& resolved =
            resolveFunction(
                identifier->name,
                argumentInfo
            );

        function = &resolved;

        const auto functionIndexIt =
            functionIndices.find(
                function
            );

        if (
            functionIndexIt ==
            functionIndices.end()
        ) {
            throw std::runtime_error(
                "Internal error: function is not registered"
            );
        }

        functionIndex =
            functionIndexIt->second;

        if (
            !function->hasReturnType &&
            !allowNoReturn
        ) {
            throw std::runtime_error(
                "Function '" +
                function->name +
                "' has no return type and cannot be used as an expression"
            );
        }

        for (
            std::size_t i = 0;
            i < expression.arguments.size();
            ++i
        ) {
            generateExpression(
                *expression.arguments[i],
                &function->parameters[i].type
            );
        }
    }
    else {
        const ExpressionInfo objectInfo =
            expressionInfo(
                *memberAccess->object
            );

        if (
            objectInfo.type.valueType !=
                ValueType::Object ||
            objectInfo.type.isArray
        ) {
            throw std::runtime_error(
                "Method call requires an object"
            );
        }

        if (objectInfo.type.nullable) {
            throw std::runtime_error(
                "Cannot call a method on nullable object"
            );
        }

        const ClassDeclaration& classDeclaration =
            lookupClass(
                objectInfo.type.className
            );

        const FunctionDeclaration& resolved =
            resolveMethod(
                classDeclaration,
                memberAccess->member,
                argumentInfo
            );

        function = &resolved;

        const auto methodIndexIt =
            methodIndices.find(
                function
            );

        if (
            methodIndexIt ==
            methodIndices.end()
        ) {
            throw std::runtime_error(
                "Internal error: method is not registered"
            );
        }

        functionIndex =
            methodIndexIt->second;

        generateExpression(
            *memberAccess->object
        );

        for (
            std::size_t i = 0;
            i < expression.arguments.size();
            ++i
        ) {
            generateExpression(
                *expression.arguments[i],
                &function->parameters[i].type
            );
        }

        if (
            !function->hasReturnType &&
            !allowNoReturn
        ) {
            throw std::runtime_error(
                "Method '" +
                classDeclaration.name +
                "." +
                function->name +
                "' has no return type and cannot be used as an expression"
            );
        }
    }

    if (
        expression.arguments.size() +
        (memberAccess != nullptr ? 1 : 0) >
        std::numeric_limits<std::uint8_t>::max()
    ) {
        throw std::runtime_error(
            "Too many function arguments"
        );
    }

    std::vector<std::uint8_t> argumentRegisters;

    if (memberAccess != nullptr) {
        argumentRegisters.push_back(
            generateExpression(
                *memberAccess->object
            )
        );
    }

    for (
        std::size_t i = 0;
        i < expression.arguments.size();
        ++i
    ) {
        argumentRegisters.push_back(
            generateExpression(
                *expression.arguments[i],
                &function->parameters[i].type
            )
        );
    }

    std::uint8_t firstArgumentRegister = 0;

    if (!argumentRegisters.empty()) {
        firstArgumentRegister =
            allocateRegister();

        for (
            std::size_t i = 0;
            i < argumentRegisters.size();
            ++i
        ) {
            const std::size_t destinationIndex =
                static_cast<std::size_t>(
                    firstArgumentRegister
                ) + i;

            if (
                destinationIndex >
                std::numeric_limits<std::uint8_t>::max()
            ) {
                throw std::runtime_error(
                    "Register limit exceeded"
                );
            }

            const std::uint8_t destination =
                static_cast<std::uint8_t>(
                    destinationIndex
                );

            if (
                destination !=
                argumentRegisters[i]
            ) {
                bytecode.instructions.push_back({
                    OpCode::MOVE,
                    destination,
                    argumentRegisters[i]
                });
            }

            if (
                i + 1 <
                argumentRegisters.size()
            ) {
                allocateRegister();
            }
        }
    }

    const std::uint8_t destination =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::CALL,
        destination,
        firstArgumentRegister,
        static_cast<std::uint8_t>(
            argumentRegisters.size()
        ),
        functionIndex
    });

    return destination;
}

void BytecodeGenerator::generateVariableDeclaration(
    const VariableDeclaration& statement
) {
    if (
        variables.contains(
            statement.name
        )
    ) {
        throw std::runtime_error(
            "Variable '" +
            statement.name +
            "' already declared"
        );
    }

    if (statement.initializer == nullptr) {
        throw std::runtime_error(
            "Variable '" +
            statement.name +
            "' requires an initializer"
        );
    }

    const ExpressionInfo info =
        expressionInfo(
            *statement.initializer
        );

    const Type variableType =
        statement.hasExplicitType
            ? statement.type
            : info.type;

    const std::uint8_t valueRegister =
        generateExpression(
            *statement.initializer,
            statement.hasExplicitType
                ? &statement.type
                : nullptr
        );

    variables.emplace(
        statement.name,
        VariableInfo{
            valueRegister,
            variableType
        }
    );
}

void BytecodeGenerator::generateAssignment(
    const Assignment& statement
) {
    if (statement.target == nullptr) {
        throw std::runtime_error(
            "Assignment requires a target"
        );
    }

    if (statement.value == nullptr) {
        throw std::runtime_error(
            "Assignment requires a value"
        );
    }

    if (
        const auto* identifier =
            dynamic_cast<const Identifier*>(
                statement.target.get()
            )
    ) {
        const auto it =
            variables.find(
                identifier->name
            );

        if (it == variables.end()) {
            throw std::runtime_error(
                "Undefined variable '" +
                identifier->name +
                "'"
            );
        }

        const VariableInfo& variable =
            it->second;

        if (!statement.compound) {
            const std::uint8_t valueRegister =
                generateExpression(
                    *statement.value,
                    &variable.type
                );

            if (
                valueRegister !=
                variable.reg
            ) {
                bytecode.instructions.push_back({
                    OpCode::MOVE,
                    variable.reg,
                    valueRegister
                });
            }

            return;
        }

        const std::uint8_t rightRegister =
            generateExpression(
                *statement.value,
                &variable.type
            );

        const std::uint8_t destination =
            allocateRegister();

        bytecode.instructions.push_back({
            compoundOpcode(
                statement.operatorType
            ),
            destination,
            variable.reg,
            rightRegister
        });

        bytecode.instructions.push_back({
            OpCode::MOVE,
            variable.reg,
            destination
        });

        return;
    }

    if (
        const auto* indexExpression =
            dynamic_cast<const IndexExpression*>(
                statement.target.get()
            )
    ) {
        if (
            indexExpression->object == nullptr ||
            indexExpression->index == nullptr
        ) {
            throw std::runtime_error(
                "Invalid index assignment"
            );
        }

        const ExpressionInfo objectInfo =
            expressionInfo(
                *indexExpression->object
            );

        if (!objectInfo.type.isArray) {
            throw std::runtime_error(
                "Index assignment requires an array"
            );
        }

        if (objectInfo.type.elementType == nullptr) {
            throw std::runtime_error(
                "Invalid array type"
            );
        }

        const Type elementType =
            *objectInfo.type.elementType;

        const ExpressionInfo indexInfo =
            expressionInfo(
                *indexExpression->index
            );

        if (
            indexInfo.type.valueType !=
                ValueType::Int ||
            indexInfo.type.nullable ||
            indexInfo.type.isArray
        ) {
            throw std::runtime_error(
                "Array index must be a non-nullable int"
            );
        }

        const std::uint8_t objectRegister =
            generateExpression(
                *indexExpression->object
            );

        const std::uint8_t indexRegister =
            generateExpression(
                *indexExpression->index
            );

        if (!statement.compound) {
            const std::uint8_t valueRegister =
                generateExpression(
                    *statement.value,
                    &elementType
                );

            // SET_INDEX:
            // dst  = value
            // src1 = array
            // src2 = index
            bytecode.instructions.push_back({
                OpCode::SET_INDEX,
                valueRegister,
                objectRegister,
                indexRegister,
                0
            });

            return;
        }

        const std::uint8_t currentValueRegister =
            allocateRegister();

        bytecode.instructions.push_back({
            OpCode::GET_INDEX,
            currentValueRegister,
            objectRegister,
            indexRegister
        });

        const std::uint8_t rightRegister =
            generateExpression(
                *statement.value,
                &elementType
            );

        const std::uint8_t destination =
            allocateRegister();

        bytecode.instructions.push_back({
            compoundOpcode(
                statement.operatorType
            ),
            destination,
            currentValueRegister,
            rightRegister
        });

        // SET_INDEX:
        // dst  = value
        // src1 = array
        // src2 = index
        bytecode.instructions.push_back({
            OpCode::SET_INDEX,
            destination,
            objectRegister,
            indexRegister,
            0
        });

        return;
    }

    const auto* memberAccess =
        dynamic_cast<
            const MemberAccessExpression*
        >(
            statement.target.get()
        );

    if (memberAccess == nullptr) {
        throw std::runtime_error(
            "Assignment target must be a variable, object field, or array element"
        );
    }

    const ExpressionInfo objectInfo =
        expressionInfo(
            *memberAccess->object
        );

    if (
        objectInfo.type.valueType !=
            ValueType::Object ||
        objectInfo.type.isArray
    ) {
        throw std::runtime_error(
            "Member assignment requires an object"
        );
    }

    if (objectInfo.type.nullable) {
        throw std::runtime_error(
            "Cannot assign a member on nullable object"
        );
    }

    if (memberAccess->member == "length") {
        throw std::runtime_error(
            "Array length is read-only"
        );
    }

    const ClassInfo& classInfo =
        getClassInfo(
            objectInfo.type.className
        );

    const FieldInfo& field =
        getFieldInfo(
            classInfo,
            memberAccess->member
        );

    const std::uint8_t objectRegister =
        generateExpression(
            *memberAccess->object
        );

    if (!statement.compound) {
        const std::uint8_t valueRegister =
            generateExpression(
                *statement.value,
                &field.type
            );

        bytecode.instructions.push_back({
            OpCode::SET_FIELD,
            0,
            objectRegister,
            valueRegister,
            field.index
        });

        return;
    }

    const std::uint8_t currentValueRegister =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::GET_FIELD,
        currentValueRegister,
        objectRegister,
        0,
        field.index
    });

    const std::uint8_t rightRegister =
        generateExpression(
            *statement.value,
            &field.type
        );

    const std::uint8_t destination =
        allocateRegister();

    bytecode.instructions.push_back({
        compoundOpcode(
            statement.operatorType
        ),
        destination,
        currentValueRegister,
        rightRegister
    });

    bytecode.instructions.push_back({
        OpCode::SET_FIELD,
        0,
        objectRegister,
        destination,
        field.index
    });
}

void BytecodeGenerator::generateIf(
    const IfStatement& statement
) {
    std::vector<std::size_t> endJumps;

    const std::uint8_t conditionRegister =
        generateExpression(
            *statement.condition
        );

    const std::size_t jumpIfFalse =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP_IF_FALSE,
        0,
        conditionRegister,
        0,
        0
    });

    for (
        const auto& branch :
        statement.thenBranch
    ) {
        generateStatement(*branch);
    }

    const std::size_t jumpToEnd =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    endJumps.push_back(
        jumpToEnd
    );

    bytecode.instructions[jumpIfFalse].operand =
        instructionAddress(
            bytecode.instructions.size()
        );

    for (
        const auto& elseIf :
        statement.elseIfBranches
    ) {
        const std::uint8_t condition =
            generateExpression(
                *elseIf->condition
            );

        const std::size_t branchJump =
            bytecode.instructions.size();

        bytecode.instructions.push_back({
            OpCode::JUMP_IF_FALSE,
            0,
            condition,
            0,
            0
        });

        for (
            const auto& branch :
            elseIf->thenBranch
        ) {
            generateStatement(*branch);
        }

        const std::size_t branchEnd =
            bytecode.instructions.size();

        bytecode.instructions.push_back({
            OpCode::JUMP,
            0,
            0,
            0,
            0
        });

        endJumps.push_back(
            branchEnd
        );

        bytecode.instructions[branchJump].operand =
            instructionAddress(
                bytecode.instructions.size()
            );
    }

    for (
        const auto& branch :
        statement.elseBranch
    ) {
        generateStatement(*branch);
    }

    const std::size_t end =
        bytecode.instructions.size();

    for (
        const std::size_t jump :
        endJumps
    ) {
        bytecode.instructions[jump].operand =
            instructionAddress(end);
    }
}

void BytecodeGenerator::generateWhile(
    const WhileStatement& statement
) {
    const std::size_t condition =
        bytecode.instructions.size();

    const std::uint8_t conditionRegister =
        generateExpression(
            *statement.condition
        );

    const std::size_t jumpIfFalse =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP_IF_FALSE,
        0,
        conditionRegister,
        0,
        0
    });

    loopStack.push_back({});

    for (
        const auto& body :
        statement.body
    ) {
        generateStatement(*body);
    }

    const std::size_t continueTarget =
        bytecode.instructions.size();

    for (
        const std::size_t jump :
        loopStack.back().continueJumps
    ) {
        bytecode.instructions[jump].operand =
            instructionAddress(
                continueTarget
            );
    }

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        instructionAddress(condition)
    });

    const std::size_t end =
        bytecode.instructions.size();

    bytecode.instructions[jumpIfFalse].operand =
        instructionAddress(end);

    for (
        const std::size_t jump :
        loopStack.back().breakJumps
    ) {
        bytecode.instructions[jump].operand =
            instructionAddress(end);
    }

    loopStack.pop_back();
}

void BytecodeGenerator::generateFor(
    const ForStatement& statement
) {
    if (
        variables.contains(
            statement.variable
        )
    ) {
        throw std::runtime_error(
            "Variable '" +
            statement.variable +
            "' already declared"
        );
    }

    const auto* range =
        dynamic_cast<const RangeExpression*>(
            statement.range.get()
        );

    if (range == nullptr) {
        throw std::runtime_error(
            "For loop requires a range expression"
        );
    }

    const Type startType =
        expressionInfo(
            *range->start
        ).type;

    const Type endType =
        expressionInfo(
            *range->end
        ).type;

    if (
        !sameType(startType, endType) ||
        startType.nullable
    ) {
        throw std::runtime_error(
            "For range endpoints must have the same non-nullable type"
        );
    }

    if (
        startType.valueType != ValueType::Int &&
        startType.valueType != ValueType::Byte
    ) {
        throw std::runtime_error(
            "For range endpoints must have type int or byte"
        );
    }

    const std::uint8_t startRegister =
        generateExpression(
            *range->start,
            &startType
        );

    const std::uint8_t endRegister =
        generateExpression(
            *range->end,
            &endType
        );

    variables.emplace(
        statement.variable,
        VariableInfo{
            startRegister,
            startType
        }
    );

    const std::uint8_t oneRegister =
        allocateRegister();

    if (
        startType.valueType ==
        ValueType::Byte
    ) {
        const auto constant =
            bytecode.constantPool.add(
                static_cast<std::uint8_t>(1)
            );

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            oneRegister,
            0,
            0,
            constant
        });
    }
    else {
        const auto constant =
            bytecode.constantPool.add(
                static_cast<std::int64_t>(1)
            );

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            oneRegister,
            0,
            0,
            constant
        });
    }

    const std::size_t condition =
        bytecode.instructions.size();

    const std::uint8_t conditionRegister =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::LE,
        conditionRegister,
        startRegister,
        endRegister
    });

    const std::size_t jumpIfFalse =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP_IF_FALSE,
        0,
        conditionRegister,
        0,
        0
    });

    loopStack.push_back({});

    for (
        const auto& body :
        statement.body
    ) {
        generateStatement(*body);
    }

    const std::size_t continueTarget =
        bytecode.instructions.size();

    for (
        const std::size_t jump :
        loopStack.back().continueJumps
    ) {
        bytecode.instructions[jump].operand =
            instructionAddress(
                continueTarget
            );
    }

    bytecode.instructions.push_back({
        OpCode::ADD,
        startRegister,
        startRegister,
        oneRegister
    });

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        instructionAddress(condition)
    });

    const std::size_t end =
        bytecode.instructions.size();

    bytecode.instructions[jumpIfFalse].operand =
        instructionAddress(end);

    for (
        const std::size_t jump :
        loopStack.back().breakJumps
    ) {
        bytecode.instructions[jump].operand =
            instructionAddress(end);
    }

    loopStack.pop_back();

    variables.erase(
        statement.variable
    );
}

void BytecodeGenerator::generateReturn(
    const ReturnStatement& statement
) {
    if (!insideFunction) {
        throw std::runtime_error(
            "'return' used outside of a function"
        );
    }

    if (statement.value != nullptr) {
        const Type* expectedType = nullptr;

        if (
            currentFunction != nullptr &&
            currentFunction->hasReturnType
        ) {
            expectedType =
                &currentFunction->returnType;
        }

        const std::uint8_t valueRegister =
            generateExpression(
                *statement.value,
                expectedType
            );

        bytecode.instructions.push_back({
            OpCode::RETURN,
            0,
            valueRegister
        });

        return;
    }

    const std::uint8_t nullRegister =
        generateNullLiteral(
            NullLiteral{}
        );

    bytecode.instructions.push_back({
        OpCode::RETURN,
        0,
        nullRegister
    });
}

void BytecodeGenerator::generateFunction(
    const FunctionDeclaration& statement,
    std::uint16_t functionIndex,
    const ClassDeclaration* classDeclaration
) {
    bytecode.functions[functionIndex].address =
        instructionAddress(
            bytecode.instructions.size()
        );

    auto previousVariables =
        std::move(variables);

    auto previousLoopStack =
        std::move(loopStack);

    const std::uint8_t previousNextRegister =
        nextRegister;

    const bool previousInsideFunction =
        insideFunction;

    const std::uint16_t previousFunctionIndex =
        currentFunctionIndex;

    const FunctionDeclaration* previousFunction =
        currentFunction;

    const ClassDeclaration* previousClass =
        currentClass;

    const std::uint8_t previousThisRegister =
        thisRegister;

    variables.clear();
    loopStack.clear();

    nextRegister = 0;

    insideFunction = true;

    currentFunctionIndex =
        functionIndex;

    currentFunction =
        &statement;

    currentClass =
        classDeclaration;

    if (classDeclaration != nullptr) {
        thisRegister =
            allocateRegister();

        variables.emplace(
            "this",
            VariableInfo{
                thisRegister,
                Type{
                    ValueType::Object,
                    false,
                    false,
                    classDeclaration->name
                }
            }
        );
    }

    for (
        const auto& parameter :
        statement.parameters
    ) {
        if (
            variables.contains(
                parameter.name
            )
        ) {
            throw std::runtime_error(
                "Duplicate parameter '" +
                parameter.name +
                "' in function '" +
                statement.name +
                "'"
            );
        }

        const std::uint8_t parameterRegister =
            allocateRegister();

        variables.emplace(
            parameter.name,
            VariableInfo{
                parameterRegister,
                parameter.type
            }
        );
    }

    for (
        const auto& body :
        statement.body
    ) {
        generateStatement(*body);
    }

    const bool endsWithReturn =
        !statement.body.empty() &&
        dynamic_cast<
            const ReturnStatement*
        >(
            statement.body.back().get()
        ) != nullptr;

    if (!endsWithReturn) {
        const std::uint8_t nullRegister =
            generateNullLiteral(
                NullLiteral{}
            );

        bytecode.instructions.push_back({
            OpCode::RETURN,
            0,
            nullRegister
        });
    }

    bytecode.functions[functionIndex].registerCount =
        nextRegister;

    variables =
        std::move(previousVariables);

    loopStack =
        std::move(previousLoopStack);

    nextRegister =
        previousNextRegister;

    insideFunction =
        previousInsideFunction;

    currentFunctionIndex =
        previousFunctionIndex;

    currentFunction =
        previousFunction;

    currentClass =
        previousClass;

    thisRegister =
        previousThisRegister;
}

void BytecodeGenerator::generateBreak() {
    if (loopStack.empty()) {
        throw std::runtime_error(
            "'break' used outside of a loop"
        );
    }

    const std::size_t jump =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    loopStack.back().breakJumps.push_back(
        jump
    );
}

void BytecodeGenerator::generateContinue() {
    if (loopStack.empty()) {
        throw std::runtime_error(
            "'continue' used outside of a loop"
        );
    }

    const std::size_t jump =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    loopStack.back().continueJumps.push_back(
        jump
    );
}

BytecodeGenerator::ExpressionInfo
BytecodeGenerator::expressionInfo(
    const Expression& expression
) const {
    if (
        const auto* value =
            dynamic_cast<const IntegerLiteral*>(
                &expression
            )
    ) {
        return {
            Type{
                ValueType::Int,
                false
            },
            false,
            static_cast<std::int64_t>(
                value->value
            )
        };
    }

    if (
        dynamic_cast<const FloatLiteral*>(
            &expression
        ) != nullptr
    ) {
        return {
            Type{
                ValueType::Float,
                false
            },
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<const StringLiteral*>(
            &expression
        ) != nullptr
    ) {
        return {
            Type{
                ValueType::String,
                false
            },
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<const CharLiteral*>(
            &expression
        ) != nullptr
    ) {
        return {
            Type{
                ValueType::Char,
                false
            },
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<const BoolLiteral*>(
            &expression
        ) != nullptr
    ) {
        return {
            Type{
                ValueType::Bool,
                false
            },
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<const NullLiteral*>(
            &expression
        ) != nullptr
    ) {
        return {
            Type{
                ValueType::Int,
                true
            },
            true,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<const Identifier*>(
                &expression
            )
    ) {
        const auto it =
            variables.find(
                value->name
            );

        if (it == variables.end()) {
            throw std::runtime_error(
                "Undefined variable '" +
                value->name +
                "'"
            );
        }

        return {
            it->second.type,
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<
                const MemberAccessExpression*
            >(&expression)
    ) {
        const ExpressionInfo object =
            expressionInfo(
                *value->object
            );

        if (value->member == "length") {
            if (!object.type.isArray) {
                throw std::runtime_error(
                    "Property 'length' requires an array"
                );
            }

            return {
                Type{
                    ValueType::Int,
                    false
                },
                false,
                std::nullopt
            };
        }

        if (
            object.type.valueType !=
            ValueType::Object
        ) {
            throw std::runtime_error(
                "Member access requires an object"
            );
        }

        if (object.type.nullable) {
            throw std::runtime_error(
                "Cannot access member on nullable object"
            );
        }

        const ClassInfo& classInfo =
            getClassInfo(
                object.type.className
            );

        const FieldInfo& field =
            getFieldInfo(
                classInfo,
                value->member
            );

        return {
            field.type,
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<const IndexExpression*>(
                &expression
            )
    ) {
        if (
            value->object == nullptr ||
            value->index == nullptr
        ) {
            throw std::runtime_error(
                "Invalid index expression"
            );
        }

        const ExpressionInfo objectInfo =
            expressionInfo(
                *value->object
            );

        if (!objectInfo.type.isArray) {
            throw std::runtime_error(
                "Indexing requires an array"
            );
        }

        if (objectInfo.type.elementType == nullptr) {
            throw std::runtime_error(
                "Invalid array type"
            );
        }

        const ExpressionInfo indexInfo =
            expressionInfo(
                *value->index
            );

        if (
            indexInfo.type.valueType !=
                ValueType::Int ||
            indexInfo.type.nullable ||
            indexInfo.type.isArray
        ) {
            throw std::runtime_error(
                "Array index must be a non-nullable int"
            );
        }

        return {
            *objectInfo.type.elementType,
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<const ThisExpression*>(
            &expression
        ) != nullptr
    ) {
        if (!insideFunction || currentClass == nullptr) {
            throw std::runtime_error(
                "'this' is only available inside a method"
            );
        }

        return {
            Type{
                ValueType::Object,
                false,
                false,
                currentClass->name
            },
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<const NewExpression*>(
                &expression
            )
    ) {
        return {
            Type{
                ValueType::Object,
                false,
                false,
                value->className
            },
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<const NewArrayExpression*>(
                &expression
            )
    ) {
        if (value->dimensions.empty()) {
            throw std::runtime_error(
                "Array creation requires at least one dimension"
            );
        }

        Type result =
            value->elementType;

        for (
            std::size_t i = 0;
            i < value->dimensions.size();
            ++i
        ) {
            Type arrayType;

            arrayType.valueType =
                result.valueType;

            arrayType.nullable =
                false;

            arrayType.isArray =
                true;

            arrayType.className =
                result.className;

            arrayType.elementType =
                std::make_shared<Type>(
                    result
                );

            result =
                arrayType;
        }

        return {
            result,
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<const ArrayLiteralExpression*>(
                &expression
            )
    ) {
        if (value->elements.empty()) {
            throw std::runtime_error(
                "Cannot infer type of empty array literal"
            );
        }

        const Type elementType =
            expressionInfo(
                *value->elements.front()
            ).type;

        Type arrayType;

        arrayType.valueType =
            elementType.valueType;

        arrayType.nullable =
            false;

        arrayType.isArray =
            true;

        arrayType.className =
            elementType.className;

        arrayType.elementType =
            std::make_shared<Type>(
                elementType
            );

        return {
            arrayType,
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<const BinaryExpression*>(
                &expression
            )
    ) {
        return expressionInfo(
            *value->left
        );
    }

    if (
        dynamic_cast<const ComparisonExpression*>(
            &expression
        ) != nullptr ||
        dynamic_cast<const LogicalExpression*>(
            &expression
        ) != nullptr ||
        dynamic_cast<const UnaryExpression*>(
            &expression
        ) != nullptr ||
        dynamic_cast<const IsExpression*>(
            &expression
        ) != nullptr
    ) {
        return {
            Type{
                ValueType::Bool,
                false
            },
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<const RangeExpression*>(
                &expression
            )
    ) {
        return expressionInfo(
            *value->start
        );
    }

    if (
        const auto* value =
            dynamic_cast<const CallExpression*>(
                &expression
            )
    ) {
        std::vector<ExpressionInfo> arguments;

        for (
            const auto& argument :
            value->arguments
        ) {
            arguments.push_back(
                expressionInfo(*argument)
            );
        }

        if (
            const auto* identifier =
                dynamic_cast<const Identifier*>(
                    value->callee.get()
                )
        ) {
            const FunctionDeclaration& function =
                resolveFunction(
                    identifier->name,
                    arguments
                );

            if (!function.hasReturnType) {
                throw std::runtime_error(
                    "Function '" +
                    function.name +
                    "' has no return type"
                );
            }

            return {
                function.returnType,
                false,
                std::nullopt
            };
        }

        if (
            const auto* member =
                dynamic_cast<
                    const MemberAccessExpression*
                >(
                    value->callee.get()
                )
        ) {
            const ExpressionInfo object =
                expressionInfo(
                    *member->object
                );

            if (
                object.type.valueType !=
                    ValueType::Object ||
                object.type.isArray
            ) {
                throw std::runtime_error(
                    "Method call requires an object"
                );
            }

            if (object.type.nullable) {
                throw std::runtime_error(
                    "Cannot call a method on nullable object"
                );
            }

            const ClassDeclaration& classDeclaration =
                lookupClass(
                    object.type.className
                );

            const FunctionDeclaration& method =
                resolveMethod(
                    classDeclaration,
                    member->member,
                    arguments
                );

            if (!method.hasReturnType) {
                throw std::runtime_error(
                    "Method '" +
                    classDeclaration.name +
                    "." +
                    method.name +
                    "' has no return type"
                );
            }

            return {
                method.returnType,
                false,
                std::nullopt
            };
        }
    }

    throw std::runtime_error(
        "Unsupported expression for type information"
    );
}

const FunctionDeclaration&
BytecodeGenerator::resolveFunction(
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments
) const {
    const FunctionDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    for (
        const auto& entry :
        functionDeclarations
    ) {
        const FunctionDeclaration* function =
            entry.second;

        if (
            function->name != name ||
            function->parameters.size() !=
                arguments.size()
        ) {
            continue;
        }

        int score = 0;
        bool matches = true;

        for (
            std::size_t i = 0;
            i < arguments.size();
            ++i
        ) {
            const Type& target =
                function->parameters[i].type;

            const ExpressionInfo& argument =
                arguments[i];

            if (argument.isNullLiteral) {
                if (!target.nullable) {
                    matches = false;
                    break;
                }

                ++score;
                continue;
            }

            if (sameType(target, argument.type)) {
                continue;
            }

            if (
                target.valueType ==
                    ValueType::Byte &&
                !target.nullable &&
                !target.isArray &&
                argument.type.valueType ==
                    ValueType::Int &&
                !argument.type.nullable &&
                !argument.type.isArray &&
                argument.integerLiteral.has_value() &&
                *argument.integerLiteral >= 0 &&
                *argument.integerLiteral <= 255
            ) {
                ++score;
                continue;
            }

            matches = false;
            break;
        }

        if (!matches) {
            continue;
        }

        if (score < bestScore) {
            selected = function;
            bestScore = score;
        }
        else if (score == bestScore) {
            throw std::runtime_error(
                "Ambiguous call to overloaded function '" +
                name +
                "'"
            );
        }
    }

    if (selected == nullptr) {
        throw std::runtime_error(
            "No matching overload for function '" +
            name +
            "'"
        );
    }

    return *selected;
}

const FunctionDeclaration&
BytecodeGenerator::resolveMethod(
    const ClassDeclaration& classDeclaration,
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments
) const {
    const FunctionDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    for (
        const auto& method :
        classDeclaration.methods
    ) {
        if (
            method->name != name ||
            method->parameters.size() !=
                arguments.size()
        ) {
            continue;
        }

        int score = 0;
        bool matches = true;

        for (
            std::size_t i = 0;
            i < arguments.size();
            ++i
        ) {
            const Type& target =
                method->parameters[i].type;

            const ExpressionInfo& argument =
                arguments[i];

            if (argument.isNullLiteral) {
                if (!target.nullable) {
                    matches = false;
                    break;
                }

                ++score;
                continue;
            }

            if (sameType(target, argument.type)) {
                continue;
            }

            if (
                target.valueType ==
                    ValueType::Byte &&
                !target.nullable &&
                !target.isArray &&
                argument.type.valueType ==
                    ValueType::Int &&
                !argument.type.nullable &&
                !argument.type.isArray &&
                argument.integerLiteral.has_value() &&
                *argument.integerLiteral >= 0 &&
                *argument.integerLiteral <= 255
            ) {
                ++score;
                continue;
            }

            matches = false;
            break;
        }

        if (!matches) {
            continue;
        }

        if (score < bestScore) {
            selected = method.get();
            bestScore = score;
        }
        else if (score == bestScore) {
            throw std::runtime_error(
                "Ambiguous call to overloaded method '" +
                classDeclaration.name +
                "." +
                name +
                "'"
            );
        }
    }

    if (selected == nullptr) {
        throw std::runtime_error(
            "No matching overload for method '" +
            classDeclaration.name +
            "." +
            name +
            "'"
        );
    }

    return *selected;
}

const ClassDeclaration&
BytecodeGenerator::lookupClass(
    const std::string& name
) const {
    const auto it =
        classDeclarations.find(name);

    if (it == classDeclarations.end()) {
        throw std::runtime_error(
            "Unknown class: " +
            name
        );
    }

    return *it->second;
}

const ClassInfo&
BytecodeGenerator::getClassInfo(
    const std::string& name
) const {
    const auto it =
        classes.find(name);

    if (it == classes.end()) {
        throw std::runtime_error(
            "Unknown class: " +
            name
        );
    }

    return bytecode.classes[it->second];
}

const FieldInfo&
BytecodeGenerator::getFieldInfo(
    const ClassInfo& classInfo,
    const std::string& name
) const {
    const auto it =
        classInfo.fieldIndices.find(name);

    if (it == classInfo.fieldIndices.end()) {
        throw std::runtime_error(
            "Unknown field '" +
            classInfo.name +
            "." +
            name +
            "'"
        );
    }

    return classInfo.fields[it->second];
}

bool BytecodeGenerator::sameType(
    const Type& left,
    const Type& right
) {
    if (
        left.valueType !=
        right.valueType
    ) {
        return false;
    }

    if (
        left.nullable !=
        right.nullable
    ) {
        return false;
    }

    if (
        left.isArray !=
        right.isArray
    ) {
        return false;
    }

    if (left.isArray) {
        if (
            left.elementType == nullptr ||
            right.elementType == nullptr
        ) {
            return (
                left.elementType ==
                right.elementType
            );
        }

        return sameType(
            *left.elementType,
            *right.elementType
        );
    }

    if (
        left.valueType ==
        ValueType::Object
    ) {
        return (
            left.className ==
            right.className
        );
    }

    return true;
}

bool BytecodeGenerator::isAssignable(
    const Type& target,
    const ExpressionInfo& value
) {
    if (value.isNullLiteral) {
        return target.nullable;
    }

    if (sameType(target, value.type)) {
        return true;
    }

    if (
        target.valueType ==
            ValueType::Byte &&
        !target.nullable &&
        !target.isArray &&
        value.type.valueType ==
            ValueType::Int &&
        !value.type.nullable &&
        !value.type.isArray &&
        value.integerLiteral.has_value()
    ) {
        return (
            *value.integerLiteral >= 0 &&
            *value.integerLiteral <= 255
        );
    }

    return false;
}

std::string BytecodeGenerator::typeName(
    const Type& type
) {
    if (type.isArray) {
        if (type.elementType == nullptr) {
            return "<?>[]";
        }

        std::string name =
            typeName(
                *type.elementType
            );

        name += "[]";

        if (type.nullable) {
            name += '?';
        }

        return name;
    }

    std::string name;

    switch (type.valueType) {
        case ValueType::Int:
            name = "int";
            break;

        case ValueType::Float:
            name = "float";
            break;

        case ValueType::Byte:
            name = "byte";
            break;

        case ValueType::String:
            name = "string";
            break;

        case ValueType::Bool:
            name = "bool";
            break;

        case ValueType::Char:
            name = "char";
            break;

        case ValueType::Object:
            name = type.className;
            break;
    }

    if (type.nullable) {
        name += '?';
    }

    return name;
}

std::string BytecodeGenerator::signatureName(
    const std::string& name,
    const std::vector<Type>& parameters
) {
    std::ostringstream output;

    output << name << '(';

    for (
        std::size_t i = 0;
        i < parameters.size();
        ++i
    ) {
        if (i != 0) {
            output << ", ";
        }

        output << typeName(
            parameters[i]
        );
    }

    output << ')';

    return output.str();
}