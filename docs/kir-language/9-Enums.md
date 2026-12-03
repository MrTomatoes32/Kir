# Enums

Enums allow you to define a type that represents a fixed set of named constants.

In Kir, enums can contain constants, associated arguments, fields, a constructor, and methods. You can access enum constants through the enum name and use the enum as a variable type.

## Declaring an Enum

Use the `enum` keyword followed by a name and a block containing its constants.

```kir
enum Direction {
    North,
    South,
    East,
    West
}
```

This declares an enum named `Direction` with four constants.

Each constant represents one of the named values defined by the enum.

## Accessing Enum Constants

Use the enum name followed by a dot and the constant name to access a constant.

```kir
imp "kir/io/println"

enum Direction {
    North,
    South,
    East,
    West
}

fun main() {
    let direction = Direction.North

    if direction == Direction.North {
        println("Heading north")
    }
}
```

Output:

```text
Heading north
```

The expression `Direction.North` refers to the `North` constant declared in `Direction`.

Enum constants are read-only. You cannot assign a new value to a constant such as `Direction.North`.

## Declaring Variables of an Enum Type

You can explicitly declare a variable's enum type using the enum name as its type.

```kir
enum Status {
    Ready,
    Running,
    Finished
}

fun main() {
    let status: Status = Status.Running
}
```

You can also let Kir infer the type from an enum constant:

```kir
fun main() {
    let status = Status.Ready
}
```

## Explicit Numeric Values

Enum constants can have explicitly assigned numeric values.

```kir
enum Status {
    Ready = 0,
    Running = 1,
    Finished = 2
}
```

Explicit numeric values allow you to associate constants with specific integer values.

Constants without an explicit assignment can use their default enum values.

The exact numeric behavior and supported combinations should follow the compiler's enum implementation.

## Associated Arguments

Enum constants can contain associated arguments.

To use associated arguments, declare a constructor inside the enum. Each constant must provide the arguments required by that constructor.

```kir
enum Result {
    Success(42),
    Failure(1)

    Result(value: int) {
        this.value = value
    }

    pub let value: int
}
```

In this example:

- `Success` receives the argument `42`.
- `Failure` receives the argument `1`.
- `Result` defines a constructor that accepts an integer.
- `value` is a field associated with the enum.

The arguments are positional. Their types and count must match the constructor parameters.

## Enum Fields

Enums can declare fields using `let`.

Each field requires an explicit type and cannot have an initializer.

```kir
enum Status {
    Ready,
    Running

    pub let code: int
    let internalCode: int
}
```

Use `pub let` to declare a public field.

Use `let` to declare a private field.

Fields can be accessed through an enum value when their visibility allows it.

```kir
enum Result {
    Success(42)

    Result(value: int) {
        this.value = value
    }

    pub let value: int
}

fun main() {
    let result = Result.Success

    println(result.value)
}
```

Output:

```text
42
```

## Enum Methods

Enums can declare methods using the `fun` keyword.

Methods can access the enum instance and its fields.

```kir
enum Status {
    Ready

    Status(code: int) {
        this.code = code
    }

    pub let code: int

    pub fun getCode(): int {
        return this.code
    }
}
```

Use `pub fun` to declare a public method.

Use `fun` to declare a private method.

## Comparing Enum Values

You can compare enum values using `==` and `!=`.

```kir
enum State {
    Open,
    Closed
}

fun main() {
    let state: State = State.Open

    println(state == State.Open)
    println(state != State.Closed)
}
```

Output:

```text
true
true
```

Both operands of a comparison must have compatible types. Use constants from the same enum when comparing enum values.

## Enum Visibility

Enums can be declared as public using `pub`.

```kir
pub enum Direction {
    North,
    South,
    East,
    West
}
```

Public enums can be accessed from other modules through imports.

Without `pub`, an enum has private visibility.

## Enum Imports

Enums can be imported from other modules.

```kir
imp "myapp/direction"

fun main() {
    let direction = Direction.North
}
```

Enums are also supported in BKIR module metadata, allowing enum declarations to be resolved when importing compiled modules.

## Current Limitations

- Enum constructors require the constructor name to match the enum name.
- Constructor arguments are positional.
- Enum fields require explicit types.
- Enum fields cannot have initializers.
- Enum constants cannot be reassigned.

## Complete Example

This example combines enum constants, associated arguments, a constructor, fields, and a method.

```kir
imp "kir/io/println"

enum Result {
    Success(42),
    Failure(1)

    Result(value: int) {
        this.value = value
    }

    pub let value: int

    pub fun isSuccessful(): bool {
        return this.value == 42
    }
}

fun main() {
    let result = Result.Success

    println(result.value)
    println(result.isSuccessful())
}
```

Output:

```text
42
true
```

## That's It!

Enums let you represent a fixed set of named values with additional data and behavior.

- Use `enum` to declare an enum type.
- Separate constants with commas.
- Use `EnumName.ConstantName` to access a constant.
- Use explicit numeric assignments to associate constants with integer values.
- Use associated arguments to initialize enum values.
- Use a constructor to initialize fields.
- Use `let` and `pub let` to declare fields.
- Use `fun` and `pub fun` to declare methods.
- Use the enum name as a variable type.
- Use `==` and `!=` to compare enum values.
- Use `pub enum` to expose an enum to other modules.