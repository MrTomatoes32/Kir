# Generics

Generics allow you to write functions and classes that work with different types without duplicating the same code.

In Kir, generic declarations use type parameters inside angle brackets (`<` and `>`).

## Generic Functions

A generic function declares one or more type parameters after its name.

```kir
imp "kir/io/println"

fun identity<T>(value: T): T {
    return value
}

fun main() {
    let number = identity<int>(42)
    let text = identity<string>("Hello, Kir")

    println(number)
    println(text)
}
```

Output:

```text
42
Hello, Kir
```

In this example, `T` is a type parameter. The type argument supplied when calling the function determines the type used for `T`.

Generic function calls require explicit type arguments. For example, use `identity<int>(42)` rather than `identity(42)`.

## Multiple Type Parameters

A generic function can declare multiple type parameters. Separate them with commas.

```kir
imp "kir/io/println"

fun choose<T, U>(first: T, second: U): T {
    return first
}

fun main() {
    let number = choose<int, string>(10, "Kir")
    println(number)
}
```

Output:

```text
10
```

Here:
- `T` represents the type of `first`.
- `U` represents the type of `second`.

The number and order of type arguments must match the generic parameter list.

## Generic Classes

Classes can also declare type parameters. Their fields, constructors, and methods can use those parameters as types.

```kir
imp "kir/io/println"

class Box<T> {
    let value: T

    Box(value: T) {
        this.value = value
    }

    fun getValue(): T {
        return this.value
    }
}

fun main() {
    let numberBox = new Box<int>(42)
    let textBox = new Box<string>("Kir")

    println(numberBox.getValue())
    println(textBox.getValue())
}
```

Output:

```text
42
Kir
```

`Box<T>` describes a class whose `value` field uses the type parameter `T`.

When creating an object, provide a type argument, such as `new Box<int>(42)`. The compiler uses that type argument to check constructor arguments, fields, and method types.

## Generic Type Checking

Kir checks generic types during compilation.

The supplied type arguments must match the declared generic parameters. Values passed to generic functions and constructors must be compatible with their corresponding parameter types.

For example, a generic function with one type parameter requires exactly one type argument.

```kir
fun identity<T>(value: T): T {
    return value
}

fun main() {
    let result = identity<int>(42)
}
```

The following call is invalid because it does not provide an explicit type argument:

```kir
let result = identity(42)
```

The compiler reports that the generic function requires explicit type arguments.

## Generic Classes with Multiple Parameters

A generic class can declare more than one type parameter.

```kir
imp "kir/io/println"

class Pair<T, U> {
    let first: T
    let second: U

    Pair(first: T, second: U) {
        this.first = first
        this.second = second
    }

    fun getFirst(): T {
        return this.first
    }

    fun getSecond(): U {
        return this.second
    }
}

fun main() {
    let pair = new Pair<int, string>(10, "Kir")

    println(pair.getFirst())
    println(pair.getSecond())
}
```

Output:

```text
10
Kir
```

Each type argument corresponds to a parameter in the class declaration.

## Limitations

Some generic functionality has restrictions:

- Generic function calls to binary modules are not supported.
- Generic methods in binary classes are not supported.
- Generic function calls require explicit type arguments.

## That's It!

Generics let you reuse functions and classes with different types while preserving compile-time type checking.

- Use `<T>` to declare a generic type parameter.
- Use `<T, U>` to declare multiple type parameters.
- Use explicit type arguments when calling generic functions.
- Use `new Box<int>(42)` to create an instance of a generic class.
- Make sure the supplied type arguments and values match the declared types.