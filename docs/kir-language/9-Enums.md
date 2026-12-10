# Enums

An enum declares a named type with a fixed set of constants. Kir enums can also have numeric constants, associated constructor arguments, fields, and methods.

## Declaring an enum

Use `enum`, followed by the enum name and its body.

```kir
enum Direction {
    North,
    South,
    East,
    West
}
```

Access a constant through the enum name:

```kir
imp "kir/io/println"

enum Direction {
    North,
    South,
    East,
    West
}

fun main() {
    let direction: Direction = Direction.North

    if direction == Direction.North {
        println("Heading north")
    }
}
```

Enum constants cannot be reassigned.

## Numeric constants

A constant can have an integer value. You can let the compiler infer the integer type from the value or specify it after the constant name.

```kir
enum Status {
    Ready: int = 0,
    Running: int = 1,
    Finished: int = 2
}
```

The value must be an integer expression. If you specify a type, it must be an integer type and must match the value's type.

A numeric constant cannot also have constructor arguments.

## Associated arguments

Constants can carry arguments when the enum declares a constructor. The arguments are positional and must match the constructor's parameter types and count.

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

Here, both constants pass one integer to the enum constructor. The constructor stores that value in the `value` field.

An enum without a constructor cannot declare constants with associated arguments.

## Fields

Declare enum fields with `let`. Every field needs an explicit type, and enum fields cannot have initializers.

```kir
enum Status {
    Ready,
    Running

    pub let code: int
    let internalCode: int
}
```

As with class members, fields are private by default. Use `pub let` when a field needs to be accessed from outside the enum's declaring context.

## Constructors

An enum can declare one constructor. Its name must match the enum name.

```kir
enum Result {
    Success(42)

    Result(value: int) {
        this.value = value
    }

    pub let value: int
}
```

The constructor initializes the fields for constants that use associated arguments.

## Methods

Enums can contain methods. Methods use the same `fun` syntax as class methods and can access the current enum value through `this`.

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

Methods are private by default. Add `pub` to make a method accessible where the enum itself is accessible.

## Comparing enum values

Use `==` and `!=` to compare enum values.

```kir
enum State {
    Open,
    Closed
}

fun main() {
    let state: State = State.Open

    let isOpen = state == State.Open
    let isClosed = state != State.Open
}
```

The values being compared must have compatible types.

## Visibility and imports

An enum is private by default. Use `pub enum` to make it available to other modules.

```kir
pub enum Direction {
    North,
    South,
    East,
    West
}
```

Import the module that declares the enum before using it from another module. Public visibility is still subject to the module and package access rules.

## Current restrictions

- An enum can declare one constructor, and its name must match the enum name.
- Constructor arguments are positional.
- Enum fields require explicit types.
- Enum fields cannot have initializers.
- Numeric enum constants require integer values.
- A numeric constant cannot also have associated constructor arguments.
- Enum constants cannot be reassigned.
